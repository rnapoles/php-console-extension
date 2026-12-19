/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * console_windows.c
 *
 * Windows backend with two rendering modes, chosen once at init():
 *
 *  1. VT mode (preferred). At startup we try to enable
 *     ENABLE_VIRTUAL_TERMINAL_PROCESSING on the output handle
 *     (Windows 10 1511+ conhost, Windows Terminal). When that works,
 *     colors, all seven text attributes, clearing, save/restore cursor
 *     and the alternate screen (DEC private mode 1049) are driven with
 *     ANSI escape sequences, exactly like the POSIX backend. This also
 *     enables 256-color / true-color capable terminals.
 *
 *  2. Legacy mode (fallback). If VT processing cannot be enabled (old
 *     Windows, or an unsupported host) or it is disabled with the
 *     PHP_CONSOLE_NO_VT=1 environment variable, everything falls back to
 *     the native Windows Console API: GetConsoleScreenBufferInfo,
 *     FillConsoleOutputCharacter/Attribute, SetConsoleTextAttribute
 *     (16 colors; bold, underline and reverse only) and a genuine
 *     second screen buffer (CreateConsoleScreenBuffer /
 *     SetConsoleActiveScreenBuffer) for the alternate screen.
 *
 * In both modes cursor positioning, window size, title, input and
 * terminal modes use the native Console API, because it reports exact
 * buffer coordinates and works on every supported Windows version.
 */

#if defined(PHP_WIN32)

#include "console_windows.h"
#include <limits.h>
#include "php_console_object.h"
#include "php_console_enums.h"

#include <windows.h>
#include <io.h>
#include <stdio.h>
#include <string.h>

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
# define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

typedef struct _win_backend_data {
	HANDLE h_in;
	HANDLE h_out;          /* currently active output handle */
	HANDLE h_out_primary;  /* the real console screen buffer */
	HANDLE h_out_alt;      /* alternate screen buffer, or NULL */

	DWORD orig_in_mode;
	DWORD orig_out_mode;
	WORD  default_attrs;
	WORD  current_attrs;

	COORD saved_cursor;
	bool  cursor_saved;

	bool  in_mode_valid;   /* GetConsoleMode(h_in) succeeded, orig_in_mode is real */
	bool  vt_enabled;      /* true when ANSI/VT output processing is active */
	bool  vt_alt;          /* VT alternate screen (1049) currently active */
	bool  vt_bold;         /* SGR 1 active (needed because SGR 22 clears bold and dim) */
	bool  vt_dim;          /* SGR 2 active */
} win_backend_data;

static win_backend_data *wdata(console_object *obj)
{
	return (win_backend_data *) obj->backend_data;
}

/* ------------------------------------------------------------------ */
/* VT (ANSI escape sequence) support                                    */
/* ------------------------------------------------------------------ */

static void win_vt_write(win_backend_data *d, const char *s, size_t len)
{
	DWORD written = 0;
	if (d == NULL || s == NULL || len == 0 || len > (size_t) MAXDWORD) {
		return;
	}
	(void) WriteConsoleA(d->h_out, s, (DWORD) len, &written, NULL); /* best effort */
}

#define WIN_VT(d, literal) win_vt_write((d), (literal), sizeof(literal) - 1)

static bool win_try_enable_vt(win_backend_data *d)
{
	DWORD mode;
	char buf[8];
	DWORD n;

	/* PHP_CONSOLE_NO_VT=1 forces the legacy API (useful for testing the
	 * fallback). A value of "0" or an empty variable does not disable VT. */
	n = GetEnvironmentVariableA("PHP_CONSOLE_NO_VT", buf, (DWORD) sizeof(buf));
	if (n > 0 && !(n < sizeof(buf) && buf[0] == '0')) {
		return false;
	}

	if (d->h_out_primary == NULL || d->h_out_primary == INVALID_HANDLE_VALUE) {
		return false;
	}
	/* Fails when stdout is redirected to a file or pipe: not a console. */
	if (!GetConsoleMode(d->h_out_primary, &mode)) {
		return false;
	}
	if (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) {
		return true;
	}
	/* Fails with ERROR_INVALID_PARAMETER on Windows older than 10 1511. */
	return SetConsoleMode(d->h_out_primary, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
}

/* ------------------------------------------------------------------ */
/* UTF-8 <-> UTF-16 helpers (PHP strings here are treated as UTF-8)   */
/* ------------------------------------------------------------------ */

static wchar_t *utf8_to_wide(const char *s)
{
	int wlen;
	wchar_t *w;
	if (s == NULL) return NULL;
	wlen = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
	if (wlen <= 0) return NULL;
	w = (wchar_t *) safe_emalloc((size_t) wlen, sizeof(wchar_t), 0); /* overflow-checked, request-scoped */
	if (!w) return NULL;
	if (MultiByteToWideChar(CP_UTF8, 0, s, -1, w, wlen) <= 0) {
		efree(w);
		return NULL;
	}
	w[wlen - 1] = L'\0';
	return w;
}

static zend_string *wide_to_utf8(const wchar_t *w)
{
	int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
	zend_string *s;
	if (len <= 0) return NULL;
	s = zend_string_alloc((size_t) len - 1, 0);
	if (WideCharToMultiByte(CP_UTF8, 0, w, -1, ZSTR_VAL(s), len, NULL, NULL) <= 0) {
		/* Never hand uninitialized heap memory back to PHP. */
		zend_string_efree(s);
		return NULL;
	}
	ZSTR_VAL(s)[ZSTR_LEN(s)] = '\0';
	return s;
}

/* ------------------------------------------------------------------ */
/* Lifecycle                                                            */
/* ------------------------------------------------------------------ */

static bool win_init(console_object *obj)
{
	win_backend_data *d = ecalloc(1, sizeof(win_backend_data));
	CONSOLE_SCREEN_BUFFER_INFO info = {0};

	if (!d) {
		return false;
	}

	d->h_in = GetStdHandle(STD_INPUT_HANDLE);
	d->h_out_primary = GetStdHandle(STD_OUTPUT_HANDLE);
	d->h_out = d->h_out_primary;
	d->h_out_alt = NULL;

	if (d->h_in != INVALID_HANDLE_VALUE) {
		d->in_mode_valid = GetConsoleMode(d->h_in, &d->orig_in_mode) != 0;
	}
	if (d->h_out != INVALID_HANDLE_VALUE) {
		GetConsoleMode(d->h_out, &d->orig_out_mode);
	}
	d->vt_enabled = win_try_enable_vt(d);
	if (GetConsoleScreenBufferInfo(d->h_out, &info)) {
		d->default_attrs = info.wAttributes;
		d->current_attrs = info.wAttributes;
	} else {
		d->default_attrs = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
		d->current_attrs = d->default_attrs;
	}

	obj->backend_data = d;
	return true;
}

static void win_shutdown(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (!d) return;

	if (d->vt_enabled) {
		if (d->vt_alt) {
			WIN_VT(d, "\x1b[?1049l");
		}
		WIN_VT(d, "\x1b[0m");
	}
	if (d->h_out_alt) {
		SetConsoleActiveScreenBuffer(d->h_out_primary);
		CloseHandle(d->h_out_alt);
	}
	if (d->in_mode_valid) {
		SetConsoleMode(d->h_in, d->orig_in_mode);
	}
	SetConsoleTextAttribute(d->h_out_primary, d->default_attrs);
	{
		CONSOLE_CURSOR_INFO ci = {0};
		if (GetConsoleCursorInfo(d->h_out_primary, &ci)) {
			ci.bVisible = TRUE;
			SetConsoleCursorInfo(d->h_out_primary, &ci);
		}
	}
	if (d->vt_enabled) {
		SetConsoleMode(d->h_out_primary, d->orig_out_mode);
	}
	efree(d);
	obj->backend_data = NULL;
}

/* ------------------------------------------------------------------ */
/* Screen and terminal control                                         */
/* ------------------------------------------------------------------ */

static void win_fill_region(console_object *obj, COORD start, DWORD count)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	DWORD written;
	FillConsoleOutputCharacterW(d->h_out, L' ', count, start, &written);
	FillConsoleOutputAttribute(d->h_out, d->current_attrs, count, start, &written);
}

static void win_clear(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		WIN_VT(d, "\x1b[2J\x1b[H");
		return;
	}
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	COORD origin = {0, 0};
	if (!GetConsoleScreenBufferInfo(d->h_out, &info)) return;
	win_fill_region(obj, origin, (DWORD) info.dwSize.X * (DWORD) info.dwSize.Y);
	SetConsoleCursorPosition(d->h_out, origin);
}

static void win_clear_line(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		WIN_VT(d, "\x1b[2K");
		return;
	}
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	COORD start = {0};
	if (!GetConsoleScreenBufferInfo(d->h_out, &info)) return;
	start.X = 0;
	start.Y = info.dwCursorPosition.Y;
	win_fill_region(obj, start, (DWORD) info.dwSize.X);
}

static void win_clear_to_eol(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		WIN_VT(d, "\x1b[0K");
		return;
	}
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	if (!GetConsoleScreenBufferInfo(d->h_out, &info)) return;
	win_fill_region(obj, info.dwCursorPosition, (DWORD) (info.dwSize.X - info.dwCursorPosition.X));
}

static void win_clear_to_bol(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		WIN_VT(d, "\x1b[1K");
		return;
	}
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	COORD start = {0};
	if (!GetConsoleScreenBufferInfo(d->h_out, &info)) return;
	start.X = 0;
	start.Y = info.dwCursorPosition.Y;
	win_fill_region(obj, start, (DWORD) (info.dwCursorPosition.X + 1));
}

static void win_clear_to_eos(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		WIN_VT(d, "\x1b[0J");
		return;
	}
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	DWORD remaining;
	if (!GetConsoleScreenBufferInfo(d->h_out, &info)) return;
	remaining = (DWORD) (info.dwSize.X - info.dwCursorPosition.X)
		+ (DWORD) (info.dwSize.X) * (DWORD) (info.dwSize.Y - info.dwCursorPosition.Y - 1);
	win_fill_region(obj, info.dwCursorPosition, remaining);
}

static void win_clear_to_bos(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		WIN_VT(d, "\x1b[1J");
		return;
	}
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	COORD origin = {0, 0};
	DWORD count;
	if (!GetConsoleScreenBufferInfo(d->h_out, &info)) return;
	count = (DWORD) info.dwSize.X * (DWORD) info.dwCursorPosition.Y + (DWORD) info.dwCursorPosition.X + 1;
	win_fill_region(obj, origin, count);
}

static bool win_get_size(console_object *obj, int *width, int *height)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return false; }
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	if (!GetConsoleScreenBufferInfo(d->h_out, &info)) {
		*width = 80; *height = 24;
		return false;
	}
	*width = info.srWindow.Right - info.srWindow.Left + 1;
	*height = info.srWindow.Bottom - info.srWindow.Top + 1;
	return true;
}

static void win_save_cursor(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		WIN_VT(d, "\x1b" "7");
		return;
	}
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	if (GetConsoleScreenBufferInfo(d->h_out, &info)) {
		d->saved_cursor = info.dwCursorPosition;
		d->cursor_saved = true;
	}
}

static void win_restore_cursor(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		WIN_VT(d, "\x1b" "8");
		return;
	}
	if (d->cursor_saved) {
		SetConsoleCursorPosition(d->h_out, d->saved_cursor);
	}
}

static void win_enter_alt_screen(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	HANDLE alt;

	if (d->vt_enabled) {
		if (!d->vt_alt) {
			WIN_VT(d, "\x1b[?1049h");
			d->vt_alt = true;
		}
		return;
	}

	if (d->h_out_alt) return; /* already active */

	alt = CreateConsoleScreenBuffer(GENERIC_READ | GENERIC_WRITE,
		FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, CONSOLE_TEXTMODE_BUFFER, NULL);
	if (alt == INVALID_HANDLE_VALUE) return;

	SetConsoleTextAttribute(alt, d->current_attrs);
	SetConsoleActiveScreenBuffer(alt);
	d->h_out_alt = alt;
	d->h_out = alt;
}

static void win_leave_alt_screen(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		if (d->vt_alt) {
			WIN_VT(d, "\x1b[?1049l");
			d->vt_alt = false;
		}
		return;
	}

	if (!d->h_out_alt) return;
	SetConsoleActiveScreenBuffer(d->h_out_primary);
	CloseHandle(d->h_out_alt);
	d->h_out_alt = NULL;
	d->h_out = d->h_out_primary;
}

/* ------------------------------------------------------------------ */
/* Text attributes / colors                                            */
/* ------------------------------------------------------------------ */

static void win_set_attribute(console_object *obj, const char *attr_name, bool enabled)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	WORD bit = 0;

	if (d->vt_enabled) {
		/* SGR 22 turns off both bold and dim, so the other one is
		 * re-applied when only one of them is being disabled. */
		if (strcmp(attr_name, "bold") == 0) {
			d->vt_bold = enabled;
			if (enabled) { WIN_VT(d, "\x1b[1m"); }
			else { WIN_VT(d, "\x1b[22m"); if (d->vt_dim) WIN_VT(d, "\x1b[2m"); }
		} else if (strcmp(attr_name, "dim") == 0) {
			d->vt_dim = enabled;
			if (enabled) { WIN_VT(d, "\x1b[2m"); }
			else { WIN_VT(d, "\x1b[22m"); if (d->vt_bold) WIN_VT(d, "\x1b[1m"); }
		} else if (strcmp(attr_name, "italic") == 0) {
			if (enabled) WIN_VT(d, "\x1b[3m"); else WIN_VT(d, "\x1b[23m");
		} else if (strcmp(attr_name, "underline") == 0) {
			if (enabled) WIN_VT(d, "\x1b[4m"); else WIN_VT(d, "\x1b[24m");
		} else if (strcmp(attr_name, "blink") == 0) {
			if (enabled) WIN_VT(d, "\x1b[5m"); else WIN_VT(d, "\x1b[25m");
		} else if (strcmp(attr_name, "reverse") == 0) {
			if (enabled) WIN_VT(d, "\x1b[7m"); else WIN_VT(d, "\x1b[27m");
		} else if (strcmp(attr_name, "strikethrough") == 0) {
			if (enabled) WIN_VT(d, "\x1b[9m"); else WIN_VT(d, "\x1b[29m");
		}
		return;
	}

	/* The legacy console attribute word only natively supports bold
	 * (intensity), underline and reverse video. dim/italic/blink/
	 * strikethrough have no console-API equivalent and are no-ops
	 * here -- this is a genuine platform limitation, not an
	 * oversight. */
	if (strcmp(attr_name, "bold") == 0) bit = FOREGROUND_INTENSITY;
	else if (strcmp(attr_name, "underline") == 0) bit = COMMON_LVB_UNDERSCORE;
	else if (strcmp(attr_name, "reverse") == 0) bit = COMMON_LVB_REVERSE_VIDEO;
	else return;

	if (enabled) d->current_attrs |= bit;
	else d->current_attrs &= (WORD) ~bit;

	SetConsoleTextAttribute(d->h_out, d->current_attrs);
}

static void win_reset_attributes(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }

	if (d->vt_enabled) {
		d->vt_bold = false;
		d->vt_dim = false;
		WIN_VT(d, "\x1b[0m");
		return;
	}
	d->current_attrs = d->default_attrs;
	SetConsoleTextAttribute(d->h_out, d->current_attrs);
}

/* ANSI color index (0-7) -> base console color bits, shared by fg/bg. */
static WORD win_base_color_bits(zend_long color_index, bool background)
{
	static const WORD bits[8] = {
		0,                                                   /* BLACK */
		FOREGROUND_RED,                                      /* RED */
		FOREGROUND_GREEN,                                    /* GREEN */
		FOREGROUND_RED | FOREGROUND_GREEN,                    /* YELLOW */
		FOREGROUND_BLUE,                                     /* BLUE */
		FOREGROUND_RED | FOREGROUND_BLUE,                     /* MAGENTA */
		FOREGROUND_GREEN | FOREGROUND_BLUE,                   /* CYAN */
		FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE,  /* WHITE */
	};
	WORD v = bits[color_index & 7];
	return background ? (WORD) (v << 4) : v;
}

static void win_apply_color(console_object *obj, zend_long color, bool background)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	WORD fg_mask = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
	WORD bg_mask = BACKGROUND_RED | BACKGROUND_GREEN | BACKGROUND_BLUE | BACKGROUND_INTENSITY;
	WORD mask = background ? bg_mask : fg_mask;
	WORD value;

	if (d->vt_enabled) {
		char seq[16];
		int code;
		int len;

		if (color == CONSOLE_COLOR_DEFAULT) {
			code = background ? 49 : 39;
		} else if (color >= CONSOLE_COLOR_BLACK && color <= CONSOLE_COLOR_WHITE) {
			code = (background ? 40 : 30) + (int) (color - CONSOLE_COLOR_BLACK);
		} else if (color >= CONSOLE_COLOR_BRIGHT_BLACK && color <= CONSOLE_COLOR_BRIGHT_WHITE) {
			code = (background ? 100 : 90) + (int) (color - CONSOLE_COLOR_BRIGHT_BLACK);
		} else {
			return;
		}
		/* code is 30..107: build "ESC [ <1-3 digits> m" by hand (no printf
		 * family dependency, no symbol that may not be exported on Windows). */
		len = 0;
		seq[len++] = '\x1b';
		seq[len++] = '[';
		if (code >= 100) seq[len++] = (char) ('0' + (code / 100));
		if (code >= 10) seq[len++] = (char) ('0' + ((code / 10) % 10));
		seq[len++] = (char) ('0' + (code % 10));
		seq[len++] = 'm';
		win_vt_write(d, seq, (size_t) len);
		return;
	}

	d->current_attrs &= (WORD) ~mask;

	if (color == CONSOLE_COLOR_DEFAULT) {
		d->current_attrs |= (WORD) (d->default_attrs & mask);
	} else if (color >= CONSOLE_COLOR_BLACK && color <= CONSOLE_COLOR_WHITE) {
		value = win_base_color_bits(color, background);
		d->current_attrs |= value;
	} else if (color >= CONSOLE_COLOR_BRIGHT_BLACK && color <= CONSOLE_COLOR_BRIGHT_WHITE) {
		value = win_base_color_bits(color - CONSOLE_COLOR_BRIGHT_BLACK, background);
		value |= background ? BACKGROUND_INTENSITY : FOREGROUND_INTENSITY;
		d->current_attrs |= value;
	}

	SetConsoleTextAttribute(d->h_out, d->current_attrs);
}

static void win_set_fg_color(console_object *obj, zend_long color) { win_apply_color(obj, color, false); }
static void win_set_bg_color(console_object *obj, zend_long color) { win_apply_color(obj, color, true); }

/* ------------------------------------------------------------------ */
/* Input handling                                                      */
/* ------------------------------------------------------------------ */

static bool win_next_key_event(console_object *obj, KEY_EVENT_RECORD *out)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return false; }
	INPUT_RECORD rec = {0};
	DWORD read;

	for (;;) {
		if (!ReadConsoleInputW(d->h_in, &rec, 1, &read) || read == 0) {
			return false;
		}
		if (rec.EventType == KEY_EVENT && rec.Event.KeyEvent.bKeyDown) {
			*out = rec.Event.KeyEvent;
			SecureZeroMemory(&rec, sizeof(rec)); /* typed input may be a password */
			return true;
		}
		/* Ignore mouse/window/focus events for read()/readKey(). */
	}
}

static zend_long win_read_char(console_object *obj)
{
	KEY_EVENT_RECORD ev = {0};
	for (;;) {
		WCHAR ch;
		if (!win_next_key_event(obj, &ev)) return -1;
		ch = ev.uChar.UnicodeChar;
		if (ch == 0) {
			/* Pure navigation/function key with no character -- keep
			 * waiting, since read() promises a character. */
			continue;
		}
		if (ch >= 0xD800 && ch <= 0xDBFF) {
			/* High surrogate: combine with the low half (next event) so
			 * non-BMP characters come out as one valid codepoint. */
			KEY_EVENT_RECORD lo = {0};
			zend_long cp = 0xFFFD;
			if (win_next_key_event(obj, &lo)
				&& lo.uChar.UnicodeChar >= 0xDC00 && lo.uChar.UnicodeChar <= 0xDFFF) {
				cp = 0x10000 + (((zend_long) ch - 0xD800) << 10)
					+ ((zend_long) lo.uChar.UnicodeChar - 0xDC00);
			}
			SecureZeroMemory(&lo, sizeof(lo));
			SecureZeroMemory(&ev, sizeof(ev));
			return cp;
		}
		{
			zend_long cp = (ch >= 0xDC00 && ch <= 0xDFFF) ? 0xFFFD /* lone low surrogate */
				: (zend_long) ch;
			SecureZeroMemory(&ev, sizeof(ev)); /* typed input may be a password */
			return cp;
		}
	}
}

static zend_long win_vk_to_key(WORD vk)
{
	switch (vk) {
		case VK_RETURN: return CONSOLE_KEY_ENTER;
		case VK_ESCAPE: return CONSOLE_KEY_ESCAPE;
		case VK_TAB: return CONSOLE_KEY_TAB;
		case VK_BACK: return CONSOLE_KEY_BACKSPACE;
		case VK_DELETE: return CONSOLE_KEY_DELETE;
		case VK_INSERT: return CONSOLE_KEY_INSERT;
		case VK_HOME: return CONSOLE_KEY_HOME;
		case VK_END: return CONSOLE_KEY_END;
		case VK_PRIOR: return CONSOLE_KEY_PAGE_UP;
		case VK_NEXT: return CONSOLE_KEY_PAGE_DOWN;
		case VK_UP: return CONSOLE_KEY_UP;
		case VK_DOWN: return CONSOLE_KEY_DOWN;
		case VK_LEFT: return CONSOLE_KEY_LEFT;
		case VK_RIGHT: return CONSOLE_KEY_RIGHT;
		case VK_F1: return CONSOLE_KEY_F1;
		case VK_F2: return CONSOLE_KEY_F2;
		case VK_F3: return CONSOLE_KEY_F3;
		case VK_F4: return CONSOLE_KEY_F4;
		case VK_F5: return CONSOLE_KEY_F5;
		case VK_F6: return CONSOLE_KEY_F6;
		case VK_F7: return CONSOLE_KEY_F7;
		case VK_F8: return CONSOLE_KEY_F8;
		case VK_F9: return CONSOLE_KEY_F9;
		case VK_F10: return CONSOLE_KEY_F10;
		case VK_F11: return CONSOLE_KEY_F11;
		case VK_F12: return CONSOLE_KEY_F12;
		default: return CONSOLE_KEY_UNKNOWN;
	}
}

/* Keys that only change modifier/lock state and never produce input. */
static bool win_is_modifier_vk(WORD vk)
{
	return vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_CAPITAL
		|| vk == VK_NUMLOCK || vk == VK_SCROLL || vk == VK_LWIN || vk == VK_RWIN;
}

static bool win_read_event(console_object *obj, console_key_event_t *ev)
{
	KEY_EVENT_RECORD kev = {0};
	DWORD state;
	WCHAR ch;

	do {
		if (!win_next_key_event(obj, &kev)) return false;
	} while (win_is_modifier_vk(kev.wVirtualKeyCode));

	state = kev.dwControlKeyState;
	ch = kev.uChar.UnicodeChar;

	ev->key = win_vk_to_key(kev.wVirtualKeyCode);
	ev->codepoint = -1;
	ev->shift = (state & SHIFT_PRESSED) != 0;
	ev->alt = (state & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) != 0;
	ev->ctrl = (state & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;

	/* AltGr is reported as Ctrl+Alt: when it produced a character it is
	 * not a modifier combination. */
	if (ch != 0 && (state & RIGHT_ALT_PRESSED) && (state & LEFT_CTRL_PRESSED)) {
		ev->alt = false;
		ev->ctrl = false;
	}

	if (ev->key != CONSOLE_KEY_UNKNOWN) {
		return true;
	}

	if (ch >= 0xD800 && ch <= 0xDBFF) {
		/* High surrogate: the low half arrives as the next key event. */
		KEY_EVENT_RECORD low = {0};
		if (win_next_key_event(obj, &low)
			&& low.uChar.UnicodeChar >= 0xDC00 && low.uChar.UnicodeChar <= 0xDFFF) {
			ev->codepoint = 0x10000 + (((zend_long) ch - 0xD800) << 10)
				+ ((zend_long) low.uChar.UnicodeChar - 0xDC00);
		}
		return true;
	}

	if (ch >= 1 && ch <= 26) {
		ev->ctrl = true;
		ev->codepoint = 'a' + ch - 1;
	} else if (ch >= 27 && ch < 32) {
		ev->ctrl = true;
		ev->codepoint = ch + 64;
	} else if (ch != 0) {
		ev->codepoint = ch;
	} else if (ev->ctrl) {
		WORD vk = kev.wVirtualKeyCode;
		if (vk >= 'A' && vk <= 'Z') ev->codepoint = vk - 'A' + 'a';
		else if (vk >= '0' && vk <= '9') ev->codepoint = vk;
		else if (vk == VK_SPACE) ev->codepoint = ' ';
	}
	return true;
}

static zend_long win_read_key(console_object *obj)
{
	console_key_event_t ev;
	if (!win_read_event(obj, &ev)) return CONSOLE_KEY_UNKNOWN;
	return ev.key;
}

static bool win_key_available(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return false; }
	DWORD count = 0;
	INPUT_RECORD peek[16] = {0};
	DWORD n = 0;
	DWORD i;

	if (!GetNumberOfConsoleInputEvents(d->h_in, &count) || count == 0) {
		return false;
	}
	/* Peek without consuming, since key_available() must not remove
	 * events that read()/readKey() would otherwise see. */
	if (!PeekConsoleInputW(d->h_in, peek, count < 16 ? count : 16, &n)) {
		return false;
	}
	for (i = 0; i < n; i++) {
		if (peek[i].EventType == KEY_EVENT && peek[i].Event.KeyEvent.bKeyDown) {
			return true;
		}
	}
	return false;
}

/* ------------------------------------------------------------------ */
/* Terminal modes                                                      */
/* ------------------------------------------------------------------ */

static bool win_enable_raw_mode(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return false; }
	DWORD mode;
	if (!GetConsoleMode(d->h_in, &mode)) return false;
	mode &= (DWORD) ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT);
	return SetConsoleMode(d->h_in, mode) != 0;
}

static bool win_disable_raw_mode(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return false; }
	return d->in_mode_valid && SetConsoleMode(d->h_in, d->orig_in_mode) != 0;
}

static bool win_enable_echo(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return false; }
	DWORD mode;
	if (!GetConsoleMode(d->h_in, &mode)) return false;
	mode |= ENABLE_ECHO_INPUT;
	return SetConsoleMode(d->h_in, mode) != 0;
}

static bool win_disable_echo(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return false; }
	DWORD mode;
	if (!GetConsoleMode(d->h_in, &mode)) return false;
	mode &= (DWORD) ~ENABLE_ECHO_INPUT;
	return SetConsoleMode(d->h_in, mode) != 0;
}

static bool win_set_canonical_mode(console_object *obj, bool enabled)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return false; }
	DWORD mode;
	if (!GetConsoleMode(d->h_in, &mode)) return false;
	if (enabled) mode |= ENABLE_LINE_INPUT;
	else mode &= (DWORD) ~ENABLE_LINE_INPUT;
	return SetConsoleMode(d->h_in, mode) != 0;
}

/* ------------------------------------------------------------------ */
/* Cursor manipulation                                                  */
/* ------------------------------------------------------------------ */

static bool win_get_cursor_position(console_object *obj, int *x, int *y)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return false; }
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	if (!GetConsoleScreenBufferInfo(d->h_out, &info)) {
		*x = 0; *y = 0;
		return false;
	}
	*x = info.dwCursorPosition.X;
	*y = info.dwCursorPosition.Y;
	return true;
}

static void win_set_cursor_position(console_object *obj, int x, int y)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	COORD c = {0};
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x > SHRT_MAX) x = SHRT_MAX;
	if (y > SHRT_MAX) y = SHRT_MAX;
	c.X = (SHORT) x;
	c.Y = (SHORT) y;
	SetConsoleCursorPosition(d->h_out, c);
}

static void win_move_cursor(console_object *obj, console_move_direction dir, int count)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	CONSOLE_SCREEN_BUFFER_INFO info = {0};
	int x, y, max_x, max_y;
	if (!GetConsoleScreenBufferInfo(d->h_out, &info)) return;
	if (count <= 0) count = 1;
	/* int arithmetic, clamped to the buffer: a SHORT cast would wrap. */
	x = info.dwCursorPosition.X;
	y = info.dwCursorPosition.Y;
	max_x = info.dwSize.X > 0 ? info.dwSize.X - 1 : 0;
	max_y = info.dwSize.Y > 0 ? info.dwSize.Y - 1 : 0;
	switch (dir) {
		case CONSOLE_MOVE_UP: y -= count; break;
		case CONSOLE_MOVE_DOWN: y += count; break;
		case CONSOLE_MOVE_LEFT: x -= count; break;
		case CONSOLE_MOVE_RIGHT: x += count; break;
		default: return;
	}
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x > max_x) x = max_x;
	if (y > max_y) y = max_y;
	{
		COORD c = {0};
		c.X = (SHORT) x;
		c.Y = (SHORT) y;
		SetConsoleCursorPosition(d->h_out, c);
	}
}

static void win_show_cursor(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	CONSOLE_CURSOR_INFO ci = {0};
	if (GetConsoleCursorInfo(d->h_out, &ci)) {
		ci.bVisible = TRUE;
		SetConsoleCursorInfo(d->h_out, &ci);
	}
}

static void win_hide_cursor(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	CONSOLE_CURSOR_INFO ci = {0};
	if (GetConsoleCursorInfo(d->h_out, &ci)) {
		ci.bVisible = FALSE;
		SetConsoleCursorInfo(d->h_out, &ci);
	}
}

/* ------------------------------------------------------------------ */
/* Capabilities                                                        */
/* ------------------------------------------------------------------ */

static void win_get_capabilities(console_object *obj, php_console_caps_t *caps)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	memset(caps, 0, sizeof(*caps));

	caps->color = _isatty(_fileno(stdout)) != 0;
	/* VT mode: the host understands 256-color and 24-bit SGR sequences
	 * (Windows 10 1703+ / Windows Terminal). Legacy mode: the console
	 * attribute word only has 16 colors. */
	caps->color256 = caps->color && d->vt_enabled;
	caps->true_color = caps->color && d->vt_enabled;
	caps->unicode = true;     /* we read/write via the *W console APIs */
	caps->mouse = caps->color;
	caps->alternate_screen = caps->color; /* CreateConsoleScreenBuffer works whenever we have a real console */
	caps->cursor = caps->color;
	caps->text_attributes = caps->color; /* VT: all 7 attributes; legacy: bold/underline/reverse only */
	caps->raw_mode = d->h_in != INVALID_HANDLE_VALUE;
}

static bool win_is_interactive(console_object *obj)
{
	(void) obj;
	return _isatty(_fileno(stdin)) != 0 && _isatty(_fileno(stdout)) != 0;
}

/* ------------------------------------------------------------------ */
/* Terminal metadata                                                    */
/* ------------------------------------------------------------------ */

static void win_set_title(console_object *obj, const char *title)
{
	wchar_t *w = utf8_to_wide(title);
	(void) obj;
	if (!w) return;
	SetConsoleTitleW(w);
	efree(w);
}

static zend_string *win_get_title(console_object *obj)
{
	wchar_t buf[1024];
	DWORD n;
	(void) obj;
	memset(buf, 0, sizeof(buf));
	n = GetConsoleTitleW(buf, (DWORD) (sizeof(buf) / sizeof(buf[0]) - 1));
	if (n == 0) return NULL;
	/* The buffer is zero-filled and one element shorter than passed to the
	 * API, so it is always NUL-terminated even if the title was truncated. */
	buf[sizeof(buf) / sizeof(buf[0]) - 1] = L'\0';
	return wide_to_utf8(buf);
}

static void win_beep(console_object *obj)
{
	win_backend_data *d = wdata(obj);
	if (d == NULL) { return; }
	DWORD written;
	WriteConsoleA(d->h_out, "\a", 1, &written, NULL);
}

/* ------------------------------------------------------------------ */
/* Backend table                                                       */
/* ------------------------------------------------------------------ */

static const console_backend_t windows_backend = {
	.name = "windows",

	.init = win_init,
	.shutdown = win_shutdown,

	.clear = win_clear,
	.clear_line = win_clear_line,
	.clear_to_end_of_line = win_clear_to_eol,
	.clear_to_beginning_of_line = win_clear_to_bol,
	.clear_to_end_of_screen = win_clear_to_eos,
	.clear_to_beginning_of_screen = win_clear_to_bos,
	.get_size = win_get_size,
	.save_cursor_position = win_save_cursor,
	.restore_cursor_position = win_restore_cursor,
	.enter_alternate_screen = win_enter_alt_screen,
	.leave_alternate_screen = win_leave_alt_screen,

	.set_attribute = win_set_attribute,
	.reset_attributes = win_reset_attributes,
	.set_foreground_color = win_set_fg_color,
	.set_background_color = win_set_bg_color,

	.read_char = win_read_char,
	.read_key = win_read_key,
	.read_event = win_read_event,
	.key_available = win_key_available,

	.enable_raw_mode = win_enable_raw_mode,
	.disable_raw_mode = win_disable_raw_mode,
	.enable_echo = win_enable_echo,
	.disable_echo = win_disable_echo,
	.set_canonical_mode = win_set_canonical_mode,

	.get_cursor_position = win_get_cursor_position,
	.set_cursor_position = win_set_cursor_position,
	.move_cursor = win_move_cursor,
	.show_cursor = win_show_cursor,
	.hide_cursor = win_hide_cursor,

	.get_capabilities = win_get_capabilities,
	.is_interactive = win_is_interactive,

	.set_title = win_set_title,
	.get_title = win_get_title,
	.beep = win_beep,
};

const console_backend_t *php_console_get_backend(void)
{
	return &windows_backend;
}

#endif /* PHP_WIN32 */
