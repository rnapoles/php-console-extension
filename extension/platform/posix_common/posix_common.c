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
#include "php_console_util.h"
#include "php_console.h"
#include "php_streams.h"
#include "ext/standard/php_string.h"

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
#include <poll.h>
#include <limits.h>

posix_backend_data *posix_common_data(console_object *obj)
{
	return (posix_backend_data *) obj->backend_data;
}

/*
 * Terminal I/O goes through PHP streams (dup of fd 0 / fd 1 opened with
 * php://stdin and php://stdout) so it follows PHP's stream layer. Only the
 * operations that have no stream equivalent -- termios, ioctl, poll, isatty
 * -- use the raw descriptors, which refer to the same open file descriptions.
 * The streams are request-scoped (CONSOLE_G) and closed in RSHUTDOWN.
 */
static php_stream *posix_stream(bool input)
{
	php_stream **slot = input ? &CONSOLE_G(term_in) : &CONSOLE_G(term_out);

	if (*slot == NULL) {
		php_stream *st = php_stream_open_wrapper(input ? "php://stdin" : "php://stdout",
			input ? "rb" : "wb", 0, NULL);
		if (st != NULL) {
			if (input) {
				/* Never buffer ahead: poll() and the termios modes must
				 * see exactly the bytes that have been consumed. */
				(void) php_stream_set_option(st, PHP_STREAM_OPTION_READ_BUFFER,
					PHP_STREAM_BUFFER_NONE, NULL);
			}
#ifdef PHP_STREAM_FLAG_SUPPRESS_ERRORS
			st->flags |= PHP_STREAM_FLAG_SUPPRESS_ERRORS;
#endif
			*slot = st;
		}
	}
	return *slot;
}

/* Reads one byte from the terminal; false on EOF or error. */
static bool posix_read_byte(unsigned char *out)
{
	php_stream *in = posix_stream(true);
	int tries;

	if (in == NULL) {
		return false;
	}
	for (tries = 0; tries < 8; tries++) {
		ssize_t n = php_stream_read(in, (char *) out, 1);
		if (n > 0) {
			return true;
		}
		if (n == 0 || errno != EINTR) {
			return false;
		}
	}
	return false;
}

bool posix_common_write(const char *data, size_t len)
{
	php_stream *out;
	size_t total = 0;
	int stalls = 0;

	if (len == 0) {
		return true;
	}
	if (data == NULL) {
		return false;
	}
	out = posix_stream(false);
	if (out == NULL) {
		return false;
	}
	while (total < len) {
		ssize_t written = php_stream_write(out, data + total, len - total);
		if (written > 0) {
			total += (size_t) written;
			continue;
		}
		/* 0 / -1: non-blocking stdout (EAGAIN) or an interrupted call. Wait
		 * (bounded) instead of dropping the tail of an escape sequence. */
		if (stalls++ >= 50) {
			break;
		}
		{
			struct pollfd pfd;
			pfd.fd = STDOUT_FILENO;
			pfd.events = POLLOUT;
			pfd.revents = 0;
			(void) poll(&pfd, 1, 100);
		}
	}
	return total == len;
}

/* Returns a request-scoped copy of an environment variable or NULL if it is
 * unset. The read happens under the TSRM environment lock in ZTS builds, the
 * same protection PHP's own getenv() uses against a concurrent putenv(). */
zend_string *posix_common_getenv(const char *name)
{
	const char *value;
	zend_string *copy = NULL;

	if (name == NULL) {
		return NULL;
	}
#if defined(ZTS) && PHP_VERSION_ID >= 80100
	tsrm_env_lock();
#endif
	value = getenv(name);
	if (value != NULL) {
		copy = zend_string_init(value, strlen(value), 0);
	}
#if defined(ZTS) && PHP_VERSION_ID >= 80100
	tsrm_env_unlock();
#endif
	return copy;
}

/* `fmt` must be a literal (all callers are). Output that would be truncated is
 * dropped entirely, never written half-formed, and reported as false. */
bool posix_common_writef(const char *fmt, ...)
{
	char *buf = NULL;
	va_list args;
	size_t n;
	bool ok;

	if (fmt == NULL) {
		return false;
	}
	va_start(args, fmt);
	n = vspprintf(&buf, 0, fmt, args); /* emalloc'd, exactly sized: no truncation */
	va_end(args);

	if (buf == NULL) {
		return false;
	}
	ok = n > 0 && posix_common_write(buf, n);
	efree(buf);
	return ok;
}

/* ------------------------------------------------------------------ */
/* Lifecycle                                                           */
/* ------------------------------------------------------------------ */

bool posix_common_init(console_object *obj)
{
	posix_backend_data *data = pecalloc(1, sizeof(posix_backend_data), 0);
	if (data == NULL) {
		return false;
	}
	data->termios_saved = false;
	data->raw_mode_active = false;
	data->echo_active = true;
	data->canonical_active = true;
	data->pushback = -1;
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
	if (data->termios_saved
		&& (data->raw_mode_active || !data->echo_active || !data->canonical_active)) {
		/* Also covers disableEcho() / setCanonicalMode(false), not only raw mode. */
		(void) tcsetattr(STDIN_FILENO, TCSANOW, &data->orig_termios); /* best effort */
	}
	/* Only touch the terminal when the script left it modified, and never
	 * write escape codes into pipes/files (they would end up in the
	 * script's output, e.g. in PHPT tests or when redirecting to a log). */
	if (!obj->cursor_visible && isatty(STDOUT_FILENO)) {
		(void) posix_common_write("\x1b[?25h", 6); /* make the cursor visible again */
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

/* Parses a COLUMNS/LINES style variable; only 1..32767 is accepted. */
static bool posix_env_dimension(const char *name, int *out)
{
	zend_string *value = posix_common_getenv(name);
	char *end = NULL;
	zend_long v;
	bool ok;

	if (value == NULL) {
		return false;
	}
	v = ZEND_STRTOL(ZSTR_VAL(value), &end, 10);
	ok = end != ZSTR_VAL(value) && *end == '\0' && v >= 1 && v <= CONSOLE_MAX_COORD;
	if (ok) {
		*out = (int) v;
	}
	zend_string_release(value);
	return ok;
}

bool posix_common_get_size(console_object *obj, int *width, int *height)
{
	struct winsize ws = {0};
	(void) obj;
	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1 || ws.ws_col == 0 || ws.ws_row == 0) {
		int w = 80, h = 24;
		bool have_cols = posix_env_dimension("COLUMNS", &w);
		bool have_lines = posix_env_dimension("LINES", &h);
		*width = w;
		*height = h;
		return have_cols && have_lines;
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

/* Given an already-read first byte, reads the rest of a UTF-8 sequence and
 * returns the Unicode codepoint. Strict decoder: overlong forms, surrogates,
 * values above U+10FFFF, stray continuation bytes and truncated sequences all
 * yield U+FFFD. A byte that interrupts a sequence is pushed back, not lost. */
static zend_long posix_utf8_finish(console_object *obj, unsigned char c)
{
	posix_backend_data *data = posix_common_data(obj);
	int extra;
	zend_long cp, min;

	if (c < 0x80) {
		return c;
	}
	if (c >= 0xC2 && c <= 0xDF)      { extra = 1; cp = c & 0x1F; min = 0x80; }
	else if ((c & 0xF0) == 0xE0)     { extra = 2; cp = c & 0x0F; min = 0x800; }
	else if (c >= 0xF0 && c <= 0xF4) { extra = 3; cp = c & 0x07; min = 0x10000; }
	else { return 0xFFFD; }

	while (extra-- > 0) {
		unsigned char cc = 0;
		if (!posix_read_byte(&cc)) {
			return 0xFFFD;
		}
		if ((cc & 0xC0) != 0x80) {
			if (data) {
				data->pushback = cc;
			}
			console_secure_wipe(&cc, sizeof(cc));
			return 0xFFFD;
		}
		cp = (cp << 6) | (cc & 0x3F);
		console_secure_wipe(&cc, sizeof(cc)); /* typed input may be a password */
	}
	if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
		return 0xFFFD;
	}
	return cp;
}

zend_long posix_common_read_char(console_object *obj)
{
	posix_backend_data *data = posix_common_data(obj);
	unsigned char c = 0;
	zend_long result;

	if (data && data->pushback >= 0) {
		c = (unsigned char) data->pushback;
		data->pushback = -1;
	} else if (!posix_read_byte(&c)) {
		return -1;
	}

	result = posix_utf8_finish(obj, c);
	console_secure_wipe(&c, sizeof(c)); /* typed input may be a password */
	return result;
}

/* poll() instead of select(): no FD_SETSIZE limit, no fd_set to overflow. */
static bool posix_wait_readable(int fd, int timeout_ms)
{
	struct pollfd pfd;

	pfd.fd = fd;
	pfd.events = POLLIN;
	pfd.revents = 0;
	return poll(&pfd, 1, timeout_ms) > 0;
}

/* Parses an unsigned decimal parameter of an escape sequence: at most 5 digits
 * (so no overflow is possible). Returns -1 if there is no digit. `*end` is set
 * to the first unparsed character. */
static int posix_parse_param(const char *s, const char **end)
{
	int v = 0;
	int digits = 0;

	while (digits < 5 && s[digits] >= '0' && s[digits] <= '9') {
		v = v * 10 + (s[digits] - '0');
		digits++;
	}
	*end = s + digits;
	return digits > 0 ? v : -1;
}

/* xterm modifier parameter: 1 + (shift=1, alt=2, ctrl=4, meta=8). */
static void posix_apply_modifier_param(console_key_event_t *ev, int m)
{
	if (m > 1 && m <= 99999) {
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
		unsigned char b = 0;

		if (!posix_read_byte(&b)) {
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
				ev->codepoint = posix_utf8_finish(obj, b);
			}
			return true;
		}

		seq[len++] = b;

		/* Read the rest of the sequence: digits/';' then a final letter/~ */
		while (len < (int) sizeof(seq) - 1) {
			if (!posix_wait_readable(STDIN_FILENO, 50)) break;
			if (!posix_read_byte(&b)) break;
			seq[len++] = b;
			if (isalpha(b) || b == '~') break;
		}

		{
			unsigned char final = seq[len - 1];
			const char *params = (const char *) (seq + 1);
			const char *after = params;
			int code = posix_parse_param(params, &after);

			if (*after == ';') {
				const char *after_mod = after;
				posix_apply_modifier_param(ev, posix_parse_param(after + 1, &after_mod));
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
	posix_backend_data *data = posix_common_data(obj);
	if (data && data->pushback >= 0) {
		return true;
	}
	return posix_wait_readable(STDIN_FILENO, 0);
}

/* ------------------------------------------------------------------ */
/* Terminal modes                                                      */
/* ------------------------------------------------------------------ */

bool posix_common_enable_raw_mode(console_object *obj)
{
	posix_backend_data *data = posix_common_data(obj);
	struct termios raw = {0};

	if (data == NULL || !isatty(STDIN_FILENO)) {
		return false;
	}
	if (!data->termios_saved) {
		if (tcgetattr(STDIN_FILENO, &data->orig_termios) != 0) {
			return false;
		}
		data->termios_saved = true;
	}
	raw = data->orig_termios;
	raw.c_iflag &= (tcflag_t) ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
	raw.c_oflag &= (tcflag_t) ~(OPOST);
	raw.c_cflag |= (tcflag_t) (CS8);
	raw.c_lflag &= (tcflag_t) ~(ECHO | ICANON | IEXTEN | ISIG);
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
	if (data == NULL) {
		return false;
	}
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
	struct termios t = {0};

	if (data == NULL || !isatty(STDIN_FILENO)) {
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
		t.c_lflag &= (tcflag_t) ~flag;
	}
	return tcsetattr(STDIN_FILENO, TCSANOW, &t) == 0;
}

bool posix_common_enable_echo(console_object *obj)
{
	if (posix_set_lflag(obj, ECHO, true)) {
		posix_common_data(obj)->echo_active = true; /* non-NULL: set_lflag checked it */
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

/* Strictly parses a cursor position report "ESC [ row ; col R". */
static bool posix_parse_cpr(const char *buf, int *row, int *col)
{
	const char *p = buf;
	int r, c;

	if (p[0] != '\x1b' || p[1] != '[') {
		return false;
	}
	r = posix_parse_param(p + 2, &p);
	if (r < 1 || *p != ';') {
		return false;
	}
	c = posix_parse_param(p + 1, &p);
	if (c < 1 || p[0] != 'R' || p[1] != '\0') {
		return false;
	}
	*row = r;
	*col = c;
	return true;
}

bool posix_common_get_cursor_position(console_object *obj, int *x, int *y)
{
	char buf[32] = {0};
	size_t i = 0;
	int row = 0, col = 0;
	(void) obj;

	*x = 0;
	*y = 0;
	if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
		return false;
	}

	if (!posix_common_write("\x1b[6n", 4)) {
		return false;
	}

	while (i < sizeof(buf) - 1) {
		if (!posix_wait_readable(STDIN_FILENO, 200)) break;
		{
			unsigned char ch = 0;
			if (!posix_read_byte(&ch)) break;
			buf[i] = (char) ch;
		}
		if (buf[i] == 'R') { i++; break; }
		i++;
	}
	buf[i] = '\0';

	if (posix_parse_cpr(buf, &row, &col)) {
		*x = col - 1;
		*y = row - 1;
		return true;
	}
	return false;
}

void posix_common_set_cursor_position(console_object *obj, int x, int y)
{
	(void) obj;
	/* Backend entry points are called with already validated values, but
	 * clamp anyway so x + 1 / y + 1 can never overflow. */
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x > CONSOLE_MAX_COORD) x = CONSOLE_MAX_COORD;
	if (y > CONSOLE_MAX_COORD) y = CONSOLE_MAX_COORD;
	(void) posix_common_writef("\x1b[%d;%dH", y + 1, x + 1);
}

void posix_common_move_cursor(console_object *obj, console_move_direction dir, int count)
{
	char letter;
	(void) obj;
	if (count <= 0) count = 1;
	if (count > CONSOLE_MAX_COORD) count = CONSOLE_MAX_COORD;
	switch (dir) {
		case CONSOLE_MOVE_UP: letter = 'A'; break;
		case CONSOLE_MOVE_DOWN: letter = 'B'; break;
		case CONSOLE_MOVE_RIGHT: letter = 'C'; break;
		case CONSOLE_MOVE_LEFT: letter = 'D'; break;
		default: return;
	}
	(void) posix_common_writef("\x1b[%d%c", count, letter);
}

void posix_common_show_cursor(console_object *obj) { (void) obj; posix_common_write("\x1b[?25h", 6); }
void posix_common_hide_cursor(console_object *obj) { (void) obj; posix_common_write("\x1b[?25l", 6); }

/* ------------------------------------------------------------------ */
/* Capabilities                                                        */
/* ------------------------------------------------------------------ */

void posix_common_get_capabilities(console_object *obj, php_console_caps_t *caps)
{
	zend_string *term_z = posix_common_getenv("TERM");
	zend_string *colorterm_z = posix_common_getenv("COLORTERM");
	zend_string *lang_z = posix_common_getenv("LANG");
	zend_string *ci_z = posix_common_getenv("CI");
	const char *term = term_z ? ZSTR_VAL(term_z) : NULL;
	const char *colorterm = colorterm_z ? ZSTR_VAL(colorterm_z) : NULL;
	const char *lang = lang_z ? ZSTR_VAL(lang_z) : NULL;
	const char *ci = ci_z ? ZSTR_VAL(ci_z) : NULL;
	bool is_tty = isatty(STDOUT_FILENO);
	(void) obj;

	memset(caps, 0, sizeof(*caps));

	if (!term || strcmp(term, "dumb") == 0) {
		/* No usable terminal: everything stays false except what is
		 * architecturally possible (raw mode toggling itself). */
		caps->raw_mode = isatty(STDIN_FILENO);
	} else {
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

	if (term_z) zend_string_release(term_z);
	if (colorterm_z) zend_string_release(colorterm_z);
	if (lang_z) zend_string_release(lang_z);
	if (ci_z) zend_string_release(ci_z);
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
