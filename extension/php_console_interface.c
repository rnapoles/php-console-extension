/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * php_console_interface.c
 *
 * Registers `interface ConsoleInterface` with the exact method set
 * from the specification. All methods are abstract (no bodies); the
 * `Console` class (php_console_object.c) provides the implementation.
 */

#include "php_console_interface.h"
#include "zend_interfaces.h"

zend_class_entry *console_ce_ConsoleInterface;

#define AB (ZEND_ACC_PUBLIC | ZEND_ACC_ABSTRACT | ZEND_ACC_STATIC)

#include "php_console_arginfo.h"

static const zend_function_entry console_interface_methods[] = {
	/* Screen and terminal control */
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, clear, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, clearLine, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, clearToEndOfLine, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, clearToBeginningOfLine, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, clearToEndOfScreen, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, clearToBeginningOfScreen, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, getSize, ai_ret_array, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, getWidth, ai_ret_int, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, getHeight, ai_ret_int, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, saveCursorPosition, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, restoreCursorPosition, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, enterAlternateScreen, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, leaveAlternateScreen, ai_void, AB)

	/* Text attributes */
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, setAttribute, ai_setAttribute, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, resetAttributes, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, setForegroundColor, ai_setColor, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, getForegroundColor, ai_ret_color, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, setBackgroundColor, ai_setColor, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, getBackgroundColor, ai_ret_color, AB)

	/* Input handling */
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, read, ai_ret_int, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, readKey, ai_ret_key, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, readEvent, ai_ret_key_event, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, keyAvailable, ai_ret_bool, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, readLine, ai_readLine, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, readPassword, ai_readLine, AB)

	/* Terminal modes */
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, enableRawMode, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, disableRawMode, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, isRawMode, ai_ret_bool, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, enableEcho, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, disableEcho, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, setCanonicalMode, ai_setCanonicalMode, AB)

	/* Cursor manipulation */
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, getCursorPosition, ai_ret_array, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, setCursorPosition, ai_setCursorPosition, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, moveCursorUp, ai_moveCursor, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, moveCursorDown, ai_moveCursor, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, moveCursorLeft, ai_moveCursor, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, moveCursorRight, ai_moveCursor, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, moveCursorToStartOfLine, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, moveCursorToEndOfLine, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, showCursor, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, hideCursor, ai_void, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, isCursorVisible, ai_ret_bool, AB)

	/* Terminal capabilities */
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, getCapabilities, ai_ret_caps, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, isInteractive, ai_ret_bool, AB)

	/* Output */
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, write, ai_write, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, writeLine, ai_write, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, flush, ai_void, AB)

	/* Terminal metadata */
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, setTitle, ai_setTitle, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, getTitle, ai_ret_string, AB)
	ZEND_ABSTRACT_ME_WITH_FLAGS(ConsoleInterface, beep, ai_void, AB)

	PHP_FE_END
};

void php_console_register_interface(void)
{
	zend_class_entry ce;
	INIT_CLASS_ENTRY(ce, "ConsoleInterface", console_interface_methods);
	console_ce_ConsoleInterface = zend_register_internal_interface(&ce);
}
