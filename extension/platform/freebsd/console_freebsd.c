/* console extension for PHP (c) 2026 Reinier Nápoles Martínez <rnapoles86@gmail.com> */

/*
 * console_freebsd.c
 *
 * FreeBSD backend. The FreeBSD syscons/vt console and xterm-family
 * emulators are POSIX/termios-based like Linux and macOS, so this
 * reuses src/posix_common almost entirely. The FreeBSD-specific
 * refinement mirrors the Linux virtual-console case: the native
 * `syscons`/`vt` console (TERM=cons25 or TERM=xterm run directly on
 * the syscons driver) has more limited color/attribute support than
 * a full xterm-compatible emulator.
 */

#if defined(__FreeBSD__)

#include "console_freebsd.h"
#include "posix_common.h"
#include <stdlib.h>
#include <string.h>

static void freebsd_get_capabilities(console_object *obj, php_console_caps_t *caps)
{
	zend_string *term_z = posix_common_getenv("TERM");
	const char *term = term_z ? ZSTR_VAL(term_z) : NULL;

	posix_common_get_capabilities(obj, caps);

	if (term && strncmp(term, "cons25", 6) == 0) {
		/* Native FreeBSD syscons console: basic ANSI colors only. */
		caps->color256 = false;
		caps->true_color = false;
		caps->mouse = false;
	}
	if (term_z) {
		zend_string_release(term_z);
	}
}

static const console_backend_t freebsd_backend = {
	.name = "freebsd",

	.init = posix_common_init,
	.shutdown = posix_common_shutdown,

	.clear = posix_common_clear,
	.clear_line = posix_common_clear_line,
	.clear_to_end_of_line = posix_common_clear_to_eol,
	.clear_to_beginning_of_line = posix_common_clear_to_bol,
	.clear_to_end_of_screen = posix_common_clear_to_eos,
	.clear_to_beginning_of_screen = posix_common_clear_to_bos,
	.get_size = posix_common_get_size,
	.save_cursor_position = posix_common_save_cursor,
	.restore_cursor_position = posix_common_restore_cursor,
	.enter_alternate_screen = posix_common_enter_alt_screen,
	.leave_alternate_screen = posix_common_leave_alt_screen,

	.set_attribute = posix_common_set_attribute,
	.reset_attributes = posix_common_reset_attributes,
	.set_foreground_color = posix_common_set_fg_color,
	.set_background_color = posix_common_set_bg_color,

	.read_char = posix_common_read_char,
	.read_key = posix_common_read_key,
	.read_event = posix_common_read_event,
	.key_available = posix_common_key_available,

	.enable_raw_mode = posix_common_enable_raw_mode,
	.disable_raw_mode = posix_common_disable_raw_mode,
	.enable_echo = posix_common_enable_echo,
	.disable_echo = posix_common_disable_echo,
	.set_canonical_mode = posix_common_set_canonical_mode,

	.get_cursor_position = posix_common_get_cursor_position,
	.set_cursor_position = posix_common_set_cursor_position,
	.move_cursor = posix_common_move_cursor,
	.show_cursor = posix_common_show_cursor,
	.hide_cursor = posix_common_hide_cursor,

	.get_capabilities = freebsd_get_capabilities,
	.is_interactive = posix_common_is_interactive,

	.set_title = posix_common_set_title,
	.get_title = posix_common_get_title,
	.beep = posix_common_beep,
};

const console_backend_t *php_console_get_backend(void)
{
	return &freebsd_backend;
}

#endif /* __FreeBSD__ */
