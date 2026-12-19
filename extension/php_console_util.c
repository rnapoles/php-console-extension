/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

#include "php_console_util.h"
#include <string.h>

#ifdef PHP_WIN32
# include <windows.h>
#endif

#ifndef PHP_WIN32
/* Calling memset through a volatile function pointer stops the optimizer
 * from proving the store is dead (it cannot know what the pointer targets). */
static void *(*const volatile console_memset_fn)(void *, int, size_t) = memset;
#endif

void console_secure_wipe(void *ptr, size_t len)
{
	if (ptr == NULL || len == 0) {
		return;
	}
#ifdef PHP_WIN32
	SecureZeroMemory(ptr, len);
#else
	(void) console_memset_fn(ptr, 0, len);
#endif
}

size_t console_utf8_encode(zend_long codepoint, char out[4])
{
	zend_ulong cp;

	if (codepoint < 0 || codepoint > 0x10FFFF
		|| (codepoint >= 0xD800 && codepoint <= 0xDFFF)) {
		codepoint = 0xFFFD;
	}
	cp = (zend_ulong) codepoint;

	if (cp < 0x80) {
		out[0] = (char) cp;
		return 1;
	}
	if (cp < 0x800) {
		out[0] = (char) (0xC0 | (cp >> 6));
		out[1] = (char) (0x80 | (cp & 0x3F));
		return 2;
	}
	if (cp < 0x10000) {
		out[0] = (char) (0xE0 | (cp >> 12));
		out[1] = (char) (0x80 | ((cp >> 6) & 0x3F));
		out[2] = (char) (0x80 | (cp & 0x3F));
		return 3;
	}
	out[0] = (char) (0xF0 | (cp >> 18));
	out[1] = (char) (0x80 | ((cp >> 12) & 0x3F));
	out[2] = (char) (0x80 | ((cp >> 6) & 0x3F));
	out[3] = (char) (0x80 | (cp & 0x3F));
	return 4;
}
