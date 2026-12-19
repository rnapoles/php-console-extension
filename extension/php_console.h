/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * php_console.h
 *
 * Main header for the `console` PHP extension.
 *
 * Provides a platform-independent, object-oriented abstraction over
 * terminal/console primitives (color, cursor, input modes, capability
 * detection) for Linux, macOS, FreeBSD and Windows.
 */

#ifndef PHP_CONSOLE_H
#define PHP_CONSOLE_H

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"

extern zend_module_entry console_module_entry;
#define phpext_console_ptr &console_module_entry

#define PHP_CONSOLE_VERSION "1.0.0"
#define PHP_CONSOLE_EXTNAME "console"

#ifdef PHP_WIN32
# define PHP_CONSOLE_API __declspec(dllexport)
#elif defined(__GNUC__) && __GNUC__ >= 4
# define PHP_CONSOLE_API __attribute__((visibility("default")))
#else
# define PHP_CONSOLE_API
#endif

#ifdef ZTS
#include "TSRM.h"
#endif

#include "php_streams.h"
#include "php_console_backend.h"
#include "php_console_object.h"

ZEND_BEGIN_MODULE_GLOBALS(console)
	console_object state;
	bool initialized;
	/* Request-scoped terminal streams (POSIX backends): dup of fd 0/1 opened
	 * through php://stdin and php://stdout, closed in RSHUTDOWN. */
	php_stream *term_in;
	php_stream *term_out;
ZEND_END_MODULE_GLOBALS(console)

ZEND_EXTERN_MODULE_GLOBALS(console)

#ifdef ZTS
# define CONSOLE_G(v) ZEND_TSRMG(console_globals_id, zend_console_globals *, v)
#else
# define CONSOLE_G(v) (console_globals.v)
#endif

PHP_MINIT_FUNCTION(console);
PHP_MSHUTDOWN_FUNCTION(console);
PHP_RINIT_FUNCTION(console);
PHP_RSHUTDOWN_FUNCTION(console);
PHP_MINFO_FUNCTION(console);

#endif /* PHP_CONSOLE_H */
