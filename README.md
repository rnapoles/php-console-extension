# php-console

**A native terminal API for PHP.** Colors, cursor control, raw keyboard input and terminal info, in one static class that works the same way on Linux and Windows (and, untested, macOS and FreeBSD).

If you have used `System.Console` in C#, the API will feel familiar:

```php
<?php

Console::setForegroundColor(Color::BRIGHT_CYAN);
Console::writeLine('Hello from C!');
Console::resetAttributes();

if (Console::getCapabilities()->trueColor) {
    Console::writeLine('This terminal supports 24-bit color.');
}
```

## Features

- **Colors and text attributes**: 16 colors for foreground and background; bold, dim, italic, underline, blink, reverse and strikethrough.
- **Cursor control**: move, save/restore, show/hide, and read or set the position.
- **Screen control**: clear the screen or a line (in any direction), alternate screen buffer.
- **Keyboard input**: raw mode, no-echo and canonical modes, `readKey()` returning a `Key` enum (arrows, function keys, Home/End, and so on), password input.
- **Capability detection**: ask the terminal whether it supports color, 256 colors, true color, Unicode, mouse, alternate screen and more.
- **Terminal metadata**: width, height, title, bell and "is this an interactive terminal?".
- **Safe by default**: the terminal state is restored when the script ends, even after an uncaught exception, so a crash won't leave your shell with invisible input.

## Tested platforms

| OS | Backend | Status | How it was tested |
|----|---------|--------|-------------------|
| Linux | `platform/linux` (+ `posix_common`) | ✅ Tested | Docker Compose matrix, PHP 8.2 / 8.3 / 8.4 |
| Windows | `platform/windows` (Win32 Console API) | ✅ Tested | Native build with the PHP SDK and Visual Studio 2022, see [docs/win32-howto.md](docs/win32-howto.md) |
| macOS | `platform/macos` (+ `posix_common`) | ⚠️ Not tested | Code is written but has never been built or run on macOS |
| FreeBSD | `platform/freebsd` (+ `posix_common`) | ⚠️ Not tested | Code is written but has never been built or run on FreeBSD |

The macOS and FreeBSD backends share most of their logic with the Linux one, so they are expected to work, but this has not been verified. Bug reports and patches for those platforms are welcome.

A GitHub Actions workflow ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)) builds and tests the extension on Linux, Windows, macOS and FreeBSD for PHP 8.2 / 8.3 / 8.4. The macOS and FreeBSD jobs are marked experimental (they don't fail the build) until they pass consistently.

## Requirements

- **PHP 8.2 or newer.** The extension uses a class-level `readonly` class (`ConsoleCapabilities`), which the engine supports from 8.2.
- A C compiler and the PHP development tools (`phpize`, `php-config`) on Linux, macOS and FreeBSD.
- On Windows: Visual Studio Build Tools and the PHP SDK.

## Installation

### With PIE (recommended)

```sh
pie install rnapoles/php-console
```

See [docs/pie-installer.md](docs/pie-installer.md) for details, including Windows and PECL.

### Linux / macOS / FreeBSD (manual build)

```sh
cd extension
phpize
./configure --enable-console
make -j"$(nproc)"
sudo make install
echo "extension=console.so" | sudo tee /etc/php/8.3/cli/conf.d/99-console.ini
```

Adjust the `conf.d` path for your distribution and PHP version, or add `extension=console.so` to your `php.ini` directly. Verify with `php -m | grep console`.

### Windows

Follow the step-by-step guide in [docs/win32-howto.md](docs/win32-howto.md). In short:

```bat
cd extension
phpize
configure --enable-console=shared
nmake
```

Then copy `php_console.dll` to your PHP `ext` folder and add `extension=php_console.dll` to `php.ini`.

## Usage

### Reading keys

```php
<?php

Console::enableRawMode();
Console::hideCursor();

try {
    Console::writeLine('Press arrow keys, or ESC to quit.');

    while (($key = Console::readKey()) !== Key::ESCAPE) {
        Console::writeLine('You pressed: ' . $key->name);
    }
} finally {
    Console::showCursor();
    Console::disableRawMode();
}
```

### Key events with modifiers

```php
<?php

Console::enableRawMode();

$event = Console::readEvent();

if ($event->ctrl && $event->char === 'c') {
    // Ctrl+C
} elseif ($event->key === Key::LEFT && $event->shift) {
    // Shift+Left
} elseif ($event->char !== null) {
    echo 'Typed: ', $event->char;
}
```

### Positioning and colors

```php
<?php

Console::clear();
Console::setCursorPosition(10, 5);

Console::setAttribute(TextAttribute::BOLD, true);
Console::setForegroundColor(Color::BRIGHT_YELLOW);
Console::setBackgroundColor(Color::BLUE);
Console::write(' Hello ');
Console::resetAttributes();
```

More examples are in the [`samples/`](samples/) folder (`interactive_demo.php`, `console_shortcut_app.php`, and others). They need a real terminal.

## API overview

Everything is exposed as static methods on the final class `Console`, which implements `ConsoleInterface`. An IDE stub with full signatures is available in [`extension/console.stub.php`](extension/console.stub.php).

| Area | Methods |
|------|---------|
| Output | `write`, `writeLine`, `flush`, `beep` |
| Colors and attributes | `setForegroundColor`, `getForegroundColor`, `setBackgroundColor`, `getBackgroundColor`, `setAttribute`, `resetAttributes` |
| Cursor | `getCursorPosition`, `setCursorPosition`, `moveCursorUp/Down/Left/Right`, `moveCursorToStartOfLine`, `moveCursorToEndOfLine`, `saveCursorPosition`, `restoreCursorPosition`, `showCursor`, `hideCursor`, `isCursorVisible` |
| Clearing | `clear`, `clearLine`, `clearToEndOfLine`, `clearToBeginningOfLine`, `clearToEndOfScreen`, `clearToBeginningOfScreen` |
| Screen | `getSize`, `getWidth`, `getHeight`, `enterAlternateScreen`, `leaveAlternateScreen`, `setTitle`, `getTitle` |
| Input | `read`, `readKey`, `readEvent`, `keyAvailable`, `readLine`, `readPassword` |
| Input modes | `enableRawMode`, `disableRawMode`, `isRawMode`, `enableEcho`, `disableEcho`, `setCanonicalMode` |
| Capabilities | `getCapabilities`, `isInteractive` |

Supporting types:

- `Color`: int-backed enum with 16 colors plus `DEFAULT`.
- `TextAttribute`: string-backed enum (`BOLD`, `DIM`, `ITALIC`, `UNDERLINE`, `BLINK`, `REVERSE`, `STRIKETHROUGH`).
- `Key`: enum of special keys (`ENTER`, `ESCAPE`, `TAB`, arrows, `F1` to `F12`, and so on).
- `KeyEvent`: final readonly class returned by `readEvent()` with `?Key $key` (null for printable characters), `?string $char`, and `bool $ctrl`, `$alt`, `$shift`. On POSIX terminals `shift` is inferred for uppercase letters and for special keys; on Windows it reflects the real Shift state.
- `ConsoleCapabilities`: final readonly class with boolean properties `color`, `color256`, `trueColor`, `unicode`, `mouse`, `alternateScreen`, `cursor`, `textAttributes`, `rawMode`.

## Running the tests

The PHPT suite runs without a TTY.

### Native

```sh
cd extension
make test TESTS=../tests/
```

### Docker (Linux, PHP 8.2 / 8.3 / 8.4)

```sh
docker compose build
docker compose run --rm php82
docker compose run --rm php83
docker compose run --rm php84
```

Containers always run Linux, so this checks the Linux backend and each supported PHP version only. To try raw mode, colors and cursor movement interactively (this needs a real TTY):

```sh
docker compose run --rm php-shell
php -a
```

The extension is already installed and enabled inside the image, and the test suite can be run from the shell with `php run-tests.php tests/`.

## Project layout

```
.
├── extension/                 C sources (run phpize here)
│   ├── console.c              module entry (MINIT / MSHUTDOWN / MINFO)
│   ├── php_console_object.c   the Console class, platform-agnostic
│   ├── php_console_enums.c    Color, TextAttribute, Key
│   ├── php_console_interface.c
│   ├── php_console_capabilities.c
│   ├── php_console_backend.h  the "vtable" every OS implements
│   ├── console.stub.php       IDE stub (not loaded at runtime)
│   ├── config.m4              build config for Linux / macOS / FreeBSD
│   ├── config.w32             build config for Windows
│   └── platform/
│       ├── posix_common/      shared termios + ANSI/VT100 layer
│       ├── linux/
│       ├── macos/
│       ├── freebsd/
│       └── windows/           Win32 Console API, no POSIX code
├── tests/                     PHPT tests (no TTY needed)
├── samples/                   interactive demos
├── docs/
│   ├── win32-howto.md         Windows build guide
│   └── pie-installer.md       PIE and PECL install guide
├── composer.json              PIE package definition
├── package.xml                PECL package definition
├── scripts/build-pecl.sh      builds the PECL tarball
├── docker/Dockerfile
└── docker-compose.yml         PHP 8.2 / 8.3 / 8.4 test matrix + shell
```

## How it works

`Console` never contains an `#ifdef` for an operating system. It is written once against the `console_backend_t` table in `php_console_backend.h`, and the matching backend is chosen at compile time (each platform file guards its `php_console_get_backend()` with `__linux__`, `__APPLE__`, `__FreeBSD__` or `PHP_WIN32`).

Linux, macOS and FreeBSD are all POSIX terminals driven by `termios(3)` and ANSI/VT100 escape sequences, so that shared code lives once in `platform/posix_common/` and each OS file only adds its own capability tweaks. Windows shares nothing with them: it talks directly to the Win32 Console API, so it also works on the legacy `conhost.exe`, not only on Windows Terminal.

## Security

The C sources were audited and hardened ([docs/SECURITY_HARDENING_REPORT.md](docs/SECURITY_HARDENING_REPORT.md)); findings and fixes are documented in [docs/SECURITY-AUDIT.md](docs/SECURITY-AUDIT.md), with the C hardening pass in [docs/security/](docs/security/) (risk summary, key changes, compiler and sanitizer flags). Passwords read with `readPassword()` are wiped from every internal buffer, lines are capped at 1 MiB, and only `get_module` is exported from the shared object. `Console::setTitle()` strips control characters, cursor coordinates are range checked (`0..32767`), and `readLine()` / `readPassword()` decode UTF-8 strictly.

## Known limitations

- **Windows VT mode**: on Windows 10 (1511 and later) the backend enables `ENABLE_VIRTUAL_TERMINAL_PROCESSING` and uses ANSI escape sequences, giving all seven text attributes and `color256` / `trueColor` capability reporting. On older systems, or when `PHP_CONSOLE_NO_VT=1` is set, it falls back to the legacy Console API: 16 colors only, and only `BOLD`, `UNDERLINE` and `REVERSE` attributes (the others are silently ignored).
- **`getTitle()` on POSIX** always returns an empty string. Reading the title needs an escape-sequence round trip that many terminals disable for security reasons. Windows implements it natively.
- **Capability detection on POSIX** is heuristic (based on `$TERM`, `$COLORTERM` and `$LANG`), because there is no portable way to ask a terminal. Tune `posix_common_get_capabilities` if the defaults don't match your terminal.
- **macOS and FreeBSD** have not been tested (see [Tested platforms](#tested-platforms)).
- **Internal enum API**: `php_console_enums.c` uses `zend_register_internal_enum`, `zend_enum_add_case` and `zend_enum_get_case_cstr`, whose signatures have changed slightly between PHP minor versions. If you target a PHP version other than 8.2 to 8.4, this is the first place to look if the build fails.
