/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * posix_common.c
 *
 * Shared POSIX terminal backend. Uses termios(3) for raw/echo/canonical
 * mode, ioctl(TIOCGWINSZ) for size, and ANSI/VT100 escape sequences for
 * everything else (color, cursor, screen, title). This is the layer
 * that src/linux, src/macos and src/freebsd build on top of.
 */

#include "posix_common.h"
#include "php_console_object.h"
#include "php_console_enums.h"

#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/time.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>

posix_backend_data *posix_common_data(console_object *obj)
{
	return (posix_backend_data *) obj->backend_data;
}

void posix_common_write(const char *data, size_t len)
{
	ssize_t written;
	size_t total = 0;
	while (total < len) {
		written = write(STDOUT_FILENO, data + total, len - total);
		if (written <= 0) {
			if (errno == EINTR) {
				continue;
			}
			break;
		}
		total += (size_t) written;
	}
}

void posix_common_writef(const char *fmt, ...)
{
	char buf[128];
	va_list args;
	int n;

	va_start(args, fmt);
	n = vsnprintf(buf, sizeof(buf), fmt, args);
	va_end(args);

	if (n > 0) {
		posix_common_write(buf, (size_t) (n < (int) sizeof(buf) ? n : (int) sizeof(buf) - 1));
	}
}

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

bool posix_common_init(console_object *obj)
{
	posix_backend_data *data = pecalloc(1, sizeof(posix_backend_data), 0);
	data->termios_saved = false;
	data->raw_mode_active = false;
	data->echo_active = true;
	data->canonical_active = true;
	obj->backend_data = data;
	return true;
}

void posix_common_shutdown(console_object *obj)
{
	posix_backend_data *data = posix_common_data(obj);
	if (!data) {
		return;
	}
	/* Best-effort: always leave the user's terminal in a sane state,
	 * even if the script forgot to call disableRawMode()/showCursor(). */
	if (data->raw_mode_active && data->termios_saved) {
		tcsetattr(STDIN_FILENO, TCSANOW, &data->orig_termios);
	}
	/* Only touch the terminal when the script left it modified, and never
	 * write escape codes into pipes/files (they would end up in the
	 * script's output, e.g. in PHPT tests or when redirecting to a log). */
	if (!obj->cursor_visible && isatty(STDOUT_FILENO)) {
		posix_common_write("\x1b[?25h", 6); /* make the cursor visible again */
	}
	pefree(data, 0);
	obj->backend_data = NULL;
}

/* ------------------------------------------------------------------ */
/* Screen and terminal control                                         */
/* ------------------------------------------------------------------ */

void posix_common_clear(console_object *obj)              { (void) obj; posix_common_write("\x1b[2J\x1b[H", 7); }
void posix_common_clear_line(console_object *obj)         { (void) obj; posix_common_write("\x1b[2K", 4); }
void posix_common_clear_to_eol(console_object *obj)       { (void) obj; posix_common_write("\x1b[0K", 4); }
void posix_common_clear_to_bol(console_object *obj)       { (void) obj; posix_common_write("\x1b[1K", 4); }
void posix_common_clear_to_eos(console_object *obj)       { (void) obj; posix_common_write("\x1b[0J", 4); }
void posix_common_clear_to_bos(console_object *obj)       { (void) obj; posix_common_write("\x1b[1J", 4); }

bool posix_common_get_size(console_object *obj, int *width, int *height)
{
	struct winsize ws;
	(void) obj;
	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1 || ws.ws_col == 0) {
		const char *cols = getenv("COLUMNS");
		const char *lines = getenv("LINES");
		*width = cols ? atoi(cols) : 80;
		*height = lines ? atoi(lines) : 24;
		return cols != NULL && lines != NULL;
	}
	*width = ws.ws_col;
	*height = ws.ws_row;
	return true;
}

void posix_common_save_cursor(console_object *obj)        { (void) obj; posix_common_write("\x1b" "7", 2); }
void posix_common_restore_cursor(console_object *obj)     { (void) obj; posix_common_write("\x1b" "8", 2); }
void posix_common_enter_alt_screen(console_object *obj)   { (void) obj; posix_common_write("\x1b[?1049h", 8); }
void posix_common_leave_alt_screen(console_object *obj)   { (void) obj; posix_common_write("\x1b[?1049l", 8); }

/* ------------------------------------------------------------------ */
/* Text attributes / colors                                            */
/* ------------------------------------------------------------------ */

void posix_common_set_attribute(console_object *obj, const char *attr_name, bool enabled)
{
	static const struct { const char *name; int on; int off; } map[] = {
		{ "bold",          1, 22 },
		{ "dim",           2, 22 },
		{ "italic",        3, 23 },
		{ "underline",     4, 24 },
		{ "blink",         5, 25 },
		{ "reverse",       7, 27 },
		{ "strikethrough", 9, 29 },
	};
	size_t i;
	(void) obj;

	for (i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
		if (strcmp(map[i].name, attr_name) == 0) {
			posix_common_writef("\x1b[%dm", enabled ? map[i].on : map[i].off);
			return;
		}
	}
}

void posix_common_reset_attributes(console_object *obj) { (void) obj; posix_common_write("\x1b[0m", 4); }

static void posix_write_color(zend_long color, bool background)
{
	int base;

	if (color == CONSOLE_COLOR_DEFAULT) {
		posix_common_writef("\x1b[%dm", background ? 49 : 39);
		return;
	}
	if (color >= CONSOLE_COLOR_BLACK && color <= CONSOLE_COLOR_WHITE) {
		base = background ? 40 : 30;
		posix_common_writef("\x1b[%dm", base + (int) color);
	} else if (color >= CONSOLE_COLOR_BRIGHT_BLACK && color <= CONSOLE_COLOR_BRIGHT_WHITE) {
		base = background ? 100 : 90;
		posix_common_writef("\x1b[%dm", base + (int) (color - CONSOLE_COLOR_BRIGHT_BLACK));
	}
}

void posix_common_set_fg_color(console_object *obj, zend_long color) { (void) obj; posix_write_color(color, false); }
void posix_common_set_bg_color(console_object *obj, zend_long color) { (void) obj; posix_write_color(color, true); }

/* ------------------------------------------------------------------ */
/* Input handling                                                      */
/* ------------------------------------------------------------------ */

/* Given an already-read first byte, reads the rest of a UTF-8 sequence
 * and returns the Unicode codepoint. */
static zend_long posix_utf8_finish(unsigned char c)
{
	ssize_t n;

	if (c < 0x80) {
		return c;
	}

	/* Decode a UTF-8 multi-byte sequence into a single codepoint. */
	{
		int extra = 0;
		zend_long cp = 0;
		if ((c & 0xE0) == 0xC0) { extra = 1; cp = c & 0x1F; }
		else if ((c & 0xF0) == 0xE0) { extra = 2; cp = c & 0x0F; }
		else if ((c & 0xF8) == 0xF0) { extra = 3; cp = c & 0x07; }
		else { return c; /* invalid lead byte, return as-is */ }

		while (extra-- > 0) {
			unsigned char cc;
			do {
				n = read(STDIN_FILENO, &cc, 1);
			} while (n < 0 && errno == EINTR);
			if (n <= 0 || (cc & 0xC0) != 0x80) {
				return cp;
			}
			cp = (cp << 6) | (cc & 0x3F);
		}
		return cp;
	}
}

zend_long posix_common_read_char(console_object *obj)
{
	unsigned char c;
	ssize_t n;
	(void) obj;

	do {
		n = read(STDIN_FILENO, &c, 1);
	} while (n < 0 && errno == EINTR);

	if (n <= 0) {
		return -1;
	}

	return posix_utf8_finish(c);
}

static bool posix_wait_readable(int fd, int timeout_ms)
{
	fd_set fds;
	struct timeval tv;
	FD_ZERO(&fds);
	FD_SET(fd, &fds);
	tv.tv_sec = timeout_ms / 1000;
	tv.tv_usec = (timeout_ms % 1000) * 1000;
	return select(fd + 1, &fds, NULL, NULL, &tv) > 0;
}

/* xterm modifier parameter: 1 + (shift=1, alt=2, ctrl=4, meta=8). */
static void posix_apply_modifier_param(console_key_event_t *ev, int m)
{
	if (m > 1) {
		m -= 1;
		ev->shift = (m & 1) != 0;
		ev->alt = (m & (2 | 8)) != 0;
		ev->ctrl = (m & 4) != 0;
	}
}

/* Maps an ASCII control byte (other than Enter/Tab/Backspace/Escape,
 * handled by the caller) to Ctrl + character. */
static void posix_set_ctrl_char(console_key_event_t *ev, unsigned char c)
{
	ev->ctrl = true;
	if (c == 0) {
		ev->codepoint = ' ';
	} else if (c <= 26) {
		ev->codepoint = 'a' + c - 1;
	} else {
		ev->codepoint = c + 64; /* 28..31 -> \ ] ^ _ */
	}
}

bool posix_common_read_event(console_object *obj, console_key_event_t *ev)
{
	zend_long c;

	ev->key = CONSOLE_KEY_UNKNOWN;
	ev->codepoint = -1;
	ev->ctrl = ev->alt = ev->shift = false;

	c = posix_common_read_char(obj);
	if (c == -1) {
		return false;
	}
	if (c == '\r' || c == '\n') { ev->key = CONSOLE_KEY_ENTER; return true; }
	if (c == '\t') { ev->key = CONSOLE_KEY_TAB; return true; }
	if (c == 127 || c == 8) { ev->key = CONSOLE_KEY_BACKSPACE; return true; }
	if (c < 32 && c != 0x1b) {
		posix_set_ctrl_char(ev, (unsigned char) c);
		return true;
	}
	if (c != 0x1b) {
		ev->codepoint = c;
		ev->shift = (c >= 'A' && c <= 'Z'); /* inferred, terminals do not report Shift */
		return true;
	}

	/* ESC: either a bare Escape key, Alt + key, or the start of a CSI
	 * (ESC [ ...) / SS3 (ESC O ...) sequence. */
	if (!posix_wait_readable(STDIN_FILENO, 50)) {
		ev->key = CONSOLE_KEY_ESCAPE;
		return true;
	}

	{
		unsigned char seq[8] = {0};
		int len = 0;
		unsigned char b;
		ssize_t n;

		do { n = read(STDIN_FILENO, &b, 1); } while (n < 0 && errno == EINTR);
		if (n <= 0) {
			ev->key = CONSOLE_KEY_ESCAPE;
			return true;
		}

		if (b != '[' && b != 'O') {
			/* Alt + key */
			ev->alt = true;
			if (b == 0x1b) { ev->key = CONSOLE_KEY_ESCAPE; }
			else if (b == '\r' || b == '\n') { ev->key = CONSOLE_KEY_ENTER; }
			else if (b == '\t') { ev->key = CONSOLE_KEY_TAB; }
			else if (b == 127 || b == 8) { ev->key = CONSOLE_KEY_BACKSPACE; }
			else if (b < 32) { posix_set_ctrl_char(ev, b); }
			else if (b < 0x80) {
				ev->codepoint = b;
				ev->shift = (b >= 'A' && b <= 'Z');
			} else {
				ev->codepoint = posix_utf8_finish(b);
			}
			return true;
		}

		seq[len++] = b;

		/* Read the rest of the sequence: digits/';' then a final letter/~ */
		while (len < (int) sizeof(seq) - 1) {
			if (!posix_wait_readable(STDIN_FILENO, 50)) break;
			do { n = read(STDIN_FILENO, &b, 1); } while (n < 0 && errno == EINTR);
			if (n <= 0) break;
			seq[len++] = b;
			if (isalpha(b) || b == '~') break;
		}

		{
			unsigned char final = seq[len - 1];
			const char *params = (const char *) (seq + 1);
			const char *semi = strchr(params, ';');
			int code = atoi(params);

			if (semi) {
				posix_apply_modifier_param(ev, atoi(semi + 1));
			}

			switch (final) {
				case 'A': ev->key = CONSOLE_KEY_UP; break;
				case 'B': ev->key = CONSOLE_KEY_DOWN; break;
				case 'C': ev->key = CONSOLE_KEY_RIGHT; break;
				case 'D': ev->key = CONSOLE_KEY_LEFT; break;
				case 'H': ev->key = CONSOLE_KEY_HOME; break;
				case 'F': ev->key = CONSOLE_KEY_END; break;
				case 'P': ev->key = CONSOLE_KEY_F1; break;
				case 'Q': ev->key = CONSOLE_KEY_F2; break;
				case 'R': ev->key = CONSOLE_KEY_F3; break;
				case 'S': ev->key = CONSOLE_KEY_F4; break;
				case 'Z': ev->key = CONSOLE_KEY_TAB; ev->shift = true; break; /* Shift+Tab */
				case '~':
					switch (code) {
						case 1: ev->key = CONSOLE_KEY_HOME; break;
						case 2: ev->key = CONSOLE_KEY_INSERT; break;
						case 3: ev->key = CONSOLE_KEY_DELETE; break;
						case 4: ev->key = CONSOLE_KEY_END; break;
						case 5: ev->key = CONSOLE_KEY_PAGE_UP; break;
						case 6: ev->key = CONSOLE_KEY_PAGE_DOWN; break;
						case 15: ev->key = CONSOLE_KEY_F5; break;
						case 17: ev->key = CONSOLE_KEY_F6; break;
						case 18: ev->key = CONSOLE_KEY_F7; break;
						case 19: ev->key = CONSOLE_KEY_F8; break;
						case 20: ev->key = CONSOLE_KEY_F9; break;
						case 21: ev->key = CONSOLE_KEY_F10; break;
						case 23: ev->key = CONSOLE_KEY_F11; break;
						case 24: ev->key = CONSOLE_KEY_F12; break;
						default: break;
					}
					break;
				default: break;
			}
		}
		return true;
	}
}

zend_long posix_common_read_key(console_object *obj)
{
	console_key_event_t ev;

	if (!posix_common_read_event(obj, &ev)) {
		return CONSOLE_KEY_UNKNOWN;
	}
	return ev.key;
}

bool posix_common_key_available(console_object *obj)
{
	(void) obj;
	return posix_wait_readable(STDIN_FILENO, 0);
}

/* ------------------------------------------------------------------ */
/* Terminal modes                                                      */
/* ------------------------------------------------------------------ */

bool posix_common_enable_raw_mode(console_object *obj)
{
	posix_backend_data *data = posix_common_data(obj);
	struct termios raw;

	if (!isatty(STDIN_FILENO)) {
		return false;
	}
	if (!data->termios_saved) {
		if (tcgetattr(STDIN_FILENO, &data->orig_termios) != 0) {
			return false;
		}
		data->termios_saved = true;
	}
	raw = data->orig_termios;
	raw.c_iflag &= ~(unsigned long) (BRKINT | ICRNL | INPCK | ISTRIP | IXON);
	raw.c_oflag &= ~(unsigned long) (OPOST);
	raw.c_cflag |= (unsigned long) (CS8);
	raw.c_lflag &= ~(unsigned long) (ECHO | ICANON | IEXTEN | ISIG);
	raw.c_cc[VMIN] = 1;
	raw.c_cc[VTIME] = 0;

	if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) {
		return false;
	}
	data->raw_mode_active = true;
	data->echo_active = false;
	data->canonical_active = false;
	return true;
}

bool posix_common_disable_raw_mode(console_object *obj)
{
	posix_backend_data *data = posix_common_data(obj);
	if (!data->termios_saved) {
		return true;
	}
	if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &data->orig_termios) != 0) {
		return false;
	}
	data->raw_mode_active = false;
	data->echo_active = true;
	data->canonical_active = true;
	return true;
}

static bool posix_set_lflag(console_object *obj, tcflag_t flag, bool enabled)
{
	posix_backend_data *data = posix_common_data(obj);
	struct termios t;

	if (!isatty(STDIN_FILENO)) {
		return false;
	}
	if (tcgetattr(STDIN_FILENO, &t) != 0) {
		return false;
	}
	if (!data->termios_saved) {
		data->orig_termios = t;
		data->termios_saved = true;
	}
	if (enabled) {
		t.c_lflag |= flag;
	} else {
		t.c_lflag &= ~flag;
	}
	return tcsetattr(STDIN_FILENO, TCSANOW, &t) == 0;
}

bool posix_common_enable_echo(console_object *obj)
{
	if (posix_set_lflag(obj, ECHO, true)) {
		posix_common_data(obj)->echo_active = true;
		return true;
	}
	return false;
}

bool posix_common_disable_echo(console_object *obj)
{
	if (posix_set_lflag(obj, ECHO, false)) {
		posix_common_data(obj)->echo_active = false;
		return true;
	}
	return false;
}

bool posix_common_set_canonical_mode(console_object *obj, bool enabled)
{
	if (posix_set_lflag(obj, ICANON, enabled)) {
		posix_common_data(obj)->canonical_active = enabled;
		return true;
	}
	return false;
}

/* ------------------------------------------------------------------ */
/* Cursor manipulation                                                  */
/* ------------------------------------------------------------------ */

bool posix_common_get_cursor_position(console_object *obj, int *x, int *y)
{
	char buf[32];
	size_t i = 0;
	int row = 0, col = 0;
	(void) obj;

	if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
		*x = 0; *y = 0;
		return false;
	}

	posix_common_write("\x1b[6n", 4);

	while (i < sizeof(buf) - 1) {
		if (!posix_wait_readable(STDIN_FILENO, 200)) break;
		if (read(STDIN_FILENO, buf + i, 1) <= 0) break;
		if (buf[i] == 'R') { i++; break; }
		i++;
	}
	buf[i] = '\0';

	if (sscanf(buf, "\x1b[%d;%dR", &row, &col) == 2) {
		*x = col - 1;
		*y = row - 1;
		return true;
	}
	*x = 0; *y = 0;
	return false;
}

void posix_common_set_cursor_position(console_object *obj, int x, int y)
{
	(void) obj;
	posix_common_writef("\x1b[%d;%dH", y + 1, x + 1);
}

void posix_common_move_cursor(console_object *obj, console_move_direction dir, int count)
{
	char letter;
	(void) obj;
	if (count <= 0) count = 1;
	switch (dir) {
		case CONSOLE_MOVE_UP: letter = 'A'; break;
		case CONSOLE_MOVE_DOWN: letter = 'B'; break;
		case CONSOLE_MOVE_RIGHT: letter = 'C'; break;
		case CONSOLE_MOVE_LEFT: letter = 'D'; break;
		default: return;
	}
	posix_common_writef("\x1b[%d%c", count, letter);
}

void posix_common_show_cursor(console_object *obj) { (void) obj; posix_common_write("\x1b[?25h", 6); }
void posix_common_hide_cursor(console_object *obj) { (void) obj; posix_common_write("\x1b[?25l", 6); }

/* ------------------------------------------------------------------ */
/* Capabilities                                                        */
/* ------------------------------------------------------------------ */

void posix_common_get_capabilities(console_object *obj, php_console_caps_t *caps)
{
	const char *term = getenv("TERM");
	const char *colorterm = getenv("COLORTERM");
	const char *lang = getenv("LANG");
	const char *ci = getenv("CI");
	bool is_tty = isatty(STDOUT_FILENO);
	(void) obj;

	memset(caps, 0, sizeof(*caps));

	if (!term || strcmp(term, "dumb") == 0) {
		/* No usable terminal: everything stays false except what is
		 * architecturally possible (raw mode toggling itself). */
		caps->raw_mode = isatty(STDIN_FILENO);
		return;
	}

	caps->color = is_tty && !(ci && *ci);
	caps->color256 = caps->color && (strstr(term, "256color") != NULL || (colorterm && *colorterm));
	caps->true_color = caps->color && colorterm &&
		(strcmp(colorterm, "truecolor") == 0 || strcmp(colorterm, "24bit") == 0);
	caps->unicode = lang && (strstr(lang, "UTF-8") != NULL || strstr(lang, "utf8") != NULL);
	caps->cursor = caps->color;
	caps->text_attributes = caps->color;
	caps->alternate_screen = caps->color && strstr(term, "dumb") == NULL;
	caps->mouse = caps->color; /* best-effort: most modern terminals support X11 mouse reporting */
	caps->raw_mode = isatty(STDIN_FILENO);
}

bool posix_common_is_interactive(console_object *obj)
{
	(void) obj;
	return isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
}

/* ------------------------------------------------------------------ */
/* Terminal metadata                                                   */
/* ------------------------------------------------------------------ */

void posix_common_set_title(console_object *obj, const char *title)
{
	(void) obj;
	posix_common_write("\x1b]0;", 4);
	posix_common_write(title, strlen(title));
	posix_common_write("\x07", 1);
}

zend_string *posix_common_get_title(console_object *obj)
{
	/* Querying the title (XTerm control sequence \x1b[21t) is
	 * inconsistently supported and considered a security risk by many
	 * terminal emulators (disabled by default), so we do not attempt
	 * the round-trip query here. Callers that need the title should
	 * track it themselves after calling setTitle(). */
	(void) obj;
	return NULL;
}

void posix_common_beep(console_object *obj) { (void) obj; posix_common_write("\x07", 1); }
