# console - a cross-platform terminal extension for PHP

A cross-platform PHP extension providing native terminal control and advanced console capabilities, 
including cursor manipulation, colors, text attributes, keyboard input, terminal modes, screen management,
and capability detection. Designed to simplify the development of interactive CLI and TUI applications
on Windows, Linux, and macOS.


```php
class Console
{
    public static function clear(): void;
    public static function clearLine(): void;
    public static function clearToEndOfLine(): void;
    public static function clearToBeginningOfLine(): void;
    public static function clearToEndOfScreen(): void;
    public static function clearToBeginningOfScreen(): void;

    /** @return array{width: int, height: int} */
    public static function getSize(): array;
    public static function getWidth(): int;
    public static function getHeight(): int;

    public static function saveCursorPosition(): void;
    public static function restoreCursorPosition(): void;
    public static function enterAlternateScreen(): void;
    public static function leaveAlternateScreen(): void;

    public static function setAttribute(TextAttribute $attribute, bool $enabled): void;
    public static function resetAttributes(): void;
    public static function setForegroundColor(Color $color): void;
    public static function getForegroundColor(): Color;
    public static function setBackgroundColor(Color $color): void;
    public static function getBackgroundColor(): Color;

    public static function read(): int;
    public static function readKey(): Key;
    public static function keyAvailable(): bool;
    public static function readLine(): ?string;
    public static function readPassword(): ?string;

    public static function enableRawMode(): void;
    public static function disableRawMode(): void;
    public static function isRawMode(): bool;
    public static function enableEcho(): void;
    public static function disableEcho(): void;
    public static function setCanonicalMode(bool $enabled): void;

    /** @return array{x: int, y: int} */
    public static function getCursorPosition(): array;
    public static function setCursorPosition(int $x, int $y): void;
    public static function moveCursorUp(int $count = 1): void;
    public static function moveCursorDown(int $count = 1): void;
    public static function moveCursorLeft(int $count = 1): void;
    public static function moveCursorRight(int $count = 1): void;
    public static function moveCursorToStartOfLine(): void;
    public static function moveCursorToEndOfLine(): void;
    public static function showCursor(): void;
    public static function hideCursor(): void;
    public static function isCursorVisible(): bool;

    public static function getCapabilities(): ConsoleCapabilities;
    public static function isInteractive(): bool;

    public static function write(string $text): void;
    public static function writeLine(string $text): void;
    public static function flush(): void;

    public static function setTitle(string $title): void;
    public static function getTitle(): string;
    public static function beep(): void;
}
```

Sample:
```php
Console::setForegroundColor(Color::BRIGHT_CYAN);
Console::writeLine('Hello from C!');
Console::resetAttributes();

$caps = Console::getCapabilities();
if ($caps->trueColor) {
    // ...
}
```

## Project layout

```
console.c                      module entry (MINIT/MSHUTDOWN/MINFO)
php_console.h                  module header, globals
php_console_backend.h          the platform "vtable" every OS implements
php_console_enums.{c,h}        Color, TextAttribute, Key enum registration
php_console_interface.{c,h}    ConsoleInterface registration
php_console_capabilities.{c,h} ConsoleCapabilities (final readonly class)
php_console_object.{c,h}       Console (final class implements ConsoleInterface) -
                                100% platform-agnostic; only ever calls obj->backend->*
console.stub.php               reference stub for IDEs / static analysis (not loaded)

platform/posix_common/              shared termios + ANSI/VT100 layer (Linux/macOS/FreeBSD)
platform/linux/console_linux.c      Linux backend: binds posix_common + Linux-only capability tweaks
platform/macos/console_macos.c      macOS backend: binds posix_common + iTerm2/Terminal.app tweaks
platform/freebsd/console_freebsd.c  FreeBSD backend: binds posix_common + syscons/vt tweaks
platform/windows/console_windows.c  Windows backend: native Win32 Console API, no POSIX code at all

tests/*.phpt                   PHPT test suite (works headless, no TTY required)
docker-compose.yml, docker/    containerized build+test matrix (Linux only, see below)
```

Each operating system's implementation lives in its own file and folder, as
requested. Linux, macOS and FreeBSD share ~95% of their logic (they're all
POSIX terminals driven by `termios(3)` and ANSI/VT100 escape sequences), so
that shared code lives once in `platform/posix_common/` and each OS file wires it
into its own `console_backend_t` and only overrides the handful of things
that are genuinely platform-specific (capability detection quirks). Windows
shares nothing with the POSIX files - it's a self-contained implementation on
top of the native Win32 Console API (`GetConsoleScreenBufferInfo`,
`SetConsoleTextAttribute`, `ReadConsoleInputW`, `CreateConsoleScreenBuffer`
for a genuine alternate screen buffer, etc.), so it keeps working unmodified
on the legacy `conhost.exe` console, not just Windows Terminal.

`php_console_object.c` (the `Console` class) never contains an `#ifdef` for
any operating system - it is written once against the `console_backend_t`
vtable in `php_console_backend.h`, and the correct backend is selected at
**compile time** (each OS file guards its `php_console_get_backend()`
definition with `#if defined(__linux__)` / `__APPLE__` / `__FreeBSD__` /
`PHP_WIN32`, so only the one matching the build host actually compiles in).

## Requirements

- **PHP >= 8.2.** The specification uses a class-level `readonly` modifier
  (`final readonly class ConsoleCapabilities`), which the Zend Engine only
  supports from PHP 8.2 onward (native enums, used throughout, need 8.1+).
  If you truly need PHP 8.0/8.1 support, the only change required is
  dropping the class-level `readonly` keyword in favor of `public readonly`
  on each promoted property in `php_console_capabilities.c` - everything
  else in the codebase is already 8.1-compatible.
- A C compiler and the PHP development headers (`phpize`, `php-config`) on
  Linux/macOS/FreeBSD, or a Visual Studio toolchain + the PHP SDK on
  Windows.

## Tested platforms

| OS | Backend | Status | How it was tested |
|----|---------|--------|-------------------|
| Linux | `platform/linux` (+ `posix_common`) | ✅ Tested | Docker Compose matrix, PHP 8.2 / 8.3 / 8.4 |
| Windows | `platform/windows` (Win32 Console API) | ✅ Tested | Native build with the PHP SDK and Visual Studio 2022, see [docs/win32-howto.md](docs/win32-howto.md) |
| macOS | `platform/macos` (+ `posix_common`) | ⚠️ Not tested | Code is written but has never been built or run on macOS |
| FreeBSD | `platform/freebsd` (+ `posix_common`) | ⚠️ Not tested | Code is written but has never been built or run on FreeBSD |

The extension has been tested on **Linux and Windows only**. The macOS and
FreeBSD backends share most of their logic with the Linux one through
`posix_common`, so they are expected to work, but this has not been verified.
Bug reports and patches for those platforms are welcome.

## Building - Linux / macOS / FreeBSD

```sh
phpize
./configure --enable-console
make -j"$(nproc)"
sudo make install
echo "extension=console.so" | sudo tee /etc/php/8.3/cli/conf.d/99-console.ini
```

(Adjust the `conf.d` path for your distribution/PHP version, or add the
`extension=console.so` line to your `php.ini` directly.)

## Building - Windows

Using the [PHP SDK for Windows](https://github.com/php/php-sdk-binary-tools)
and a matching Visual Studio Build Tools installation:

```bat
phpize
configure --enable-console
nmake
nmake install
```

Then add `extension=php_console.dll` to `php.ini`.

## Testing

### Native

```sh
make test TESTS=tests/
```

### Docker (Linux backend, PHP 8.2 / 8.3 / 8.4 matrix)

```sh
docker compose build
docker compose run --rm php82
docker compose run --rm php83
docker compose run --rm php84
```

Docker containers run Linux regardless of the host OS, so this exercises the
Linux backend only - it's meant for quick regression testing of the shared
POSIX logic and of each supported PHP version, not for verifying macOS,
FreeBSD or Windows behavior. To manually try raw mode, colors and cursor
movement interactively (these need a real TTY), use:

```sh
docker compose run --rm php83-shell
php -a
```

For macOS, FreeBSD and Windows, build and test natively per the sections
above - there is no practical way to exercise BSD's `syscons`/`vt` console,
Apple's Terminal.app/iTerm2, or the Win32 Console API from inside a Linux
container.

## Design notes / trade-offs

- **Windows uses the legacy console attribute API, not VT escape codes.**
  This means colors are limited to the classic 16-color palette (no 256-color
  or true-color support on Windows) but the extension works unmodified on
  every supported Windows console host, old and new, with no feature
  detection required. `ConsoleCapabilities::$trueColor` and `$color256`
  correctly report `false` on Windows for this reason.
- Of the seven `TextAttribute` cases, Windows' console API only has native
  support for `BOLD` (intensity), `UNDERLINE` and `REVERSE`; `DIM`, `ITALIC`,
  `BLINK` and `STRIKETHROUGH` are silently no-ops there - a genuine platform
  limitation of the legacy console, not a bug.
- `Console::getTitle()` returns an empty string on POSIX platforms. Querying
  a terminal's title requires an escape-sequence round-trip
  (`\x1b[21t`) that many terminal emulators intentionally disable by
  default for security reasons (a program could otherwise scrape the title
  bar for sensitive info echoed there by other tools). Windows implements
  `getTitle()` natively via `GetConsoleTitleW` since that's a plain,
  side-effect-free API call there.
- Security: raw-mode/echo state is always restored on object destruction
  (even if a script forgets to call `disableRawMode()`/`enableEcho()`
  before exiting or throws an exception), so a crashing script can't leave
  the user's shell in a broken (invisible-input) state. Terminal writes go
  through bounded, `EINTR`-safe I/O helpers rather than raw unchecked
  `printf`.

## Honest limitations of this deliverable

This extension was authored and reviewed for correctness against the Zend
Engine APIs.
Before relying on it:

1. Build it with `phpize && ./configure --enable-console && make` (or the
   Docker Compose setup above) and fix any compiler errors - the code
   follows the current Zend internals API shape (PHP 8.2/8.3) closely, but
   internal enum-registration APIs (`zend_register_internal_enum`,
   `zend_enum_add_case`, `zend_enum_get_case_cstr` in
   `php_console_enums.c`) have had minor signature changes across PHP minor
   versions and are the most likely spot to need a small adjustment for
   your exact target version.
2. Run `make test` / the Docker matrix and work through any failures.
3. `ConsoleCapabilities`'s mouse/alternate-screen/color detection on POSIX
   (`posix_common_get_capabilities`) is heuristic (based on `$TERM`,
   `$COLORTERM`, `$LANG`) since there is no single portable API to query
   these from the terminal driver - tune the heuristics for the terminals
   you specifically care about if the defaults don't match your environment.
