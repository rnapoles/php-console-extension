/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

#ifndef PHP_CONSOLE_OBJECT_H
#define PHP_CONSOLE_OBJECT_H

#include "php.h"
#include "php_console_backend.h"
#include <stdbool.h>

struct _console_object {
	const console_backend_t *backend;
	void *backend_data;     /* opaque, owned/freed by the backend */

	bool raw_mode;
	bool echo_enabled;
	bool canonical_mode;
	bool cursor_visible;

	zend_long fg_color;     /* last color set via setForegroundColor(), CONSOLE_COLOR_* */
	zend_long bg_color;
};

extern zend_class_entry *console_ce_Console;

console_object *php_console_get_instance(void);
void php_console_rinit(void);
void php_console_rshutdown(void);
void php_console_register_console_class(void);

#endif /* PHP_CONSOLE_OBJECT_H */
