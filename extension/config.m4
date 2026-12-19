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
    php_console_util.c \
    php_console_object.c \
    platform/posix_common/posix_common.c \
    platform/linux/console_linux.c \
    platform/macos/console_macos.c \
    platform/freebsd/console_freebsd.c \
    platform/windows/console_windows.c"

  dnl Export only get_module(): hides the internal posix_common_* / php_console_*
  dnl symbols from the dynamic symbol table (smaller attack surface, no symbol
  dnl interposition). Skipped on compilers that do not know the flag.
  console_cflags="-DZEND_ENABLE_STATIC_TSRMLS_CACHE=1"
  AC_MSG_CHECKING([whether the compiler supports -fvisibility=hidden])
  console_save_cflags="$CFLAGS"
  CFLAGS="$CFLAGS -fvisibility=hidden -Werror"
  AC_COMPILE_IFELSE([AC_LANG_PROGRAM([[]], [[]])],
    [console_visibility_flag="-fvisibility=hidden"; AC_MSG_RESULT([yes])],
    [console_visibility_flag=""; AC_MSG_RESULT([no])])
  CFLAGS="$console_save_cflags"
  if test -n "$console_visibility_flag"; then
    console_cflags="$console_cflags $console_visibility_flag"
  fi

  PHP_NEW_EXTENSION(console, $console_sources, $ext_shared,, $console_cflags)
  PHP_SUBST(CONSOLE_SHARED_LIBADD)
  PHP_INSTALL_HEADERS([ext/console], [php_console.h php_console_arginfo.h php_console_backend.h php_console_enums.h php_console_interface.h php_console_key_event.h php_console_object.h php_console_util.h])
fi
