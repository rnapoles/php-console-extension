/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * php_console_util.h
 *
 * Small, dependency-free helpers shared by the object layer and the
 * backends: secure memory wiping and strict UTF-8 encoding.
 */

#ifndef PHP_CONSOLE_UTIL_H
#define PHP_CONSOLE_UTIL_H

#include <stddef.h>
#include "php.h"

/* Largest coordinate / repeat count accepted from userland. Matches the
 * Windows COORD (SHORT) limit and keeps every int computation in the
 * backends free of overflow. */
#define CONSOLE_MAX_COORD 32767

/*
 * Overwrites `len` bytes at `ptr` with zeros in a way the compiler cannot
 * remove as a dead store (SecureZeroMemory / volatile function pointer).
 * Safe to call with ptr == NULL or len == 0.
 */
void console_secure_wipe(void *ptr, size_t len);

/*
 * Encodes `codepoint` as UTF-8 into `out` (at least 4 bytes) and returns the
 * number of bytes written (1..4). Surrogates and values outside 0..0x10FFFF
 * are replaced by U+FFFD, so the output is always valid UTF-8.
 */
size_t console_utf8_encode(zend_long codepoint, char out[4]);

#endif /* PHP_CONSOLE_UTIL_H */
