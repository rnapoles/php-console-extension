/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * php_console_enums.h
 *
 * Registration of the native PHP enums exposed by the extension:
 * Color (int-backed), TextAttribute (string-backed) and Key (pure).
 *
 * Native enums require PHP >= 8.1 (backed enums) and are used here
 * as specified by the requested API; see README.md for the minimum
 * supported PHP version note.
 */

#ifndef PHP_CONSOLE_ENUMS_H
#define PHP_CONSOLE_ENUMS_H

#include "php.h"

extern zend_class_entry *console_ce_Color;
extern zend_class_entry *console_ce_TextAttribute;
extern zend_class_entry *console_ce_Key;

/* Stable C-side identity for Key enum cases, independent of PHP enum
 * object internals. Returned by backend->read_key(). */
typedef enum {
	CONSOLE_KEY_UNKNOWN = 0,
	CONSOLE_KEY_ENTER,
	CONSOLE_KEY_ESCAPE,
	CONSOLE_KEY_TAB,
	CONSOLE_KEY_BACKSPACE,
	CONSOLE_KEY_DELETE,
	CONSOLE_KEY_INSERT,
	CONSOLE_KEY_HOME,
	CONSOLE_KEY_END,
	CONSOLE_KEY_PAGE_UP,
	CONSOLE_KEY_PAGE_DOWN,
	CONSOLE_KEY_UP,
	CONSOLE_KEY_DOWN,
	CONSOLE_KEY_LEFT,
	CONSOLE_KEY_RIGHT,
	CONSOLE_KEY_F1,
	CONSOLE_KEY_F2,
	CONSOLE_KEY_F3,
	CONSOLE_KEY_F4,
	CONSOLE_KEY_F5,
	CONSOLE_KEY_F6,
	CONSOLE_KEY_F7,
	CONSOLE_KEY_F8,
	CONSOLE_KEY_F9,
	CONSOLE_KEY_F10,
	CONSOLE_KEY_F11,
	CONSOLE_KEY_F12,
	CONSOLE_KEY__MAX
} console_key_id;

void php_console_register_enums(void);

/* Look up the Key enum case object (a singleton, like all PHP pure
 * enum cases) by its stable C id. */
zend_object *php_console_key_case(console_key_id id);

/* Look up the Color enum case object whose backing value matches
 * `value` (falls back to Color::DEFAULT if unknown). */
zend_object *php_console_color_case(zend_long value);

/* Reads the ->value property of a backed enum case object (Color or
 * TextAttribute) into `out` (caller owns the resulting zval). */
void php_console_enum_read_value(zend_object *case_obj, zval *out);

/* Reverse lookup: PHP Color enum backing value -> our C representation
 * is trivial (it *is* the backing int), exposed for backend use. */
#define CONSOLE_COLOR_DEFAULT        (-1)
#define CONSOLE_COLOR_BLACK          0
#define CONSOLE_COLOR_RED            1
#define CONSOLE_COLOR_GREEN          2
#define CONSOLE_COLOR_YELLOW         3
#define CONSOLE_COLOR_BLUE           4
#define CONSOLE_COLOR_MAGENTA        5
#define CONSOLE_COLOR_CYAN           6
#define CONSOLE_COLOR_WHITE          7
#define CONSOLE_COLOR_BRIGHT_BLACK   8
#define CONSOLE_COLOR_BRIGHT_RED     9
#define CONSOLE_COLOR_BRIGHT_GREEN   10
#define CONSOLE_COLOR_BRIGHT_YELLOW  11
#define CONSOLE_COLOR_BRIGHT_BLUE    12
#define CONSOLE_COLOR_BRIGHT_MAGENTA 13
#define CONSOLE_COLOR_BRIGHT_CYAN    14
#define CONSOLE_COLOR_BRIGHT_WHITE   15

#endif /* PHP_CONSOLE_ENUMS_H */
