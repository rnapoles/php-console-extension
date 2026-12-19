# Key Hardening Changes

## Secrets
- **`php_console_util.c`** adds `console_secure_wipe()`: `SecureZeroMemory` on Windows, `memset` called through a `volatile` function pointer elsewhere, so dead-store elimination cannot remove it.
- **Line buffer** (`console_read_line_impl`) is a request-scoped `zend_string` (Zend allocator, no libc `malloc`). It grows by doubling with an explicit overflow check; for passwords the superseded copy is wiped on each growth, the scratch buffer on release, and the 4-byte encode temporary and decoded code point after every character. The read loop runs in `zend_try`, so a `memory_limit` bailout wipes the scratch buffer before the fatal error continues.
- **Input readers** wipe the typed byte (`posix_common_read_char`, `posix_utf8_finish`) and the Win32 `INPUT_RECORD` / `KEY_EVENT_RECORD` copies right after use.
- *Residual:* the PHP string `readPassword()` returns necessarily contains the password; scripts should `sodium_memzero()` it.

## Bounds, integers and parsing
- **Hard cap** of 1 MiB per line (`CONSOLE_LINE_MAX`); exceeding it, or an allocation failure, wipes the buffer and throws an `Exception`.
- `console_utf8_encode()` is the single UTF-8 encoder (shared by `readLine()` and `KeyEvent`); surrogates and values above U+10FFFF become U+FFFD, so output is always valid UTF-8.
- `atoi` / `sscanf("%d")` are replaced by `posix_parse_param()` (at most 5 digits, so no overflow is possible) and a strict `posix_parse_cpr()` for `ESC [ row ; col R`.
- Backend entry points clamp coordinates and counts to `0..CONSOLE_MAX_COORD` themselves (defence in depth behind the object-layer `ValueError`), so `x + 1` cannot overflow.
- Windows: `utf8_to_wide()` uses `safe_emalloc(count, size, 0)` (overflow-checked) and the backend data uses `ecalloc`/`efree` and checks the second conversion call; `win_vt_write()` refuses lengths above `MAXDWORD`.
- `~(unsigned long)` masks became `(tcflag_t) ~(...)`: no implicit narrowing.

## Output and I/O
- Terminal I/O uses `php_stream_read` / `php_stream_write` on dup'd `php://stdin` / `php://stdout` (request-scoped, closed in `RSHUTDOWN`); `writef` uses `vspprintf`.
- `posix_common_write()` / `posix_common_writef()` now return `bool`, reject `NULL` data, and `writef` never emits a truncated sequence (it drops it and reports failure). environment values are returned as `zend_string` (no fixed buffer, no truncation).
- `select()` + `fd_set` replaced by `poll()`: no `FD_SETSIZE` limit. `atoi`/`sscanf` replaced by bounded parsers; `strtol` by `ZEND_STRTOL`.
- Best-effort calls whose failure is acceptable (restoring the terminal at shutdown, cursor sequences) are explicitly cast to `(void)` with a comment.

## Pointers and control flow
- NULL guards: every Windows backend function returns a safe default when `wdata(obj)` is `NULL` (29 guards), POSIX raw-mode/echo helpers check `posix_common_data()`, `pecalloc()` is checked, `get_module`/`GINIT` tolerate a `NULL` globals pointer.
- `php_console_key_event_create(NULL)` and `php_console_capabilities_create(NULL)` fall back to an empty value; enum case lookups go through `CONSOLE_RETURN_CASE()` which throws instead of passing `NULL` to `RETURN_OBJ_COPY()`; `Z_TYPE` of enum backing values is verified before `Z_STRVAL` / `Z_LVAL`.
- `default:` added to `win_move_cursor()`; all other switches already had one.
- All stack structs and buffers are zero-initialized (`= {0}`), including the Win32 structs.
- `-fvisibility=hidden` is applied by `config.m4` (when supported): only `get_module` is exported; every helper is internal.
- `const`: read-only data is `static const` (`console_null_backend`, key tables, the empty `KeyEvent`/caps fallbacks).

## Verification performed
- Zero warnings from our sources with the strict flag set in `03-compiler-sanitizer-flags.md` (GCC 13, Clang 18); remaining diagnostics come from PHP's own headers.
- 14/14 PHPT tests (2 Windows-only skipped) on NTS-debug and ZTS-debug PHP (0 leaks), UBSan run with `halt_on_error`, Valgrind memcheck over a hostile-argument script (0 errors, 0 leaks), PTY-driven key-event and terminal-restore checks.
- Windows backend: syntax and warnings checked with `x86_64-w64-mingw32-gcc` against a PHP header shim (not a full MSVC build; the Windows CI jobs build it for real).
