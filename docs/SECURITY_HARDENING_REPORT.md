# Security Hardening Report: `console` PHP extension

Scope: every `.c`, `.h`, `config.m4`, `config.w32` file in `extension/`, plus `tests/`. The extension is a terminal-control library (colors, cursor, raw keyboard input, terminal metadata). It has no network input and no privilege boundary; its attack surface is (a) userland arguments, (b) bytes arriving from the terminal on stdin, (c) environment variables, (d) bytes it writes to the terminal.

Policy applied: Zend Engine APIs first (`emalloc` family, `zend_string`, `smart_str`/`vspprintf`, `ZEND_STRTOL`, `php_stream_*`, `zend_throw_*` / `zend_argument_*_error`); C stdlib only where no Zend equivalent exists (termios, `ioctl`, `poll`, `isatty`, `getenv`, Win32 console API), each of those listed in section 3.

## 1. Executive summary

| | Original upload | Before this pass | After |
|---|---|---|---|
| Memory-corruption bugs found | 0 | 0 | 0 |
| ZTS crash (NULL TSRM cache in `RINIT`) | present | fixed | fixed |
| Terminal injection (OSC title) | present | fixed | fixed, plus NUL rejected |
| Lenient UTF-8 / integer truncation / fail-open password | present | fixed | fixed |
| Allocators | `emalloc` + libc `malloc`/`free` in Windows backend and password buffer | libc `malloc`/`free` in 2 places | **Zend allocators only** |
| Terminal I/O | raw `read(2)`/`write(2)` | raw `read(2)`/`write(2)` | **`php_stream_*`** (fd-level only for termios/poll) |
| libc formatting / parsing | `snprintf`, `vsnprintf`, `atoi`, `sscanf`, `strtol` | `snprintf`, `vsnprintf`, `strtol` | **`vspprintf`, `zend_string`, `ZEND_STRTOL`, `zend_snprintf`** |
| Exported symbols | 62 | 1 | 1 (`get_module`) |
| Compiler/linker hardening in `config.m4` | none | `-fvisibility=hidden` | full probed set (section 5) |
| PHPT tests | 5 | 10 (+2 Windows-only) | **14 (+2 Windows-only)** |
| Verified on | NTS release | NTS release | **NTS debug, ZTS debug, UBSan, Valgrind (`USE_ZEND_ALLOC=0`), clang + gcc** |

Posture: there is no known memory-corruption or code-execution path. Remaining residual risks are listed in section 7.

## 2. Vulnerability & finding log

Severity reflects practical impact in this code base. Line numbers refer to the tree **before** this pass (`B`) and the delivered tree (`A`). Earlier-pass findings (IDs M-*/L-* in [`docs/SECURITY-AUDIT.md`](docs/SECURITY-AUDIT.md) and the 01 risk summary in `docs/security/`) are kept in the index at the end of this section.

### Critical / High

None found.

### Medium

**H-M1: password buffer allocated with libc `malloc`/`free`, outside the Zend allocator**
- File: `extension/php_console_object.c` (B:374-417, `console_line_buf` + `console_read_line_impl`).
- Root cause: the previous pass used libc `malloc` so that an allocation failure would not bail out before the password could be wiped. That violates the allocator policy (memory-limit accounting, `USE_ZEND_ALLOC` tooling, leak detection in debug builds), and `free` of a buffer that `zend_string_init()` copied from was unobserved by PHP's leak checker.
- Fix: request-scoped `zend_string` scratch buffer that grows by doubling (capped at 1 MiB, overflow-checked); every superseded copy and the final copy are wiped; the whole read loop runs inside `zend_try`, so on a memory-limit bailout the scratch buffer is wiped and the bailout is re-raised with `zend_bailout()`; echo is restored before re-raising.
```diff
-	tmp = malloc(newcap);
-	if (tmp == NULL) { return false; }
-	... memcpy ...; if (wipe) console_secure_wipe(b->data, b->cap); free(b->data);
+	zend_try {
+		...
+		grown = zend_string_alloc(cap, 0);          /* may bail out: handled below */
+		memcpy(ZSTR_VAL(grown), ZSTR_VAL(scratch), len);
+		if (is_password) console_secure_wipe(ZSTR_VAL(scratch), ZSTR_LEN(scratch));
+		zend_string_efree(scratch);
+		scratch = grown;
+		...
+	} zend_catch { bailed = true; } zend_end_try();
+	... wipe + release scratch, restore echo ...
+	if (bailed) zend_bailout();
```
- Found by: policy audit; `-Wclobbered` additionally flagged `restore_echo` as clobberable across `longjmp`, now `volatile`.

**H-M2: `Console::setTitle()` silently accepted embedded NUL bytes**
- File: `extension/php_console_object.c` (B:`setTitle`, A:`console_sanitize_title` + `PHP_METHOD(Console, setTitle)`).
- Root cause: the title reaches C-string terminal/OS APIs (`strlen()` in the POSIX backend, `MultiByteToWideChar(-1)` on Windows). A NUL silently truncated or was stripped instead of being reported. Control characters are still stripped (OSC injection fix, earlier pass).
- Fix: binary-safety check and `ValueError`.
```diff
+	if (UNEXPECTED(ZSTR_LEN(title) != strlen(ZSTR_VAL(title)))) {
+		zend_argument_value_error(1, "must not contain any null bytes");
+		RETURN_THROWS();
+	}
```
- Test: `tests/013-null-byte-and-empty-input.phpt`.

### Low

**H-L1: terminal I/O bypassed the PHP stream layer**
- File: `extension/platform/posix_common/posix_common.c` (B:50 `write`, B:292/326/429/457/679 `read`).
- Root cause: raw `write(STDOUT_FILENO)` / `read(STDIN_FILENO)` ignore PHP's stream layer and its error handling.
- Fix: dup'd `php://stdin` / `php://stdout` streams (`php_stream_open_wrapper`), kept in module globals (`CONSOLE_G(term_in/term_out)`), unbuffered on input (`PHP_STREAM_OPTION_READ_BUFFER` = none, so `poll()` and the termios modes see exactly what was consumed), errors suppressed (`PHP_STREAM_FLAG_SUPPRESS_ERRORS`), closed in `RSHUTDOWN` after the backend's last write.
```diff
-	written = write(STDOUT_FILENO, data + total, len - total);
+	ssize_t written = php_stream_write(out, data + total, len - total);
...
-	do { n = read(STDIN_FILENO, &b, 1); } while (n < 0 && errno == EINTR);
+	if (!posix_read_byte(&b)) { ... }       /* php_stream_read, EINTR-aware */
```

**H-L2: libc formatting and parsing in the POSIX backend**
- File: `posix_common.c` (B:91 `snprintf`, B:116 `vsnprintf` into a 128-byte buffer, B:188 `strtol`).
- Fix: `vspprintf()` (exactly sized, emalloc'd, then `efree`) so no truncation exists; environment values are copied into a `zend_string` (`posix_common_getenv()` now returns `zend_string *`, no fixed buffer, no truncation path); dimension parsing uses `ZEND_STRTOL` with full-string and range validation.
```diff
-	n = vsnprintf(buf, sizeof(buf), fmt, args);
+	n = vspprintf(&buf, 0, fmt, args);  ... efree(buf);
-	int n = snprintf(buf, size, "%s", value);
+	copy = zend_string_init(value, strlen(value), 0);
-	v = strtol(buf, &end, 10);
+	v = ZEND_STRTOL(ZSTR_VAL(value), &end, 10);
```

**H-L3: libc allocators and `_snprintf` in the Windows backend**
- File: `extension/platform/windows/console_windows.c` (B:125/128 `calloc`/`free` in `utf8_to_wide`, B:156/216 `calloc`/`free` of backend data, B:527 `_snprintf`, B:918 `free`).
- Fix: `safe_emalloc(count, size, 0)` (overflow-checked) / `ecalloc` / `efree` / `zend_snprintf`. Compiled for syntax and warnings with mingw-w64 against a PHP shim; the CI Windows jobs build it with MSVC.

**H-L4: `KeyEvent::__construct()` continued after the first readonly error**
- File: `extension/php_console_key_event.c` (B:29).
- Root cause: calling the constructor twice made every later `zend_update_property_*` overwrite the pending exception (the message named the wrong property).
- Fix: `if (UNEXPECTED(EG(exception))) return;` after each property write. Test: `tests/015-object-construction-failures.phpt`.

**H-L5: compiler diagnostics**
- `-Wextra` under clang reported unused parameters in module/ctor functions; `-Wclobbered` reported `restore_echo`. Fixed (`(void) param;`, `volatile`). Result: zero warnings from this project's sources with GCC 13 and Clang 18 (diagnostics inside PHP's own headers excluded).

**H-L6: build flags**
- `config.m4` only set `-fvisibility=hidden`. Now the full probed set (section 5).

### Verified, no finding (this pass)

- **ZPP:** every `PHP_METHOD` uses `ZEND_PARSE_PARAMETERS_START/NONE` (no legacy `zend_parse_parameters`). Object params use `Z_PARAM_OBJECT_OF_CLASS` / `Z_PARAM_OBJ_OF_CLASS_OR_NULL`.
- **Narrowing casts:** every `zend_long` is range-checked (`0..32767`) before `(int)`.
- **CoW / refcounts:** no argument `zend_string` is mutated in place (sanitizing allocates a new string); enum cases returned with `RETURN_OBJ_COPY`; `zval` temporaries released after `zend_update_property`.
- **`HASH_OF` / `ZEND_HASH_FOREACH_*`:** not used anywhere, so no mutation-during-iteration risk.
- **Custom `zend_object`:** none (`KeyEvent`, `ConsoleCapabilities` use the standard object handlers; `Console` is a static, non-instantiable class), so there is no `free_obj` / `dtor_obj` path. `ConsoleCapabilities` and `KeyEvent` are `NOT_SERIALIZABLE`.
- **INI directives:** none are registered, so nothing can be overridden at runtime.
- **Files / `open_basedir`:** the extension opens no paths; its only streams are the dup'd `php://stdin` / `php://stdout`.

### Index of earlier-pass findings (all fixed; details in `docs/SECURITY-AUDIT.md` and `docs/security/01-vulnerability-risk-summary.md`)

| ID | Sev | Summary |
|---|---|---|
| ZTS crash | High (availability) | `CONSOLE_G()` used before `ZEND_TSRMLS_CACHE_UPDATE()`: SIGSEGV in `RINIT` on ZTS (`PHP_GINIT` added) |
| M-1 | Medium | OSC escape injection through `setTitle()` |
| M-2 | Medium | lenient UTF-8 decoder (overlong, surrogates, swallowed bytes) |
| M-3 | Medium | `(int)` truncation and signed overflow in cursor APIs |
| M-4 | Medium | `readPassword()` fail-open, echo-state clobbering |
| SEC-2 | Medium | password copies left in freed heap / stack |
| L-1..L-8 | Low | NULL backend deref, termios not restored, env `COLUMNS`/`LINES`, `EAGAIN` truncation, Windows title/mode handling, `getenv` race (ZTS), serialization of value objects |

## 3. Zend API migration audit

| Before | After | Where |
|---|---|---|
| `malloc` / `free` (password buffer) | `zend_string_alloc` / `zend_string_efree` (+ `zend_try`) | `php_console_object.c` |
| `calloc(1, n)` / `free` (Windows backend data) | `ecalloc` / `efree` | `console_windows.c` |
| `calloc(n, size)` / `free` (UTF-16 conversion buffer) | `safe_emalloc(n, size, 0)` / `efree` | `console_windows.c` |
| `smart_str` growth for passwords | request-scoped `zend_string` with explicit wipe | `php_console_object.c` |
| `vsnprintf(buf[128])` | `vspprintf()` + `efree` | `posix_common.c` |
| `snprintf` env copy into `char[64]` | `zend_string_init` (`zend_string *` API) | `posix_common.c` and the three OS files |
| `strtol` | `ZEND_STRTOL` | `posix_common.c` |
| `_snprintf` | `zend_snprintf` | `console_windows.c` |
| `atoi`, `sscanf("%d")` (earlier pass) | bounded 5-digit parser; strict cursor-report parser | `posix_common.c` |
| `read(0)` / `write(1)` | `php_stream_read` / `php_stream_write` on `php://stdin` / `php://stdout` | `posix_common.c` |
| `fd_set` + `select` (earlier pass) | `poll` | `posix_common.c` |
| `throw` conventions | `zend_throw_exception`, `zend_argument_value_error`, `zend_throw_error`, `RETURN_THROWS()` | `php_console_object.c` |

**Calls intentionally kept (no Zend equivalent):**
- `tcgetattr` / `tcsetattr` / `ioctl(TIOCGWINSZ)` / `isatty` / `poll` on the controlling terminal: raw terminal modes cannot be expressed through `php_stream`. They act on fd 0/1, which share the open file description of the dup'd streams.
- `getenv`: CLI's `sapi_getenv()` returns NULL, so the libc call is used, under `tsrm_env_lock()` in ZTS builds (PHP 8.1+) and copied into a `zend_string` immediately.
- Win32 Console API (`ReadConsoleInputW`, `WriteConsoleA`, `SetConsoleMode`, ...): platform API, no PHP wrapper.
- `memcpy` / `memset` / `strcmp` / `strlen` / `strstr`: used only on buffers with verified lengths or NUL-terminated `zend_string` / literal data.
- `free` / `malloc`: none remain in the code base.

## 4. Zend lifecycle & ZTS audit

**Allocator consistency.** POSIX backend data: `pecalloc(..., 0)` (= `emalloc`) / `pefree(..., 0)`; Windows backend data: `ecalloc` / `efree`; scratch buffers: `zend_string` (`emalloc`); no persistent allocations exist, so there is no `pemalloc(..., 1)` to pair. Backend data is freed in `RSHUTDOWN` and `RINIT` re-zeroes the state, so no pointer survives a request.

**Request state lives only in module globals** (`ZEND_BEGIN_MODULE_GLOBALS(console)`):

| Field | Set | Reset |
|---|---|---|
| `state` (`console_object`: backend, backend data, color/echo/raw/cursor state) | lazily, first API call | `php_console_rinit()` zero-fill, `RSHUTDOWN` backend shutdown |
| `initialized` | `php_console_get_instance()` | `RINIT` / `RSHUTDOWN` |
| `term_in`, `term_out` (`php_stream *`) | lazily on first terminal I/O | `RINIT` = NULL, `RSHUTDOWN` = `php_stream_close`, slot NULLed first |

- `PHP_GINIT_FUNCTION(console)` zero-fills the globals and calls `ZEND_TSRMLS_CACHE_UPDATE()` for ZTS; `PHP_RINIT_FUNCTION` updates the cache again for the request thread. `RSHUTDOWN` is registered in the module entry (it was `NULL` in the original).
- **File-scope mutable statics: none.** Remaining file-scope objects are `static const` (backend vtables, arginfo, key-name table, `console_null_backend`, the empty `KeyEvent` / capabilities fallbacks, a `const volatile` function pointer used to wipe memory) and the class entries (`console_ce_*`), written once in `MINIT` and read-only afterwards.
- **zval refcounts:** `KeyEvent` property writes copy and release their temporary; enum cases use `RETURN_OBJ_COPY`; `RETURN_STR(title)` / returned lines are freshly allocated strings owned by the caller.
- **Partially constructed objects:** a failed `KeyEvent` constructor leaves properties uninitialized, which PHP reports as an `Error` on access (tested); no custom `free_obj` exists.
- **Bailout safety:** the only code that holds a secret across a possible bailout (the password read loop) is wrapped in `zend_try`.
- **Verified under ZTS:** PHP 8.3.39 `--enable-zts --enable-debug`: 14/14 tests, no leaks, no warnings, `Console::setCursorPosition()` / `getCapabilities()` smoke test OK (the original `RINIT` SIGSEGV is gone).

## 5. Build & compiler hardening (`extension/config.m4`)

Each flag is probed with `AC_COMPILE_IFELSE` / `AC_LINK_IFELSE` (with `-Werror` so unknown options are rejected), so unsupported toolchains skip it:

```
-Wall -Wextra -Werror=implicit-function-declaration
-fstack-protector-strong -fPIC -fvisibility=hidden
-U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=2        (only when CFLAGS optimizes: -O1/-O2/-O3/-Os)
-Wl,-z,relro,-z,now                          (via CONSOLE_SHARED_LIBADD)
```

- `-D_FORTIFY_SOURCE=2` is skipped for `-O0` (a `--enable-debug` PHP) where it only produces a warning, and `-U_FORTIFY_SOURCE` first avoids a redefinition warning on toolchains that predefine it.
- Only `get_module` is exported (`nm -D modules/console.so`); `readelf -dW` shows `BIND_NOW`.
- `scripts/hardened-build.sh` adds `-Wconversion -Wsign-conversion -Wformat=2 -Wnull-dereference`, `-fstack-clash-protection`, `-fcf-protection=full`, `-fno-strict-overflow` and `-D_FORTIFY_SOURCE=3`, with `ubsan` and `valgrind` modes (see `docs/security/03-compiler-sanitizer-flags.md`).

## 6. Tests (`tests/`)

New or updated `.phpt` files (all POSIX-runnable unless marked):

| Test | Covers |
|---|---|
| `009-set-title-sanitize` | control characters stripped from OSC title |
| `010-cursor-range` | `-1`, `PHP_INT_MAX`, `2147483647`, `4294967297`, negative counts |
| `011-readline-utf8-strict` | overlong / surrogate / truncated / > U+10FFFF input (POSIX) |
| `012-size-env-validation` | invalid `COLUMNS` / `LINES` (POSIX) |
| `013-null-byte-and-empty-input` | `"foo\0bar"`, `"\0"`, `"ok\0"`; binary-safe `write()`; empty string |
| `014-empty-title-and-invalid-types` | empty title, `TypeError` for arrays, ints, floats, `null`, wrong enums (strict types) |
| `015-object-construction-failures` | bad ctor arguments, uninitialized object, double construction, (un)serialization |
| `016-readline-empty-and-eof` | empty lines and EOF (POSIX) |
| `006`, `007` | Windows-only VT / no-console behaviour |

## 7. Verification commands and results

```
# Debug build (leak detection: run-tests reports LEAK for any Zend MM leak)
export PATH=/opt/php-debug/bin:$PATH        # PHP configured with --enable-debug
cd extension && phpize && ./configure --enable-console && make -j"$(nproc)"
cp -r ../tests ./tests
NO_INTERACTION=1 REPORT_EXIT_STATUS=1 make test TESTS=tests/

# Valgrind (plain malloc so every allocation is visible)
USE_ZEND_ALLOC=0 NO_INTERACTION=1 make test TESTS="-m tests/"

# UndefinedBehaviorSanitizer
scripts/hardened-build.sh gcc ubsan

# AddressSanitizer needs an ASan-built PHP (ASan rejects dlopen(RTLD_DEEPBIND)):
#   in php-src: CC=clang CFLAGS="-fsanitize=address -fno-omit-frame-pointer -O1 -g" \
#               LDFLAGS="-fsanitize=address" ./configure --enable-debug --enable-console=shared
USE_ZEND_ALLOC=0 ASAN_OPTIONS=detect_leaks=1 make test TESTS=ext/console/tests
```

Results on the delivered tree:

| Run | Result |
|---|---|
| PHP 8.3.39 NTS `--enable-debug` | 14 passed, 0 failed, **0 leaked**, 0 compiler warnings |
| PHP 8.3.39 ZTS `--enable-debug` | 14 passed, 0 failed, **0 leaked**, 0 compiler warnings |
| Valgrind memcheck, `USE_ZEND_ALLOC=0` | 14 passed, 0 errors |
| UBSan (`-fno-sanitize-recover`) | 14 passed |
| GCC 13 / Clang 18 with `config.m4` flags | 0 warnings from project sources |
| PTY runs (debug PHP) | key events with modifiers OK; `readPassword()` does not echo; terminal restored after `disableEcho()`/`setCanonicalMode(false)` |
| Windows backend | `x86_64-w64-mingw32-gcc -fsyntax-only` clean against a PHP shim; MSVC build runs in CI |

### Residual risks

- The string returned by `readPassword()` is owned by PHP and cannot be wiped by the extension (scripts should `sodium_memzero()` it).
- If PHP's own `zend_string_init()` of the final result bails out, the scratch password buffer is wiped by the `zend_catch` handler; memory outside the extension's control (PHP's allocator free lists) is not zeroed.
- Terminal escape output is written to a dup of stdout, so it is not captured by `ob_start()`; this is unchanged behaviour.
- Windows/MSVC and macOS/FreeBSD backends were reviewed and syntax-checked but not executed here.
