/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * posix_common.h
 *
 * Shared implementation for all POSIX targets (Linux, macOS, FreeBSD).
 * These three platforms all expose termios(3), ioctl(TIOCGWINSZ) and
 * a terminal that understands ANSI/VT100 escape sequences, so ~95% of
 * the console logic is identical. Each OS-specific file in
 * src/<os>/ wires these functions into its console_backend_t and may
 * override individual entries where genuine platform differences
 * exist (see the comments in each OS file).
 */

#ifndef PHP_CONSOLE_POSIX_COMMON_H
#define PHP_CONSOLE_POSIX_COMMON_H

#include "php_console_backend.h"
#include <termios.h>
#include <stdbool.h>

typedef struct _posix_backend_data {
	struct termios orig_termios;
	bool termios_saved;
	bool raw_mode_active;
	bool echo_active;
	bool canonical_active;
	int  pushback;          /* byte read ahead by the UTF-8 decoder, or -1 */
} posix_backend_data;

bool posix_common_init(console_object *obj);
void posix_common_shutdown(console_object *obj);

void posix_common_clear(console_object *obj);
void posix_common_clear_line(console_object *obj);
void posix_common_clear_to_eol(console_object *obj);
void posix_common_clear_to_bol(console_object *obj);
void posix_common_clear_to_eos(console_object *obj);
void posix_common_clear_to_bos(console_object *obj);
bool posix_common_get_size(console_object *obj, int *width, int *height);
void posix_common_save_cursor(console_object *obj);
void posix_common_restore_cursor(console_object *obj);
void posix_common_enter_alt_screen(console_object *obj);
void posix_common_leave_alt_screen(console_object *obj);

void posix_common_set_attribute(console_object *obj, const char *attr_name, bool enabled);
void posix_common_reset_attributes(console_object *obj);
void posix_common_set_fg_color(console_object *obj, zend_long color);
void posix_common_set_bg_color(console_object *obj, zend_long color);

zend_long posix_common_read_char(console_object *obj);
zend_long posix_common_read_key(console_object *obj);
bool posix_common_read_event(console_object *obj, console_key_event_t *ev);
bool posix_common_key_available(console_object *obj);

bool posix_common_enable_raw_mode(console_object *obj);
bool posix_common_disable_raw_mode(console_object *obj);
bool posix_common_enable_echo(console_object *obj);
bool posix_common_disable_echo(console_object *obj);
bool posix_common_set_canonical_mode(console_object *obj, bool enabled);

bool posix_common_get_cursor_position(console_object *obj, int *x, int *y);
void posix_common_set_cursor_position(console_object *obj, int x, int y);
void posix_common_move_cursor(console_object *obj, console_move_direction dir, int count);
void posix_common_show_cursor(console_object *obj);
void posix_common_hide_cursor(console_object *obj);

void posix_common_get_capabilities(console_object *obj, php_console_caps_t *caps);
bool posix_common_is_interactive(console_object *obj);

void posix_common_set_title(console_object *obj, const char *title);
zend_string *posix_common_get_title(console_object *obj);
void posix_common_beep(console_object *obj);

/* Helpers shared with OS-specific overrides. */
bool posix_common_write(const char *data, size_t len);
bool posix_common_writef(const char *fmt, ...);
/* Request-scoped copy of an environment variable (NULL if unset); the caller
 * releases it with zend_string_release(). Read under the TSRM env lock in ZTS. */
zend_string *posix_common_getenv(const char *name);
posix_backend_data *posix_common_data(console_object *obj);

#endif /* PHP_CONSOLE_POSIX_COMMON_H */
