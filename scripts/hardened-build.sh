#!/usr/bin/env bash
# Builds and tests the extension with strict diagnostics and binary hardening.
#
#   scripts/hardened-build.sh [gcc|clang]            hardened build + PHPT suite
#   scripts/hardened-build.sh gcc ubsan              + UndefinedBehaviorSanitizer
#   scripts/hardened-build.sh gcc valgrind           + Valgrind memcheck over the tests
#
# Requires phpize/php-config of the PHP version under test in PATH.
set -euo pipefail

CC_NAME="${1:-gcc}"
MODE="${2:-hardened}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

cp -r "$ROOT/extension" "$WORK/extension"
cp -r "$ROOT/tests" "$WORK/extension/tests"
cd "$WORK/extension"

WARN="-Wall -Wextra -Wformat=2 -Wformat-security -Wconversion -Wsign-conversion \
-Wstrict-prototypes -Wmissing-prototypes -Wnull-dereference -Wundef -Wpointer-arith \
-Wcast-qual -Wwrite-strings -Wno-unused-parameter -Wno-missing-field-initializers"
HARDEN="-O2 -g -std=gnu11 -fPIC -fvisibility=hidden -fstack-protector-strong -fstack-clash-protection \
-fno-strict-overflow -fno-delete-null-pointer-checks -D_FORTIFY_SOURCE=3 -D_GLIBCXX_ASSERTIONS"
case "$(uname -m)" in x86_64) HARDEN="$HARDEN -fcf-protection=full" ;; esac
LDHARDEN="-Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack"

CFLAGS="$WARN $HARDEN"
LDFLAGS="$LDHARDEN"
if [ "$MODE" = "ubsan" ]; then
  CFLAGS="$CFLAGS -fsanitize=undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer"
  LDFLAGS="$LDFLAGS -fsanitize=undefined"
fi

phpize >/dev/null
CC="$CC_NAME" ./configure --enable-console CFLAGS="$CFLAGS" LDFLAGS="$LDFLAGS" >/dev/null
make -j"$(nproc 2>/dev/null || echo 2)"

export NO_INTERACTION=1 REPORT_EXIT_STATUS=1
case "$MODE" in
  ubsan)
    # The sanitizer runtime must be loaded before the extension.
    LIB="$($CC_NAME -print-file-name=libubsan.so)"
    export LD_PRELOAD="$LIB" UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1"
    make test TESTS=tests/
    ;;
  valgrind)
    # USE_ZEND_ALLOC=0: PHP uses plain malloc so memcheck sees every allocation.
    USE_ZEND_ALLOC=0 make test TESTS="-m tests/"
    ;;
  *)
    make test TESTS=tests/
    ;;
esac
