# Recommended Compiler & Sanitizer Flags

All of these are wired into [`scripts/hardened-build.sh`](../../scripts/hardened-build.sh) and the `hardening` job of `.github/workflows/ci.yml`.

`config.m4` already applies a probed subset by itself (`-Wall -Wextra -Werror=implicit-function-declaration -fstack-protector-strong -fPIC -fvisibility=hidden`, `-D_FORTIFY_SOURCE=2` when optimizing, `-Wl,-z,relro,-z,now`); the sections below are the stricter set used by `scripts/hardened-build.sh`.

## Compile-time diagnostics (GCC and Clang)

```
-std=gnu11 -Wall -Wextra -Wformat=2 -Wformat-security \
-Wconversion -Wsign-conversion -Wstrict-prototypes -Wmissing-prototypes \
-Wnull-dereference -Wundef -Wpointer-arith -Wcast-qual -Wwrite-strings \
-Wno-unused-parameter -Wno-missing-field-initializers
```

`-Wno-unused-parameter` and `-Wno-missing-field-initializers` silence PHP's callback signatures and designated initializers. `-Wsign-conversion` and `-Wcast-qual` also report code inside PHP's own headers and arginfo macros; filter the output to this project's files (`php_console_*.c`, `console.c`, `platform/`). Optional extras: `-Wformat-overflow=2 -Wformat-truncation=2 -Wstringop-overflow=4 -fanalyzer` (GCC 13+; `-fanalyzer` is noisy with PHP headers).

Do not add `-Werror` with the full set: third-party headers will fail the build. Use `-Werror=format-security -Werror=implicit-function-declaration -Werror=incompatible-pointer-types` instead.

## Binary hardening

```
CFLAGS : -O2 -g -fPIC -fvisibility=hidden \
         -fstack-protector-strong -fstack-clash-protection \
         -fno-strict-overflow -fno-delete-null-pointer-checks \
         -D_FORTIFY_SOURCE=3 -fcf-protection=full          # x86-64 only
         # optional: -ftrivial-auto-var-init=zero (GCC 12+, Clang 8+)
LDFLAGS: -Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack
```

- `-D_FORTIFY_SOURCE=3` needs `-O1` or higher and glibc 2.34+ (use `=2` on older systems).
- **PIE:** `-pie` / `-fPIE` applies to executables. A PHP extension is a shared object and uses `-fPIC`; build the `php` binary itself with `-fPIE -pie` and the extension is then loaded at a randomized address (ASLR).
- Full RELRO (`-z relro -z now`) and a non-executable stack were verified on the built module with `readelf` (`GNU_RELRO`, `BIND_NOW`, `GNU_STACK RW`).
- `-fvisibility=hidden` is already applied by `config.m4`; `nm -D modules/console.so` lists only `get_module`.
- Windows (MSVC): `/GS /guard:cf /sdl /W4 /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA` (set through `CFLAGS` / `LDFLAGS` for `configure.bat` or the `args` input of the CI action).

## Runtime testing

```
# UndefinedBehaviorSanitizer (works with a stock PHP)
CFLAGS  : -fsanitize=undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
LDFLAGS : -fsanitize=undefined
run     : LD_PRELOAD="$(gcc -print-file-name=libubsan.so)" \
          UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 make test TESTS=tests/

# Valgrind memcheck (works with a stock PHP)
make test TESTS="-m tests/"
```

**AddressSanitizer:** PHP loads extensions with `dlopen(RTLD_DEEPBIND)`, which the ASan runtime rejects, so ASan only works if PHP itself is built with it:

```
# in php-src
CC=clang CFLAGS="-fsanitize=address -fno-omit-frame-pointer -O1 -g" \
LDFLAGS="-fsanitize=address" ./configure --enable-debug --enable-console=shared
USE_ZEND_ALLOC=0 ASAN_OPTIONS=detect_leaks=1 make test TESTS=ext/console/tests
```

`USE_ZEND_ALLOC=0` makes PHP use `malloc`, so ASan and Valgrind see individual allocations. For ZTS coverage add `ThreadSanitizer` (`-fsanitize=thread`) on a ZTS PHP built the same way.

## One-liners

```
scripts/hardened-build.sh gcc            # strict warnings + hardening + tests
scripts/hardened-build.sh clang
scripts/hardened-build.sh gcc ubsan
scripts/hardened-build.sh gcc valgrind
```
