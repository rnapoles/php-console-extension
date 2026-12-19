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
#include "php_console_key_event.h"
#include "php_console_object.h"

ZEND_DECLARE_MODULE_GLOBALS(console)

/*
 * Module globals constructor. In ZTS builds this runs once per thread and
 * must prime the thread-local storage cache, otherwise CONSOLE_G() would
 * dereference a NULL cache (config.m4 builds with
 * -DZEND_ENABLE_STATIC_TSRMLS_CACHE=1).
 */
static PHP_GINIT_FUNCTION(console)
{
#if defined(ZTS) && defined(COMPILE_DL_CONSOLE)
	ZEND_TSRMLS_CACHE_UPDATE();
#endif
	memset(console_globals, 0, sizeof(*console_globals));
}

PHP_MINIT_FUNCTION(console)
{
	(void) type;
	(void) module_number;
	php_console_register_enums();
	php_console_register_interface();
	php_console_register_capabilities_class();
	php_console_register_key_event_class();
	php_console_register_console_class();
	return SUCCESS;
}

PHP_MSHUTDOWN_FUNCTION(console)
{
	(void) type;
	(void) module_number;
	return SUCCESS;
}

PHP_RINIT_FUNCTION(console)
{
	(void) type;
	(void) module_number;
#if defined(ZTS) && defined(COMPILE_DL_CONSOLE)
	ZEND_TSRMLS_CACHE_UPDATE();
#endif
	php_console_rinit();
	return SUCCESS;
}

PHP_RSHUTDOWN_FUNCTION(console)
{
	(void) type;
	(void) module_number;
	php_console_rshutdown();
	return SUCCESS;
}

PHP_MINFO_FUNCTION(console)
{
	(void) zend_module;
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
	PHP_RSHUTDOWN(console),
	PHP_MINFO(console),
	PHP_CONSOLE_VERSION,
	PHP_MODULE_GLOBALS(console),
	PHP_GINIT(console),
	NULL, /* GSHUTDOWN */
	NULL, /* post-deactivate */
	STANDARD_MODULE_PROPERTIES_EX
};

#ifdef COMPILE_DL_CONSOLE
#ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
#endif
ZEND_DLEXPORT zend_module_entry *get_module(void);
ZEND_GET_MODULE(console)
#endif
