/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * console.c
 *
 * Module entry point: MINIT registers all classes/enums in dependency
 * order (enums and the interface first, since the Console class and
 * ConsoleCapabilities reference them).
 */

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "ext/standard/info.h"
#include "php_console.h"
#include "php_console_enums.h"
#include "php_console_interface.h"
#include "php_console_capabilities.h"
#include "php_console_object.h"

ZEND_DECLARE_MODULE_GLOBALS(console)

static void php_console_globals_ctor(zend_console_globals *console_globals)
{
	memset(console_globals, 0, sizeof(zend_console_globals));
}

PHP_MINIT_FUNCTION(console)
{
	ZEND_INIT_MODULE_GLOBALS(console, php_console_globals_ctor, NULL);
	php_console_register_enums();
	php_console_register_interface();
	php_console_register_capabilities_class();
	php_console_register_console_class();
	return SUCCESS;
}

PHP_MSHUTDOWN_FUNCTION(console)
{
	return SUCCESS;
}

PHP_RINIT_FUNCTION(console)
{
	php_console_rinit();
	return SUCCESS;
}

PHP_RSHUTDOWN_FUNCTION(console)
{
	php_console_rshutdown();
	return SUCCESS;
}

PHP_MINFO_FUNCTION(console)
{
	php_info_print_table_start();
	php_info_print_table_header(2, "console support", "enabled");
	php_info_print_table_row(2, "version", PHP_CONSOLE_VERSION);
#if defined(PHP_WIN32)
	php_info_print_table_row(2, "backend", "windows (Win32 Console API)");
#elif defined(__linux__)
	php_info_print_table_row(2, "backend", "linux (termios + ANSI)");
#elif defined(__APPLE__)
	php_info_print_table_row(2, "backend", "macos (termios + ANSI)");
#elif defined(__FreeBSD__)
	php_info_print_table_row(2, "backend", "freebsd (termios + ANSI)");
#else
	php_info_print_table_row(2, "backend", "unknown");
#endif
	php_info_print_table_end();
}

static const zend_function_entry console_functions[] = {
	PHP_FE_END
};

zend_module_entry console_module_entry = {
	STANDARD_MODULE_HEADER,
	PHP_CONSOLE_EXTNAME,
	console_functions,
	PHP_MINIT(console),
	PHP_MSHUTDOWN(console),
	PHP_RINIT(console),
	NULL, /* RSHUTDOWN */
	PHP_MINFO(console),
	PHP_CONSOLE_VERSION,
	STANDARD_MODULE_PROPERTIES
};

#ifdef COMPILE_DL_CONSOLE
#ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
#endif
ZEND_GET_MODULE(console)
#endif
