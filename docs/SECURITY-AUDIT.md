# Security audit: `console` extension

Scope: every C source in `extension/` (module glue, `Console`, `KeyEvent`, `ConsoleCapabilities`, enums, POSIX backend, Windows backend). Method: manual trace from each userland entry point (`ZEND_PARSE_PARAMETERS_*`, environment variables, terminal input) to the C sink, then dynamic confirmation where possible (PHPT, PTY-driven runs, UBSan build with hostile arguments).

Result: **0 critical, 0 high, 4 medium, 8 low** confirmed findings, all fixed in this revision. There are no memory-corruption or code-execution bugs in the audited code; the medium findings are terminal-injection, input-canonicalization, integer-handling and fail-open issues.

Limits of this audit: only the Linux backend was compiled and executed (PHP 8.3 NTS). The Windows backend and ZTS builds were reviewed by reading and are covered by the Windows/ZTS CI jobs; see *Unverified leads*.

---

## Confirmed findings (all fixed)

### M-1 (Medium) Terminal escape-sequence injection through `Console::setTitle()`

- **Trace:** `Console::setTitle(string $title)` -> `Z_PARAM_STR(title)` -> `obj->backend->set_title(obj, ZSTR_VAL(title))` (`php_console_object.c`) -> `posix_common_set_title()` writes `ESC ] 0 ; <title> BEL` with `strlen(title)` (`posix_common.c`).
- **Problem:** the title was written unfiltered inside an OSC sequence. A BEL (`\x07`) or ESC (`\x1b`) in the title ends the OSC early, and everything after it is interpreted by the terminal as commands (clear screen, cursor moves, OSC 52 clipboard write, window reports that terminals echo back into stdin). Any application that puts attacker-influenced text in the title (file names, hostnames, git branches, chat messages) is affected. `ZSTR_LEN()` was also ignored, so an embedded NUL silently truncated the title.
- **Repro (non-destructive):** `php -d extension=console.so -r 'Console::setTitle("x\x07\x1b[2Jpwned");'` in a terminal clears the screen.
- **Fix:** `console_sanitize_title()` removes C0 controls, DEL and UTF-8 encoded C1 controls (`C2 80`..`C2 9F`) and caps the title at 4096 bytes without splitting a multibyte character. Test: `tests/009-set-title-sanitize.phpt`.

### M-2 (Medium) Lenient UTF-8 decoder: overlong forms accepted, invalid code points re-emitted, bytes swallowed

- **Trace:** terminal/stdin bytes -> `posix_common_read_char()` -> `posix_utf8_finish()` -> `Console::read()` / `readEvent()` / `console_read_line_impl()` re-encoder -> PHP string.
- **Problem:** the decoder accepted `C0`/`C1` leads (overlong), surrogates (`ED A0 80`), values above U+10FFFF (`F4 90 80 80`, `F5..F7`), returned an invalid lead byte as a Latin-1 code point, and consumed the byte that interrupted a truncated sequence. `readLine()` therefore turned `C0 AF` into `/` (and `C0 AE` into `.`), so a validator that inspects raw bytes upstream of PHP (proxy, WAF, log filter) and PHP's view of the input differ, and the returned string could be invalid UTF-8.
- **Fix:** strict decoder: overlong, surrogate, out-of-range, stray-continuation and truncated sequences produce U+FFFD, and the interrupting byte is pushed back (`posix_backend_data.pushback`) instead of being lost. `console_read_line_impl()` additionally refuses to emit surrogates/out-of-range values. Windows `read_char` now joins UTF-16 surrogate pairs (it used to emit lone surrogates, i.e. CESU-8). Test: `tests/011-readline-utf8-strict.phpt`.

### M-3 (Medium) Integer truncation and signed overflow in cursor APIs

- **Trace:** `setCursorPosition(int $x, int $y)` and `moveCursor*(int $count)` -> `Z_PARAM_LONG` (`zend_long`) -> `(int) x` cast -> `posix_common_set_cursor_position()` computes `x + 1` / `y + 1` and formats with `%d`; Windows casts to `SHORT`.
- **Problem:** `(int)` silently truncated 64-bit values (`4294967297` became `1`); `2147483647` reached `x + 1` (signed overflow, undefined behaviour); negative values produced malformed sequences; on Windows the `SHORT` cast and `c.X + count` wrapped negative and clamped to 0 instead of the right edge.
- **Repro:** `Console::setCursorPosition(2147483647, 0);` (UBSan: signed integer overflow); `Console::moveCursorRight(4294967297);` moves by 1.
- **Fix:** userland values are range checked in the object layer (`0..32767`, `ValueError` otherwise); Windows backend now clamps in `int` arithmetic to the buffer size. Test: `tests/010-cursor-range.phpt`.

### M-4 (Medium) `readPassword()` fails open and clobbers echo state

- **Trace:** `Console::readPassword()` -> `console_read_line_impl(obj, true)`.
- **Problem:** the return value of `disable_echo()` was ignored. If the terminal refused the change (`tcsetattr` failure on an interactive tty), the password was read with echo on and displayed. Afterwards `enable_echo()` was called unconditionally, which re-enabled echo for scripts that had disabled it themselves, and turned echo on while raw mode was active.
- **Fix:** if echo cannot be disabled on an interactive terminal an `Exception` is thrown and nothing is read; echo is restored only if it was on before and raw mode is not active. (Failure on a non-tty stdin is still allowed, there is nothing to echo.)

### L-1 (Low) NULL dereference if the backend fails to initialize or does not exist

- **Trace:** `php_console_get_instance()` ran `backend->init()` once; on failure it left `backend_data == NULL` and set `initialized = true`, so every later call dereferenced NULL. Windows `win_init()` used an unchecked `calloc`; `php_console_get_backend()` could return NULL on an unsupported platform and `obj->backend->clear` would crash.
- **Fix:** a `console_null_backend` (all handlers NULL) is installed in both cases, so methods throw the existing "not supported" exception instead of crashing; `win_init()` checks the allocation.

### L-2 (Low) Terminal left with echo off / canonical off after script exit

- **Trace:** `posix_common_shutdown()` restored termios only when `raw_mode_active`. `disableEcho()` / `setCanonicalMode(false)` change `c_lflag` through `posix_set_lflag()` without setting that flag, so a script ending (or dying with a fatal error) after those calls left the user's shell with no echo.
- **Fix:** shutdown restores the saved termios if raw mode, echo or canonical mode were changed (verified on a PTY: `stty` reports `echo icanon` after the script exits, and the cursor is shown again).

### L-3 (Low) Unvalidated `COLUMNS` / `LINES`

- **Trace:** `getenv("COLUMNS")` -> `atoi()` -> `Console::getWidth()` / `getSize()` (when `TIOCGWINSZ` fails, e.g. stdout is a pipe).
- **Problem:** `0`, negative and huge values were returned as the terminal size; callers dividing by the width or allocating line buffers from it misbehaved.
- **Repro:** `COLUMNS=-5 LINES=0 php -r 'var_dump(Console::getWidth());'` printed `int(-5)`.
- **Fix:** values are parsed with `strtol`, must be 1..32767, otherwise the 80x24 default is used. Also applies when `ws_row == 0`. Test: `tests/012-size-env-validation.phpt`.

### L-4 (Low) Escape sequences dropped on non-blocking stdout

- **Trace:** `posix_common_write()` stopped at the first `write()` returning `-1` with `EAGAIN`, truncating an escape sequence in the middle and corrupting terminal state.
- **Fix:** bounded `poll(POLLOUT)` and retry.

### L-5 (Low, Windows) Uninitialized heap memory could be returned by `getTitle()`

- **Trace:** `win_get_title()` -> `wide_to_utf8()`: the second `WideCharToMultiByte()` return value was not checked, so a failure returned a `zend_string` of uninitialized memory to PHP. Also `GetConsoleTitleW()` was given a non-zeroed buffer of exactly its size, so a truncated title might not be NUL-terminated before `-1`-length conversion.
- **Fix:** zero-filled buffer with a reserved terminator, return value checked, string freed on failure.

### L-6 (Low, Windows) Console input mode restored when it was never read

- `win_shutdown()` / `win_disable_raw_mode()` called `SetConsoleMode(h_in, orig_in_mode)` even when `GetConsoleMode()` had failed (`orig_in_mode == 0`). Now guarded by `in_mode_valid`.

### L-7 (Low, ZTS) `getenv()` read without the TSRM environment lock

- `TERM`, `COLORTERM`, `LANG`, `CI`, `TERM_PROGRAM`, `COLUMNS`, `LINES` were read with plain `getenv()` while another thread may call `putenv()`. Values are now copied through `posix_common_getenv()` under `tsrm_env_lock()` (PHP 8.1+, ZTS builds only). See *Unverified leads*.

### L-8 (Low, hardening) Crafted object state through `unserialize()`

- `KeyEvent` and `ConsoleCapabilities` are value objects created by the extension. They are now `ZEND_ACC_NOT_SERIALIZABLE`, so `unserialize()` cannot build instances with arbitrary property values (for example a `KeyEvent::$key` holding a non-`Key` object, because the property type is `?object`).

---

## Unverified leads

| # | Lead | What is needed to confirm |
|---|------|---------------------------|
| U-1 | ZTS: concurrent `putenv()` from another thread vs `getenv()` in the backend (L-7 mitigates it). | A ZTS build under a threaded SAPI (embed/apache2handler) and a stress test; mitigation compiled only when `ZTS && PHP_VERSION_ID >= 80100`. |
| U-2 | Windows changes (M-2, M-3, L-5, L-6, `win_read_char`, `win_move_cursor`) were not compiled locally. | MSVC build: the `windows` jobs in `.github/workflows/ci.yml`. Behaviour needs `tests/manual/04_windows_vt_mode.php` in a real console. |
| U-3 | Escape sequences are written straight to fd 1 (and `WriteConsole`), bypassing PHP output buffering. With `ob_start()` active, text is buffered but colours/cursor moves are immediate, so the display can be out of order. Not a security issue; changing it would also change what `ob_get_clean()` captures. | Design decision. |
| U-4 | Raw mode disables `ISIG`, so Ctrl+C does not deliver SIGINT while raw mode is active (script cannot be interrupted if it stops reading). Documented behaviour of raw mode. | None. |
| U-5 | `readLine()` has no line-length cap; it is bounded by `memory_limit` and ends with a normal fatal error, not a crash. | None; add a cap if a hostile stdin is expected. |
| U-6 | `getCursorPosition()` reads the terminal reply from stdin and can swallow pending type-ahead; a timeout returns `[0, 0]`. | Functional limitation of the DSR protocol. |

---

## Areas reviewed with no finding

- **Parameter parsing:** every method uses `ZEND_PARSE_PARAMETERS_START/NONE`; object parameters use `Z_PARAM_OBJECT_OF_CLASS` (`TextAttribute`, `Color`) or `Z_PARAM_OBJ_OF_CLASS_OR_NULL` (`Key`), so a wrong type cannot reach the enum accessors. `Z_PARAM_STR` coercion may call a userland `__toString()`; no function keeps a pointer into a `zval` across that call, and the `console_object` lives in module globals that cannot be freed during a request, so there is no re-entrancy or use-after-free path.
- **NUL bytes in strings:** `write()` / `writeLine()` use `PHPWRITE(ZSTR_VAL, ZSTR_LEN)` (binary safe). `setTitle()` was the only C-string sink (M-1).
- **Allocator pairing:** POSIX backend data is `pecalloc(..., 0)` / `pefree(..., 0)`; Windows backend data and title buffers are `calloc`/`malloc` + `free`; strings returned to PHP are `zend_string_alloc(..., 0)` or `smart_str`. No mixing found. The backend data is released in `RSHUTDOWN` and `RINIT` re-zeroes the state.
- **Reference counting:** enum cases are returned with `RETURN_OBJ_COPY`; `KeyEvent`/`ConsoleCapabilities` property assignment copies and releases its temporary `zval`; `readLine()` returns the `smart_str` string it owns.
- **Buffers:** all escape sequences are formatted with `vsnprintf`/`_snprintf` into fixed buffers with literal format strings and `int` arguments; the CSI parser uses a zero-initialised 8-byte buffer filled to at most 7 bytes; the cursor-report buffer is 32 bytes with a bounded loop; no `strcpy`/`strcat`/`sprintf`/`gets`.
- **Global state:** no mutable file-scope statics (only `static const` tables); module globals use `ZEND_BEGIN_MODULE_GLOBALS`, `PHP_GINIT` and `ZEND_TSRMLS_CACHE_UPDATE()`.
- **Streams, filesystem, serialization, INI:** the extension opens no files, sockets or `php_stream`s (nothing for `open_basedir` to check), registers no `unserialize` hooks (only the not-serializable flags above) and declares no INI directives, so there is no setting an unprivileged script could override.

## Regression tests added

`009-set-title-sanitize`, `010-cursor-range`, `011-readline-utf8-strict`, `012-size-env-validation` (PHPT, POSIX), plus the existing Windows-only `006`/`007`.
