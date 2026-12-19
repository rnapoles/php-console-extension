# Security hardening: summary of changes

Full details: [`SECURITY_HARDENING_REPORT.md`](../../SECURITY_HARDENING_REPORT.md) (repository root).

## Code
- **Zend allocators only:** libc `malloc`/`calloc`/`free` removed (password line buffer -> request-scoped `zend_string` with wipe and `zend_try`; Windows backend -> `ecalloc` / `safe_emalloc` / `efree`).
- **PHP streams:** POSIX terminal reads/writes go through `php://stdin` / `php://stdout` streams kept in `CONSOLE_G(term_in/term_out)` and closed in `RSHUTDOWN`; termios/ioctl/poll stay on the fds (no Zend equivalent).
- **Zend formatting/parsing:** `vspprintf`, `zend_string` environment copies, `ZEND_STRTOL`, `zend_snprintf`.
- **Input validation:** `setTitle()` rejects NUL bytes (`ValueError`) and strips control characters; cursor coordinates/counts are range checked; strict UTF-8; 1 MiB line cap.
- **Object safety:** `KeyEvent` constructor stops at the first readonly error; value objects are not serializable; enum lookups never pass NULL.
- **ZTS / globals:** `PHP_GINIT_FUNCTION`, request-scoped fields only in `CONSOLE_G()`, `RSHUTDOWN` registered, no mutable file-scope statics.

## Build
- `config.m4` appends probed flags: `-Wall -Wextra -Werror=implicit-function-declaration -fstack-protector-strong -fPIC -fvisibility=hidden`, `-D_FORTIFY_SOURCE=2` (optimized builds), `-Wl,-z,relro,-z,now`. Only `get_module` is exported.
- `scripts/hardened-build.sh` (strict warnings, UBSan, Valgrind with `USE_ZEND_ALLOC=0`) and a `hardening` CI job.

## Tests
- Added `013`..`016` (`.phpt`): NUL bytes, empty input, integer boundaries, wrong types, constructor failure paths, serialization, EOF. Updated `009`.
- Result: 14/14 on PHP 8.3 NTS debug and ZTS debug (0 leaks, 0 warnings), Valgrind, UBSan.


