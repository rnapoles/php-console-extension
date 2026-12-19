# Key Hardening Changes

## Secrets
- **`php_console_util.c`** adds `console_secure_wipe()`: `SecureZeroMemory` on Windows, `memset` called through a `volatile` function pointer elsewhere, so dead-store elimination cannot remove it.
- **Line buffer (`console_line_buf`)** replaces `smart_str` in `readLine()` / `readPassword()`. It uses libc `malloc`/`free` (returns `NULL` on failure instead of bailing out), grows by doubling with an explicit overflow check, and for passwords wipes the *old* block on each growth, the final block on release, the 4-byte encode temporary after every character, and the decoded code point.
- **Input readers** wipe the typed byte (`posix_common_read_char`, `posix_utf8_finish`) and the Win32 `INPUT_RECORD` / `KEY_EVENT_RECORD` copies right after use.
- *Edge cases:* the PHP string that `readPassword()` returns necessarily contains the password (the extension cannot wipe a value PHP owns, scripts should `sodium_memzero()` it). If `zend_string_init()` itself bails out under `memory_limit`, the temporary buffer cannot be wiped; this is the only unwiped path.

## Bounds, integers and parsing
- **Hard cap** of 1 MiB per line (`CONSOLE_LINE_MAX`); exceeding it, or an allocation failure, wipes the buffer and throws an `Exception`.
- `console_utf8_encode()` is the single UTF-8 encoder (shared by `readLine()` and `KeyEvent`); surrogates and values above U+10FFFF become U+FFFD, so output is always valid UTF-8.
- `atoi` / `sscanf("%d")` are replaced by `posix_parse_param()` (at most 5 digits, so no overflow is possible) and a strict `posix_parse_cpr()` for `ESC [ row ; col R`.
- Backend entry points clamp coordinates and counts to `0..CONSOLE_MAX_COORD` themselves (defence in depth behind the object-layer `ValueError`), so `x + 1` cannot overflow.
- Windows: `utf8_to_wide()` uses `calloc(count, size)` (overflow-checked) instead of a manual multiplication and checks the second conversion call; `win_vt_write()` refuses lengths above `MAXDWORD`.
- `~(unsigned long)` masks became `(tcflag_t) ~(...)`: no implicit narrowing.

## Output and I/O
- `posix_common_write()` / `posix_common_writef()` now return `bool`, reject `NULL` data, and `writef` never emits a truncated sequence (it drops it and reports failure). `getenv` copies treat an over-long value as unset rather than use a prefix.
- `select()` + `fd_set` replaced by `poll()`: no `FD_SETSIZE` limit.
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
- 10/10 PHPT tests (2 Windows-only skipped), UBSan run with `halt_on_error`, Valgrind memcheck over a hostile-argument script (0 errors, 0 leaks), PTY-driven key-event and terminal-restore checks.
- Windows backend: syntax and warnings checked with `x86_64-w64-mingw32-gcc` against a PHP header shim (not a full MSVC build; the Windows CI jobs build it for real).
