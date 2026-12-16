/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * php_console_backend.h
 *
 * Defines the platform backend "vtable". Every supported operating
 * system (Linux, macOS, FreeBSD, Windows) provides one instance of
 * this structure implementing all primitives. The generic class
 * method layer in console.c is 100% platform-agnostic and only ever
 * calls through this table, so adding a new OS means adding a new
 * backend file, not touching the class implementation.
 */

#ifndef PHP_CONSOLE_BACKEND_H
#define PHP_CONSOLE_BACKEND_H

#include "php.h"
#include <stdbool.h>

/* Mirrors ConsoleCapabilities properties (see php_console_capabilities.h). */
typedef struct _php_console_caps {
	bool color;
	bool color256;
	bool true_color;
	bool unicode;
	bool mouse;
	bool alternate_screen;
	bool cursor;
	bool text_attributes;
	bool raw_mode;
} php_console_caps_t;

/* Forward declaration; full definition in php_console_object.h */
typedef struct _console_object console_object;

typedef enum {
	CONSOLE_MOVE_UP,
	CONSOLE_MOVE_DOWN,
	CONSOLE_MOVE_LEFT,
	CONSOLE_MOVE_RIGHT
} console_move_direction;

/* One decoded keyboard event (see Console::readEvent()). */
typedef struct _console_key_event {
	zend_long key;        /* CONSOLE_KEY_* ; CONSOLE_KEY_UNKNOWN for printable characters */
	zend_long codepoint;  /* Unicode codepoint of the typed character, -1 for special keys */
	bool ctrl;
	bool alt;
	bool shift;
} console_key_event_t;

typedef struct _console_backend {
	const char *name;

	/* Lifecycle */
	bool (*init)(console_object *obj);
	void (*shutdown)(console_object *obj);

	/* Screen and terminal control */
	void (*clear)(console_object *obj);
	void (*clear_line)(console_object *obj);
	void (*clear_to_end_of_line)(console_object *obj);
	void (*clear_to_beginning_of_line)(console_object *obj);
	void (*clear_to_end_of_screen)(console_object *obj);
	void (*clear_to_beginning_of_screen)(console_object *obj);
	bool (*get_size)(console_object *obj, int *width, int *height);
	void (*save_cursor_position)(console_object *obj);
	void (*restore_cursor_position)(console_object *obj);
	void (*enter_alternate_screen)(console_object *obj);
	void (*leave_alternate_screen)(console_object *obj);

	/* Text attributes / colors (writes raw sequence, no state tracking) */
	void (*set_attribute)(console_object *obj, const char *attr_name, bool enabled);
	void (*reset_attributes)(console_object *obj);
	void (*set_foreground_color)(console_object *obj, zend_long color);
	void (*set_background_color)(console_object *obj, zend_long color);

	/* Input handling */
	zend_long (*read_char)(console_object *obj);          /* codepoint or -1 */
	zend_long (*read_key)(console_object *obj);            /* Key enum ordinal, see php_console_enums.h */
	bool (*read_event)(console_object *obj, console_key_event_t *ev); /* false on EOF/error */
	bool (*key_available)(console_object *obj);

	/* Terminal modes */
	bool (*enable_raw_mode)(console_object *obj);
	bool (*disable_raw_mode)(console_object *obj);
	bool (*enable_echo)(console_object *obj);
	bool (*disable_echo)(console_object *obj);
	bool (*set_canonical_mode)(console_object *obj, bool enabled);

	/* Cursor manipulation */
	bool (*get_cursor_position)(console_object *obj, int *x, int *y);
	void (*set_cursor_position)(console_object *obj, int x, int y);
	void (*move_cursor)(console_object *obj, console_move_direction dir, int count);
	void (*show_cursor)(console_object *obj);
	void (*hide_cursor)(console_object *obj);

	/* Capabilities */
	void (*get_capabilities)(console_object *obj, php_console_caps_t *caps);
	bool (*is_interactive)(console_object *obj);

	/* Terminal metadata */
	void (*set_title)(console_object *obj, const char *title);
	zend_string *(*get_title)(console_object *obj);
	void (*beep)(console_object *obj);
} console_backend_t;

/* Each OS implementation exposes exactly one of these, selected at
 * compile time in console.c via #ifdef. */
const console_backend_t *php_console_get_backend(void);

#endif /* PHP_CONSOLE_BACKEND_H */
