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

  dnl ---- Defensive compiler / linker flags -------------------------------
  dnl Every flag is probed first, so the build stays portable across
  dnl GCC / Clang versions and platforms (-z relro/now are ELF only).
  dnl -fvisibility=hidden exports only get_module() (ZEND_DLEXPORT); all other
  dnl posix_common_* / php_console_* symbols stay internal.
  console_cflags="-DZEND_ENABLE_STATIC_TSRMLS_CACHE=1"

  for console_flag in -Wall -Wextra -Werror=implicit-function-declaration \
                      -fstack-protector-strong -fPIC -fvisibility=hidden; do
    AC_MSG_CHECKING([whether the compiler supports $console_flag])
    console_save_cflags="$CFLAGS"
    CFLAGS="$CFLAGS $console_flag -Werror"
    AC_COMPILE_IFELSE([AC_LANG_PROGRAM([[]], [[]])],
      [console_cflags="$console_cflags $console_flag"; AC_MSG_RESULT([yes])],
      [AC_MSG_RESULT([no])])
    CFLAGS="$console_save_cflags"
  done

  dnl _FORTIFY_SOURCE needs optimization (it is a no-op plus a warning at -O0,
  dnl which is what a --enable-debug PHP uses), and some toolchains predefine
  dnl it at another level, hence the -U first.
  case "$CFLAGS" in
    *-O1*|*-O2*|*-O3*|*-Os*)
      AC_MSG_CHECKING([whether the compiler supports -D_FORTIFY_SOURCE=2])
      console_save_cflags="$CFLAGS"
      CFLAGS="$CFLAGS -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2 -Werror"
      AC_COMPILE_IFELSE([AC_LANG_PROGRAM([[#include <string.h>]], [[char b[4]; memset(b, 0, sizeof(b)); return b[0];]])],
        [console_cflags="$console_cflags -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2"; AC_MSG_RESULT([yes])],
        [AC_MSG_RESULT([no])])
      CFLAGS="$console_save_cflags"
      ;;
  esac

  AC_MSG_CHECKING([whether the linker supports -z relro -z now])
  console_save_ldflags="$LDFLAGS"
  LDFLAGS="$LDFLAGS -Wl,-z,relro,-z,now"
  AC_LINK_IFELSE([AC_LANG_PROGRAM([[]], [[]])],
    [CONSOLE_SHARED_LIBADD="$CONSOLE_SHARED_LIBADD -Wl,-z,relro,-z,now"; AC_MSG_RESULT([yes])],
    [AC_MSG_RESULT([no])])
  LDFLAGS="$console_save_ldflags"

  PHP_NEW_EXTENSION(console, $console_sources, $ext_shared,, $console_cflags)
  PHP_SUBST(CONSOLE_SHARED_LIBADD)
  PHP_INSTALL_HEADERS([ext/console], [php_console.h php_console_arginfo.h php_console_backend.h php_console_enums.h php_console_interface.h php_console_key_event.h php_console_object.h php_console_util.h])
fi
