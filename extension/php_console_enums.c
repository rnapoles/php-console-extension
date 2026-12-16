/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * php_console_enums.c
 *
 * NOTE ON PHP VERSION COMPATIBILITY
 * ----------------------------------
 * Native PHP enums (zend_register_internal_enum / zend_enum_add_case)
 * are a Zend Engine internal API introduced in PHP 8.1 and have seen
 * minor signature adjustments in subsequent minor versions. The code
 * below targets the PHP 8.1/8.2/8.3 shape of that API
 * (Zend/zend_enum.h). If you build against a PHP version whose
 * signatures differ, adjust the calls in this file only -- nothing
 * else in the extension depends on these internals.
 */

#include "php.h"
#include "php_console_enums.h"
#include "zend_enum.h"
#include "zend_exceptions.h"

zend_class_entry *console_ce_Color;
zend_class_entry *console_ce_TextAttribute;
zend_class_entry *console_ce_Key;

static const char *console_key_names[CONSOLE_KEY__MAX] = {
	"UNKNOWN", "ENTER", "ESCAPE", "TAB", "BACKSPACE", "DELETE", "INSERT",
	"HOME", "END", "PAGE_UP", "PAGE_DOWN", "UP", "DOWN", "LEFT", "RIGHT",
	"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
};

static void console_register_color_enum(void)
{
	zval value;

	console_ce_Color = zend_register_internal_enum("Color", IS_LONG, NULL);

#define ADD_COLOR_CASE(case_name, case_value) do { \
		ZVAL_LONG(&value, (case_value)); \
		zend_enum_add_case_cstr(console_ce_Color, #case_name, &value); \
	} while (0)

	ADD_COLOR_CASE(DEFAULT, CONSOLE_COLOR_DEFAULT);
	ADD_COLOR_CASE(BLACK, CONSOLE_COLOR_BLACK);
	ADD_COLOR_CASE(RED, CONSOLE_COLOR_RED);
	ADD_COLOR_CASE(GREEN, CONSOLE_COLOR_GREEN);
	ADD_COLOR_CASE(YELLOW, CONSOLE_COLOR_YELLOW);
	ADD_COLOR_CASE(BLUE, CONSOLE_COLOR_BLUE);
	ADD_COLOR_CASE(MAGENTA, CONSOLE_COLOR_MAGENTA);
	ADD_COLOR_CASE(CYAN, CONSOLE_COLOR_CYAN);
	ADD_COLOR_CASE(WHITE, CONSOLE_COLOR_WHITE);
	ADD_COLOR_CASE(BRIGHT_BLACK, CONSOLE_COLOR_BRIGHT_BLACK);
	ADD_COLOR_CASE(BRIGHT_RED, CONSOLE_COLOR_BRIGHT_RED);
	ADD_COLOR_CASE(BRIGHT_GREEN, CONSOLE_COLOR_BRIGHT_GREEN);
	ADD_COLOR_CASE(BRIGHT_YELLOW, CONSOLE_COLOR_BRIGHT_YELLOW);
	ADD_COLOR_CASE(BRIGHT_BLUE, CONSOLE_COLOR_BRIGHT_BLUE);
	ADD_COLOR_CASE(BRIGHT_MAGENTA, CONSOLE_COLOR_BRIGHT_MAGENTA);
	ADD_COLOR_CASE(BRIGHT_CYAN, CONSOLE_COLOR_BRIGHT_CYAN);
	ADD_COLOR_CASE(BRIGHT_WHITE, CONSOLE_COLOR_BRIGHT_WHITE);

#undef ADD_COLOR_CASE
}

static void console_register_text_attribute_enum(void)
{
	zval value;

	console_ce_TextAttribute = zend_register_internal_enum("TextAttribute", IS_STRING, NULL);

#define ADD_ATTR_CASE(case_name, case_value) do { \
		zend_string *_val = zend_string_init((case_value), strlen((case_value)), 1); \
		ZVAL_STR(&value, _val); \
		zend_enum_add_case_cstr(console_ce_TextAttribute, #case_name, &value); \
		zend_string_release(_val); \
	} while (0)

	ADD_ATTR_CASE(BOLD, "bold");
	ADD_ATTR_CASE(DIM, "dim");
	ADD_ATTR_CASE(ITALIC, "italic");
	ADD_ATTR_CASE(UNDERLINE, "underline");
	ADD_ATTR_CASE(BLINK, "blink");
	ADD_ATTR_CASE(REVERSE, "reverse");
	ADD_ATTR_CASE(STRIKETHROUGH, "strikethrough");

#undef ADD_ATTR_CASE
}

static void console_register_key_enum(void)
{
	int i;

	console_ce_Key = zend_register_internal_enum("Key", 0, NULL);

	for (i = 0; i < CONSOLE_KEY__MAX; i++) {
		zend_enum_add_case_cstr(console_ce_Key, console_key_names[i], NULL);
	}
}

void php_console_register_enums(void)
{
	console_register_color_enum();
	console_register_text_attribute_enum();
	console_register_key_enum();
}

zend_object *php_console_key_case(console_key_id id)
{
	if (id < 0 || id >= CONSOLE_KEY__MAX) {
		id = CONSOLE_KEY_UNKNOWN;
	}
	return zend_enum_get_case_cstr(console_ce_Key, console_key_names[id]);
}

static const struct { zend_long value; const char *name; } console_color_map[] = {
	{ CONSOLE_COLOR_DEFAULT,        "DEFAULT" },
	{ CONSOLE_COLOR_BLACK,          "BLACK" },
	{ CONSOLE_COLOR_RED,            "RED" },
	{ CONSOLE_COLOR_GREEN,          "GREEN" },
	{ CONSOLE_COLOR_YELLOW,         "YELLOW" },
	{ CONSOLE_COLOR_BLUE,           "BLUE" },
	{ CONSOLE_COLOR_MAGENTA,        "MAGENTA" },
	{ CONSOLE_COLOR_CYAN,           "CYAN" },
	{ CONSOLE_COLOR_WHITE,          "WHITE" },
	{ CONSOLE_COLOR_BRIGHT_BLACK,   "BRIGHT_BLACK" },
	{ CONSOLE_COLOR_BRIGHT_RED,     "BRIGHT_RED" },
	{ CONSOLE_COLOR_BRIGHT_GREEN,   "BRIGHT_GREEN" },
	{ CONSOLE_COLOR_BRIGHT_YELLOW,  "BRIGHT_YELLOW" },
	{ CONSOLE_COLOR_BRIGHT_BLUE,    "BRIGHT_BLUE" },
	{ CONSOLE_COLOR_BRIGHT_MAGENTA, "BRIGHT_MAGENTA" },
	{ CONSOLE_COLOR_BRIGHT_CYAN,    "BRIGHT_CYAN" },
	{ CONSOLE_COLOR_BRIGHT_WHITE,   "BRIGHT_WHITE" },
};

zend_object *php_console_color_case(zend_long value)
{
	size_t i;
	const char *name = "DEFAULT";

	for (i = 0; i < sizeof(console_color_map) / sizeof(console_color_map[0]); i++) {
		if (console_color_map[i].value == value) {
			name = console_color_map[i].name;
			break;
		}
	}
	return zend_enum_get_case_cstr(console_ce_Color, name);
}

void php_console_enum_read_value(zend_object *case_obj, zval *out)
{
	zval rv;
	zval *val = zend_read_property(case_obj->ce, case_obj, "value", sizeof("value") - 1, 0, &rv);
	ZVAL_COPY(out, val);
}
