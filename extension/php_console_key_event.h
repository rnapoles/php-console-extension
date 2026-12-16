/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * php_console_key_event.h
 *
 * Registers `final readonly class KeyEvent`, the value object returned by
 * Console::readEvent(): the special key (or null for a printable
 * character), the typed character and the Ctrl / Alt / Shift modifiers.
 */

#ifndef PHP_CONSOLE_KEY_EVENT_H
#define PHP_CONSOLE_KEY_EVENT_H

#include "php.h"
#include "php_console_backend.h"

extern zend_class_entry *console_ce_KeyEvent;

void php_console_register_key_event_class(void);

/* Allocates a fully-initialized KeyEvent (refcount 1, owned by caller). */
zend_object *php_console_key_event_create(const console_key_event_t *ev);

#endif /* PHP_CONSOLE_KEY_EVENT_H */
