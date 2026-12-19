/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * php_console_object.c
 *
 * `final class Console implements ConsoleInterface`
 *
 * Every method here is a thin, platform-agnostic translation between
 * PHP calling convention and the console_backend_t vtable. No #ifdef
 * for any operating system appears in this file by design -- that is
 * entirely contained in src/<os>/.
 */

#include "php_console.h"
#include "php_console_object.h"
#include "php_console_interface.h"
#include "php_console_enums.h"
#include "php_console_capabilities.h"
#include "php_console_key_event.h"
#include "php_console_util.h"
#include "php_console_arginfo.h"
#include "zend_exceptions.h"
#include "zend_smart_str.h"
#include "ext/standard/info.h"
#include "SAPI.h"

zend_class_entry *console_ce_Console;

/* Longest line readLine()/readPassword() will accumulate (bytes). */
#define CONSOLE_LINE_MAX ((size_t) 1048576)

/* Longest window title passed to a backend (bytes, after sanitizing). */
#define CONSOLE_TITLE_MAX 4096

/* Used when no backend exists or its init() failed: every method then goes
 * through CONSOLE_REQUIRE() and throws instead of dereferencing NULL. */
static const console_backend_t console_null_backend = { .name = "none" };

#define CONSOLE_THIS() php_console_get_instance()

#define CONSOLE_REQUIRE(fnptr, label) \
	do { \
		if (!(fnptr)) { \
			zend_throw_exception_ex(zend_ce_exception, 0, \
				"%s is not supported by the console backend on this platform", (label)); \
			RETURN_THROWS(); \
		} \
	} while (0)

/* Returns an enum case or throws if it is (impossibly) not registered, so a
 * NULL zend_object* can never reach RETURN_OBJ_COPY(). */
#define CONSOLE_RETURN_CASE(expr) \
	do { \
		zend_object *case_ = (expr); \
		if (UNEXPECTED(case_ == NULL)) { \
			zend_throw_error(NULL, "Internal error: enum case is not registered"); \
			RETURN_THROWS(); \
		} \
		RETURN_OBJ_COPY(case_); \
	} while (0)

/* ------------------------------------------------------------------ */
/* Instance lifecycle & state management                              */
/* ------------------------------------------------------------------ */

console_object *php_console_get_instance(void)
{
	console_object *obj = &CONSOLE_G(state);
	if (!CONSOLE_G(initialized)) {
		obj->backend = php_console_get_backend();
		if (!obj->backend) {
			obj->backend = &console_null_backend;
		}
		obj->backend_data = NULL;
		obj->raw_mode = false;
		obj->echo_enabled = true;
		obj->canonical_mode = true;
		obj->cursor_visible = true;
		obj->fg_color = CONSOLE_COLOR_DEFAULT;
		obj->bg_color = CONSOLE_COLOR_DEFAULT;

		if (obj->backend && obj->backend->init) {
			if (!obj->backend->init(obj)) {
				php_error_docref(NULL, E_WARNING, "console: backend '%s' failed to initialize", obj->backend->name);
				obj->backend = &console_null_backend;
				obj->backend_data = NULL;
			}
		}
		CONSOLE_G(initialized) = true;
	}
	return obj;
}

void php_console_rinit(void)
{
	CONSOLE_G(initialized) = false;
	CONSOLE_G(term_in) = NULL;
	CONSOLE_G(term_out) = NULL;
	memset(&CONSOLE_G(state), 0, sizeof(console_object));
}

void php_console_rshutdown(void)
{
	if (CONSOLE_G(initialized)) {
		console_object *obj = &CONSOLE_G(state);
		if (obj->backend && obj->backend->shutdown) {
			obj->backend->shutdown(obj);
		}
		CONSOLE_G(initialized) = false;
	}

	/* Close the terminal streams after the backend's final writes. Setting
	 * the slots to NULL first keeps a re-entrant call harmless. */
	{
		php_stream *in = CONSOLE_G(term_in);
		php_stream *out = CONSOLE_G(term_out);
		CONSOLE_G(term_in) = NULL;
		CONSOLE_G(term_out) = NULL;
		if (out != NULL) {
			php_stream_close(out);
		}
		if (in != NULL) {
			php_stream_close(in);
		}
	}
}

/* ------------------------------------------------------------------ */
/* Screen and terminal control                                        */
/* ------------------------------------------------------------------ */

static PHP_METHOD(Console, clear)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->clear, "clear()");
	obj->backend->clear(obj);
}

static PHP_METHOD(Console, clearLine)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->clear_line, "clearLine()");
	obj->backend->clear_line(obj);
}

static PHP_METHOD(Console, clearToEndOfLine)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->clear_to_end_of_line, "clearToEndOfLine()");
	obj->backend->clear_to_end_of_line(obj);
}

static PHP_METHOD(Console, clearToBeginningOfLine)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->clear_to_beginning_of_line, "clearToBeginningOfLine()");
	obj->backend->clear_to_beginning_of_line(obj);
}

static PHP_METHOD(Console, clearToEndOfScreen)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->clear_to_end_of_screen, "clearToEndOfScreen()");
	obj->backend->clear_to_end_of_screen(obj);
}

static PHP_METHOD(Console, clearToBeginningOfScreen)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->clear_to_beginning_of_screen, "clearToBeginningOfScreen()");
	obj->backend->clear_to_beginning_of_screen(obj);
}

static PHP_METHOD(Console, getSize)
{
	console_object *obj = CONSOLE_THIS();
	int w = 80, h = 24;
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->get_size, "getSize()");
	obj->backend->get_size(obj, &w, &h);
	array_init(return_value);
	add_assoc_long(return_value, "width", w);
	add_assoc_long(return_value, "height", h);
}

static PHP_METHOD(Console, getWidth)
{
	console_object *obj = CONSOLE_THIS();
	int w = 80, h = 24;
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->get_size, "getWidth()");
	obj->backend->get_size(obj, &w, &h);
	RETURN_LONG(w);
}

static PHP_METHOD(Console, getHeight)
{
	console_object *obj = CONSOLE_THIS();
	int w = 80, h = 24;
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->get_size, "getHeight()");
	obj->backend->get_size(obj, &w, &h);
	RETURN_LONG(h);
}

static PHP_METHOD(Console, saveCursorPosition)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->save_cursor_position, "saveCursorPosition()");
	obj->backend->save_cursor_position(obj);
}

static PHP_METHOD(Console, restoreCursorPosition)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->restore_cursor_position, "restoreCursorPosition()");
	obj->backend->restore_cursor_position(obj);
}

static PHP_METHOD(Console, enterAlternateScreen)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->enter_alternate_screen, "enterAlternateScreen()");
	obj->backend->enter_alternate_screen(obj);
}

static PHP_METHOD(Console, leaveAlternateScreen)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->leave_alternate_screen, "leaveAlternateScreen()");
	obj->backend->leave_alternate_screen(obj);
}

/* ------------------------------------------------------------------ */
/* Text attributes                                                     */
/* ------------------------------------------------------------------ */

static PHP_METHOD(Console, setAttribute)
{
	console_object *obj = CONSOLE_THIS();
	zval *attribute;
	bool enabled;
	zval value;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_OBJECT_OF_CLASS(attribute, console_ce_TextAttribute)
		Z_PARAM_BOOL(enabled)
	ZEND_PARSE_PARAMETERS_END();

	CONSOLE_REQUIRE(obj->backend->set_attribute, "setAttribute()");

	php_console_enum_read_value(Z_OBJ_P(attribute), &value);
	if (UNEXPECTED(Z_TYPE(value) != IS_STRING)) {
		zval_ptr_dtor(&value);
		zend_throw_error(NULL, "Internal error: TextAttribute has no string value");
		RETURN_THROWS();
	}
	obj->backend->set_attribute(obj, Z_STRVAL(value), enabled);
	zval_ptr_dtor(&value);
}

static PHP_METHOD(Console, resetAttributes)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->reset_attributes, "resetAttributes()");
	obj->backend->reset_attributes(obj);
	obj->fg_color = CONSOLE_COLOR_DEFAULT;
	obj->bg_color = CONSOLE_COLOR_DEFAULT;
}

static PHP_METHOD(Console, setForegroundColor)
{
	console_object *obj = CONSOLE_THIS();
	zval *color;
	zval value;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJECT_OF_CLASS(color, console_ce_Color)
	ZEND_PARSE_PARAMETERS_END();

	CONSOLE_REQUIRE(obj->backend->set_foreground_color, "setForegroundColor()");

	php_console_enum_read_value(Z_OBJ_P(color), &value);
	if (UNEXPECTED(Z_TYPE(value) != IS_LONG)) {
		zval_ptr_dtor(&value);
		zend_throw_error(NULL, "Internal error: Color has no int value");
		RETURN_THROWS();
	}
	obj->fg_color = Z_LVAL(value);
	obj->backend->set_foreground_color(obj, obj->fg_color);
}

static PHP_METHOD(Console, getForegroundColor)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_RETURN_CASE(php_console_color_case(obj->fg_color));
}

static PHP_METHOD(Console, setBackgroundColor)
{
	console_object *obj = CONSOLE_THIS();
	zval *color;
	zval value;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_OBJECT_OF_CLASS(color, console_ce_Color)
	ZEND_PARSE_PARAMETERS_END();

	CONSOLE_REQUIRE(obj->backend->set_background_color, "setBackgroundColor()");

	php_console_enum_read_value(Z_OBJ_P(color), &value);
	if (UNEXPECTED(Z_TYPE(value) != IS_LONG)) {
		zval_ptr_dtor(&value);
		zend_throw_error(NULL, "Internal error: Color has no int value");
		RETURN_THROWS();
	}
	obj->bg_color = Z_LVAL(value);
	obj->backend->set_background_color(obj, obj->bg_color);
}

static PHP_METHOD(Console, getBackgroundColor)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_RETURN_CASE(php_console_color_case(obj->bg_color));
}

/* ------------------------------------------------------------------ */
/* Input handling                                                      */
/* ------------------------------------------------------------------ */

static PHP_METHOD(Console, read)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->read_char, "read()");
	RETURN_LONG(obj->backend->read_char(obj));
}

static PHP_METHOD(Console, readEvent)
{
	console_object *obj = CONSOLE_THIS();
	console_key_event_t ev = {0};
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->read_event, "readEvent()");
	if (!obj->backend->read_event(obj, &ev)) {
		/* EOF or read error: same convention as readKey() (Key::UNKNOWN). */
		ev.key = CONSOLE_KEY_UNKNOWN;
		ev.codepoint = -1;
		ev.ctrl = ev.alt = ev.shift = false;
	}
	RETURN_OBJ(php_console_key_event_create(&ev));
}

static PHP_METHOD(Console, readKey)
{
	console_object *obj = CONSOLE_THIS();
	zend_long key_id;
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->read_key, "readKey()");
	key_id = obj->backend->read_key(obj);
	CONSOLE_RETURN_CASE(php_console_key_case((console_key_id) key_id));
}

static PHP_METHOD(Console, keyAvailable)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->key_available, "keyAvailable()");
	RETURN_BOOL(obj->backend->key_available(obj));
}

/* ------------------------------------------------------------------ */
/* Line input                                                           */
/* ------------------------------------------------------------------ */

/*
 * Shared by readLine()/readPassword(): reads until \n, \r or EOF.
 *
 * The line is accumulated in a request-scoped zend_string that grows by
 * doubling (capped at CONSOLE_LINE_MAX). For passwords every superseded copy
 * and the final scratch copy are wiped before release. Allocation failure is
 * a PHP bailout (memory_limit); it is intercepted with zend_try so the
 * scratch buffer is wiped before the fatal error continues.
 *
 * Returns NULL (-> PHP null) on immediate EOF; NULL with a pending exception
 * on error (echo cannot be disabled, line too long).
 */
static zend_string *console_read_line_impl(console_object *obj, bool is_password)
{
	zend_string *volatile scratch = NULL;
	zend_string *volatile result = NULL;
	volatile size_t len = 0;
	volatile bool got_any = false;
	volatile bool too_long = false;
	volatile bool bailed = false;
	volatile bool restore_echo = false;

	if (is_password) {
		if (obj->backend->disable_echo && obj->backend->disable_echo(obj)) {
			/* Only turn echo back on if it was on before, and never while
			 * raw mode is active (raw mode keeps echo off by itself). */
			restore_echo = obj->echo_enabled && !obj->raw_mode;
		} else if (obj->backend->is_interactive && obj->backend->is_interactive(obj)) {
			/* Fail closed: never read a password that would be displayed. */
			zend_throw_exception(zend_ce_exception,
				"Unable to disable terminal echo; refusing to read a password", 0);
			return NULL;
		}
	}

	zend_try {
		zend_long c = 0;

		while (obj->backend->read_char && (c = obj->backend->read_char(obj)) >= 0) {
			char enc[4] = {0};
			size_t n;

			got_any = true;
			if (c == '\n' || c == '\r') {
				break;
			}
			n = console_utf8_encode(c, enc); /* never emits invalid UTF-8 */

			if (n > CONSOLE_LINE_MAX - len) {
				too_long = true;
			} else {
				size_t need = len + n;
				if (scratch == NULL || need > ZSTR_LEN(scratch)) {
					size_t cap = scratch == NULL ? 128 : ZSTR_LEN(scratch);
					zend_string *grown;

					while (cap < need) {
						cap = (cap > CONSOLE_LINE_MAX / 2) ? CONSOLE_LINE_MAX : cap * 2;
					}
					grown = zend_string_alloc(cap, 0); /* may bail out: handled below */
					if (scratch != NULL) {
						memcpy(ZSTR_VAL(grown), ZSTR_VAL(scratch), len);
						if (is_password) {
							console_secure_wipe(ZSTR_VAL(scratch), ZSTR_LEN(scratch));
						}
						zend_string_efree(scratch);
					}
					scratch = grown;
				}
				memcpy(ZSTR_VAL(scratch) + len, enc, n);
				len += n;
			}
			if (is_password) {
				console_secure_wipe(enc, sizeof(enc));
			}
			if (too_long) {
				break;
			}
		}
		if (is_password) {
			console_secure_wipe(&c, sizeof(c));
		}

		if (!too_long && got_any) {
			result = zend_string_init(scratch != NULL ? ZSTR_VAL(scratch) : "", len, 0);
		}
	} zend_catch {
		bailed = true;
	} zend_end_try();

	if (restore_echo && obj->backend->enable_echo) {
		(void) obj->backend->enable_echo(obj);
	}

	if (scratch != NULL) {
		if (is_password) {
			console_secure_wipe(ZSTR_VAL(scratch), ZSTR_LEN(scratch));
		}
		zend_string_efree(scratch);
		scratch = NULL;
	}

	if (bailed) {
		zend_bailout(); /* propagate the fatal error (e.g. memory_limit) */
	}

	if (too_long) {
		zend_throw_exception(zend_ce_exception,
			"Input line is too long (limit is 1048576 bytes)", 0);
		return NULL;
	}
	return result;
}

static PHP_METHOD(Console, readLine)
{
	console_object *obj = CONSOLE_THIS();
	zend_string *line;

	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->read_char, "readLine()");

	line = console_read_line_impl(obj, false);
	if (!line) {
		if (EG(exception)) {
			RETURN_THROWS();
		}
		RETURN_NULL();
	}
	RETURN_STR(line);
}

static PHP_METHOD(Console, readPassword)
{
	console_object *obj = CONSOLE_THIS();
	zend_string *line;

	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->read_char, "readPassword()");

	line = console_read_line_impl(obj, true);
	if (!line) {
		if (EG(exception)) {
			RETURN_THROWS();
		}
		RETURN_NULL();
	}
	RETURN_STR(line);
}

/* ------------------------------------------------------------------ */
/* Terminal modes                                                      */
/* ------------------------------------------------------------------ */

static PHP_METHOD(Console, enableRawMode)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->enable_raw_mode, "enableRawMode()");
	if (obj->backend->enable_raw_mode(obj)) {
		obj->raw_mode = true;
	}
}

static PHP_METHOD(Console, disableRawMode)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->disable_raw_mode, "disableRawMode()");
	if (obj->backend->disable_raw_mode(obj)) {
		obj->raw_mode = false;
	}
}

static PHP_METHOD(Console, isRawMode)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_BOOL(obj->raw_mode);
}

static PHP_METHOD(Console, enableEcho)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->enable_echo, "enableEcho()");
	if (obj->backend->enable_echo(obj)) {
		obj->echo_enabled = true;
	}
}

static PHP_METHOD(Console, disableEcho)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->disable_echo, "disableEcho()");
	if (obj->backend->disable_echo(obj)) {
		obj->echo_enabled = false;
	}
}

static PHP_METHOD(Console, setCanonicalMode)
{
	console_object *obj = CONSOLE_THIS();
	bool enabled;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_BOOL(enabled)
	ZEND_PARSE_PARAMETERS_END();

	CONSOLE_REQUIRE(obj->backend->set_canonical_mode, "setCanonicalMode()");
	if (obj->backend->set_canonical_mode(obj, enabled)) {
		obj->canonical_mode = enabled;
	}
}

/* ------------------------------------------------------------------ */
/* Cursor manipulation                                                  */
/* ------------------------------------------------------------------ */

static PHP_METHOD(Console, getCursorPosition)
{
	console_object *obj = CONSOLE_THIS();
	int x = 0, y = 0;
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->get_cursor_position, "getCursorPosition()");
	obj->backend->get_cursor_position(obj, &x, &y);
	array_init(return_value);
	add_assoc_long(return_value, "x", x);
	add_assoc_long(return_value, "y", y);
}

static PHP_METHOD(Console, setCursorPosition)
{
	console_object *obj = CONSOLE_THIS();
	zend_long x, y;

	ZEND_PARSE_PARAMETERS_START(2, 2)
		Z_PARAM_LONG(x)
		Z_PARAM_LONG(y)
	ZEND_PARSE_PARAMETERS_END();

	if (x < 0 || x > CONSOLE_MAX_COORD) {
		zend_argument_value_error(1, "must be between 0 and %d", CONSOLE_MAX_COORD);
		RETURN_THROWS();
	}
	if (y < 0 || y > CONSOLE_MAX_COORD) {
		zend_argument_value_error(2, "must be between 0 and %d", CONSOLE_MAX_COORD);
		RETURN_THROWS();
	}

	CONSOLE_REQUIRE(obj->backend->set_cursor_position, "setCursorPosition()");
	obj->backend->set_cursor_position(obj, (int) x, (int) y);
}

static void console_move_cursor(INTERNAL_FUNCTION_PARAMETERS, console_move_direction dir, const char *label)
{
	console_object *obj = CONSOLE_THIS();
	zend_long count = 1;

	ZEND_PARSE_PARAMETERS_START(0, 1)
		Z_PARAM_OPTIONAL
		Z_PARAM_LONG(count)
	ZEND_PARSE_PARAMETERS_END();

	if (count < 0 || count > CONSOLE_MAX_COORD) {
		zend_argument_value_error(1, "must be between 0 and %d", CONSOLE_MAX_COORD);
		RETURN_THROWS();
	}

	CONSOLE_REQUIRE(obj->backend->move_cursor, label);
	obj->backend->move_cursor(obj, dir, (int) count);
}

static PHP_METHOD(Console, moveCursorUp)
{
	console_move_cursor(INTERNAL_FUNCTION_PARAM_PASSTHRU, CONSOLE_MOVE_UP, "moveCursorUp()");
}

static PHP_METHOD(Console, moveCursorDown)
{
	console_move_cursor(INTERNAL_FUNCTION_PARAM_PASSTHRU, CONSOLE_MOVE_DOWN, "moveCursorDown()");
}

static PHP_METHOD(Console, moveCursorLeft)
{
	console_move_cursor(INTERNAL_FUNCTION_PARAM_PASSTHRU, CONSOLE_MOVE_LEFT, "moveCursorLeft()");
}

static PHP_METHOD(Console, moveCursorRight)
{
	console_move_cursor(INTERNAL_FUNCTION_PARAM_PASSTHRU, CONSOLE_MOVE_RIGHT, "moveCursorRight()");
}

static PHP_METHOD(Console, moveCursorToStartOfLine)
{
	console_object *obj = CONSOLE_THIS();
	int x = 0, y = 0;
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->get_cursor_position && obj->backend->set_cursor_position, "moveCursorToStartOfLine()");
	obj->backend->get_cursor_position(obj, &x, &y);
	obj->backend->set_cursor_position(obj, 0, y);
}

static PHP_METHOD(Console, moveCursorToEndOfLine)
{
	console_object *obj = CONSOLE_THIS();
	int x = 0, y = 0, w = 80, h = 24;
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->get_cursor_position && obj->backend->set_cursor_position && obj->backend->get_size,
		"moveCursorToEndOfLine()");
	obj->backend->get_cursor_position(obj, &x, &y);
	obj->backend->get_size(obj, &w, &h);
	obj->backend->set_cursor_position(obj, w > 0 ? w - 1 : 0, y);
}

static PHP_METHOD(Console, showCursor)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->show_cursor, "showCursor()");
	obj->backend->show_cursor(obj);
	obj->cursor_visible = true;
}

static PHP_METHOD(Console, hideCursor)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->hide_cursor, "hideCursor()");
	obj->backend->hide_cursor(obj);
	obj->cursor_visible = false;
}

static PHP_METHOD(Console, isCursorVisible)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	RETURN_BOOL(obj->cursor_visible);
}

/* ------------------------------------------------------------------ */
/* Terminal capabilities                                               */
/* ------------------------------------------------------------------ */

static PHP_METHOD(Console, getCapabilities)
{
	console_object *obj = CONSOLE_THIS();
	php_console_caps_t caps = {0};

	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->get_capabilities, "getCapabilities()");
	obj->backend->get_capabilities(obj, &caps);
	RETURN_OBJ(php_console_capabilities_create(&caps));
}

static PHP_METHOD(Console, isInteractive)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->is_interactive, "isInteractive()");
	RETURN_BOOL(obj->backend->is_interactive(obj));
}

/* ------------------------------------------------------------------ */
/* Output                                                               */
/* ------------------------------------------------------------------ */

static PHP_METHOD(Console, write)
{
	(void) return_value;
	zend_string *text;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(text)
	ZEND_PARSE_PARAMETERS_END();

	PHPWRITE(ZSTR_VAL(text), ZSTR_LEN(text));
}

static PHP_METHOD(Console, writeLine)
{
	(void) return_value;
	zend_string *text;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(text)
	ZEND_PARSE_PARAMETERS_END();

	PHPWRITE(ZSTR_VAL(text), ZSTR_LEN(text));
	PHPWRITE("\n", 1);
}

static PHP_METHOD(Console, flush)
{
	(void) return_value;
	ZEND_PARSE_PARAMETERS_NONE();
	sapi_flush();
}

/* ------------------------------------------------------------------ */
/* Terminal metadata                                                   */
/* ------------------------------------------------------------------ */

/* Window titles are written inside an OSC escape sequence on POSIX terminals.
 * Control characters (ESC, BEL, ...) would terminate that sequence early and
 * let the caller inject arbitrary terminal commands, and a NUL would silently
 * truncate the title. Strip C0 controls, DEL and UTF-8 encoded C1 controls,
 * and cap the length without splitting a multibyte character. */
static zend_string *console_sanitize_title(const zend_string *in)
{
	const unsigned char *src = (const unsigned char *) ZSTR_VAL(in);
	size_t len = ZSTR_LEN(in);
	size_t cap = len < CONSOLE_TITLE_MAX ? len : CONSOLE_TITLE_MAX;
	zend_string *out = zend_string_alloc(cap, 0);
	char *dst = ZSTR_VAL(out);
	size_t i, o = 0;

	for (i = 0; i < len && o < cap; i++) {
		unsigned char c = src[i];
		if (c < 0x20 || c == 0x7F) {
			continue;
		}
		if (c == 0xC2 && i + 1 < len && src[i + 1] >= 0x80 && src[i + 1] <= 0x9F) {
			i++;
			continue;
		}
		dst[o++] = (char) c;
	}
	if (i < len) {
		/* Truncated: drop an incomplete trailing multibyte sequence. */
		while (o > 0 && ((unsigned char) dst[o - 1] & 0xC0) == 0x80) {
			o--;
		}
		if (o > 0 && ((unsigned char) dst[o - 1] & 0xC0) == 0xC0) {
			o--;
		}
	}
	dst[o] = '\0';
	ZSTR_LEN(out) = o;
	return out;
}

static PHP_METHOD(Console, setTitle)
{
	console_object *obj = CONSOLE_THIS();
	zend_string *title;

	ZEND_PARSE_PARAMETERS_START(1, 1)
		Z_PARAM_STR(title)
	ZEND_PARSE_PARAMETERS_END();

	/* The title reaches C-string terminal/OS APIs: reject embedded NULs
	 * instead of silently truncating or stripping them. */
	if (UNEXPECTED(ZSTR_LEN(title) != strlen(ZSTR_VAL(title)))) {
		zend_argument_value_error(1, "must not contain any null bytes");
		RETURN_THROWS();
	}

	CONSOLE_REQUIRE(obj->backend->set_title, "setTitle()");
	{
		zend_string *clean = console_sanitize_title(title);
		obj->backend->set_title(obj, ZSTR_VAL(clean));
		zend_string_release(clean);
	}
}

static PHP_METHOD(Console, getTitle)
{
	console_object *obj = CONSOLE_THIS();
	zend_string *title;

	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->get_title, "getTitle()");
	title = obj->backend->get_title(obj);
	if (!title) {
		RETURN_EMPTY_STRING();
	}
	RETURN_STR(title);
}

static PHP_METHOD(Console, beep)
{
	console_object *obj = CONSOLE_THIS();
	ZEND_PARSE_PARAMETERS_NONE();
	CONSOLE_REQUIRE(obj->backend->beep, "beep()");
	obj->backend->beep(obj);
}

/* ------------------------------------------------------------------ */
/* Class registration                                                  */
/* ------------------------------------------------------------------ */

static const zend_function_entry console_class_methods[] = {
	PHP_ME(Console, clear, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, clearLine, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, clearToEndOfLine, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, clearToBeginningOfLine, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, clearToEndOfScreen, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, clearToBeginningOfScreen, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, getSize, ai_ret_array, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, getWidth, ai_ret_int, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, getHeight, ai_ret_int, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, saveCursorPosition, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, restoreCursorPosition, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, enterAlternateScreen, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, leaveAlternateScreen, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)

	PHP_ME(Console, setAttribute, ai_setAttribute, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, resetAttributes, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, setForegroundColor, ai_setColor, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, getForegroundColor, ai_ret_color, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, setBackgroundColor, ai_setColor, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, getBackgroundColor, ai_ret_color, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)

	PHP_ME(Console, read, ai_ret_int, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, readKey, ai_ret_key, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, readEvent, ai_ret_key_event, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, keyAvailable, ai_ret_bool, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, readLine, ai_readLine, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, readPassword, ai_readLine, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)

	PHP_ME(Console, enableRawMode, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, disableRawMode, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, isRawMode, ai_ret_bool, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, enableEcho, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, disableEcho, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, setCanonicalMode, ai_setCanonicalMode, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)

	PHP_ME(Console, getCursorPosition, ai_ret_array, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, setCursorPosition, ai_setCursorPosition, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, moveCursorUp, ai_moveCursor, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, moveCursorDown, ai_moveCursor, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, moveCursorLeft, ai_moveCursor, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, moveCursorRight, ai_moveCursor, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, moveCursorToStartOfLine, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, moveCursorToEndOfLine, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, showCursor, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, hideCursor, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, isCursorVisible, ai_ret_bool, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)

	PHP_ME(Console, getCapabilities, ai_ret_caps, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, isInteractive, ai_ret_bool, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)

	PHP_ME(Console, write, ai_write, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, writeLine, ai_write, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, flush, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)

	PHP_ME(Console, setTitle, ai_setTitle, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, getTitle, ai_ret_string, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
	PHP_ME(Console, beep, ai_void, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)

	PHP_FE_END
};

void php_console_register_console_class(void)
{
	zend_class_entry ce;

	INIT_CLASS_ENTRY(ce, "Console", console_class_methods);
	console_ce_Console = zend_register_internal_class(&ce);
	console_ce_Console->ce_flags |= ZEND_ACC_FINAL | ZEND_ACC_EXPLICIT_ABSTRACT_CLASS;

	zend_class_implements(console_ce_Console, 1, console_ce_ConsoleInterface);
}
