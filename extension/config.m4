dnl config.m4 for the `console` extension (Linux, macOS, FreeBSD via phpize)

PHP_ARG_ENABLE([console],
  [whether to enable the console extension],
  [AS_HELP_STRING([--enable-console],
    [Enable the console extension (cross-platform terminal API)])],
  [no],
  [yes])

if test "$PHP_CONSOLE" != "no"; then
  AC_DEFINE(HAVE_CONSOLE, 1, [Whether the console extension is available])

  PHP_ADD_INCLUDE([$abs_srcdir])
  PHP_ADD_INCLUDE([$abs_srcdir/platform/posix_common])

  console_sources="console.c \
    php_console_enums.c \
    php_console_interface.c \
    php_console_capabilities.c \
    php_console_key_event.c \
    php_console_object.c \
    platform/posix_common/posix_common.c \
    platform/linux/console_linux.c \
    platform/macos/console_macos.c \
    platform/freebsd/console_freebsd.c \
    platform/windows/console_windows.c"

  PHP_NEW_EXTENSION(console, $console_sources, $ext_shared,, -DZEND_ENABLE_STATIC_TSRMLS_CACHE=1)
  PHP_SUBST(CONSOLE_SHARED_LIBADD)
  PHP_INSTALL_HEADERS([ext/console], [php_console.h php_console_arginfo.h php_console_backend.h php_console_enums.h php_console_interface.h php_console_key_event.h php_console_object.h])
fi
