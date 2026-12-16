/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * php_console_capabilities.h
 *
 * Registers `final readonly class ConsoleCapabilities`.
 *
 * Because the source spec uses a class-level `readonly` modifier,
 * the realistic minimum supported PHP version for this extension is
 * 8.2 (class-level readonly was introduced in 8.2; per-property
 * readonly and native enums require 8.1). See README.md.
 */

#ifndef PHP_CONSOLE_CAPABILITIES_H
#define PHP_CONSOLE_CAPABILITIES_H

#include "php.h"
#include "php_console_backend.h"

extern zend_class_entry *console_ce_ConsoleCapabilities;

void php_console_register_capabilities_class(void);

/* Allocates and returns a new, fully-initialized ConsoleCapabilities
 * object (refcount 1, owned by caller) from a filled-in caps struct. */
zend_object *php_console_capabilities_create(const php_console_caps_t *caps);

#endif /* PHP_CONSOLE_CAPABILITIES_H */
