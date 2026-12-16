/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

#ifndef PHP_CONSOLE_INTERFACE_H
#define PHP_CONSOLE_INTERFACE_H

#include "php.h"

extern zend_class_entry *console_ce_ConsoleInterface;

void php_console_register_interface(void);

#endif
