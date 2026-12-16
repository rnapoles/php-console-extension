<?php

/**
 * @generated-by-hand -- reference stub for IDEs/static analysis.
 * The actual classes are registered natively in C; this file is not
 * loaded at runtime and is not required to use the extension.
 */

enum Color: int
{
    case DEFAULT = -1;
    case BLACK = 0;
    case RED = 1;
    case GREEN = 2;
    case YELLOW = 3;
    case BLUE = 4;
    case MAGENTA = 5;
    case CYAN = 6;
    case WHITE = 7;
    case BRIGHT_BLACK = 8;
    case BRIGHT_RED = 9;
    case BRIGHT_GREEN = 10;
    case BRIGHT_YELLOW = 11;
    case BRIGHT_BLUE = 12;
    case BRIGHT_MAGENTA = 13;
    case BRIGHT_CYAN = 14;
    case BRIGHT_WHITE = 15;
}

enum TextAttribute: string
{
    case BOLD = 'bold';
    case DIM = 'dim';
    case ITALIC = 'italic';
    case UNDERLINE = 'underline';
    case BLINK = 'blink';
    case REVERSE = 'reverse';
    case STRIKETHROUGH = 'strikethrough';
}

enum Key
{
    case UNKNOWN;
    case ENTER;
    case ESCAPE;
    case TAB;
    case BACKSPACE;
    case DELETE;
    case INSERT;
    case HOME;
    case END;
    case PAGE_UP;
    case PAGE_DOWN;
    case UP;
    case DOWN;
    case LEFT;
    case RIGHT;
    case F1;
    case F2;
    case F3;
    case F4;
    case F5;
    case F6;
    case F7;
    case F8;
    case F9;
    case F10;
    case F11;
    case F12;
}

final readonly class ConsoleCapabilities
{
    public function __construct(
        public bool $color = false,
        public bool $color256 = false,
        public bool $trueColor = false,
        public bool $unicode = false,
        public bool $mouse = false,
        public bool $alternateScreen = false,
        public bool $cursor = false,
        public bool $textAttributes = false,
        public bool $rawMode = false,
    ) {}
}

/**
 * A decoded keyboard event returned by Console::readEvent().
 *
 * $key is the special key (arrows, Enter, F1..F12, ...), null for a printable
 * character (see $char) and Key::UNKNOWN for an unrecognized key.
 * On POSIX, $shift is only reported for special keys and inferred for
 * uppercase ASCII letters; on Windows it reflects the Shift key state.
 */
final readonly class KeyEvent
{
    public function __construct(
        public ?Key $key = null,
        public ?string $char = null,
        public bool $ctrl = false,
        public bool $alt = false,
        public bool $shift = false,
    ) {}
}

interface ConsoleInterface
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
    public static function readEvent(): KeyEvent;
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

/**
 * Concrete, platform-detected static class Console (like C# System.Console).
 * Call methods statically: `Console::writeLine("Hello");`.
 * Cannot be instantiated (`new Console()` is disallowed).
 */
final class Console implements ConsoleInterface
{
}
