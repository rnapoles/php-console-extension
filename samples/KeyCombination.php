<?php

declare(strict_types=1);

/**
 * KeyCombination - Human-friendly Key Combination Parser, Matcher & Code Generator.
 *
 * Allows defining, parsing, and matching key combinations such as:
 *   - "Ctrl+D" -> 4 (ASCII code)
 *   - "Ctrl+C" -> 3 (ASCII code)
 *   - "Ctrl+Shift+K" -> ANSI sequence / modifier mask / ASCII code
 *   - "Alt+Left" -> "\x1b[1;3D"
 *   - "Ctrl+Up" -> "\x1b[1;5A"
 *   - "Shift+F5" -> "\x1b[15;2~"
 *   - "Enter", "Tab", "Escape", "Backspace", "Space"
 *
 * Example usage:
 *   $code = KeyCombination::getCode("Ctrl+D"); // 4
 *   $combo = KeyCombination::parse("CTRL+SHIFT+K");
 *   if ($combo->matches($rawBytesOrCode)) { ... }
 */
class KeyCombination
{
    /** Modifier bitmasks */
    public const MOD_NONE  = 0;
    public const MOD_SHIFT = 1 << 0;
    public const MOD_ALT   = 1 << 1;
    public const MOD_CTRL  = 1 << 2;
    public const MOD_META  = 1 << 3;

    private string $originalString;
    private string $normalizedString;
    private string $baseKey;
    private int $modifiers;
    private ?int $asciiCode;
    private ?string $escapeSequence;

    public function __construct(string $combination)
    {
        $this->originalString = $combination;
        $this->parseCombination($combination);
    }

    /**
     * Parse a human string into a KeyCombination object.
     */
    public static function parse(string $combination): self
    {
        return new self($combination);
    }

    /**
     * Get the single byte integer code for simple Ctrl/ASCII combinations.
     * E.g. "Ctrl+D" -> 4, "Ctrl+C" -> 3, "Enter" -> 13, "Tab" -> 9, "Esc" -> 27.
     */
    public static function getCode(string $combination): ?int
    {
        return (new self($combination))->getAsciiCode();
    }

    /**
     * Get the ANSI terminal escape sequence string.
     * E.g. "Ctrl+Up" -> "\x1b[1;5A", "Alt+Left" -> "\x1b[1;3D".
     */
    public static function getSequence(string $combination): ?string
    {
        return (new self($combination))->getEscapeSequence();
    }

    /**
     * Check if a given raw character code or escape sequence matches a combination.
     *
     * @param int|string $input Integer byte code from $console->read() or string sequence
     * @param string $combination E.g. "Ctrl+D", "Ctrl+Shift+K", "Up", "Ctrl+C"
     */
    public static function matches(int|string $input, string $combination): bool
    {
        return (new self($combination))->matchesInput($input);
    }

    /**
     * Returns the integer ASCII / control code, or null if it requires an escape sequence.
     */
    public function getAsciiCode(): ?int
    {
        return $this->asciiCode;
    }

    /**
     * Returns the ANSI escape sequence string (e.g. "\x1b[1;5A"), or null for single-byte keys.
     */
    public function getEscapeSequence(): ?string
    {
        return $this->escapeSequence;
    }

    public function getBaseKey(): string
    {
        return $this->baseKey;
    }

    public function getModifiers(): int
    {
        return $this->modifiers;
    }

    public function hasCtrl(): bool
    {
        return ($this->modifiers & self::MOD_CTRL) !== 0;
    }

    public function hasShift(): bool
    {
        return ($this->modifiers & self::MOD_SHIFT) !== 0;
    }

    public function hasAlt(): bool
    {
        return ($this->modifiers & self::MOD_ALT) !== 0;
    }

    public function hasMeta(): bool
    {
        return ($this->modifiers & self::MOD_META) !== 0;
    }

    public function getNormalizedString(): string
    {
        return $this->normalizedString;
    }

    /**
     * Match against an incoming integer byte code or escape sequence string.
     */
    public function matchesInput(int|string $input): bool
    {
        if (is_int($input)) {
            return $this->asciiCode !== null && $this->asciiCode === $input;
        }

        // String input matching
        if ($this->escapeSequence !== null && $this->escapeSequence === $input) {
            return true;
        }

        if (strlen($input) === 1 && $this->asciiCode !== null) {
            return ord($input) === $this->asciiCode;
        }

        // CSI u sequence (Kitty / modern extended terminal keyboard protocol)
        // e.g. "\x1b[75;6u" for Ctrl+Shift+K (ASCII 75 = 'K', modifier 6 = 1 + Ctrl(4) + Shift(1))
        $modNumber = 1;
        if ($this->hasShift()) $modNumber += 1;
        if ($this->hasAlt())   $modNumber += 2;
        if ($this->hasCtrl())  $modNumber += 4;
        if ($this->hasMeta())  $modNumber += 8;

        if (strlen($this->baseKey) === 1) {
            $charOrd = ord(strtoupper($this->baseKey));
            $expectedCsiU1 = sprintf("\x1b[%d;%du", $charOrd, $modNumber);
            $expectedCsiU2 = sprintf("\x1b[%d;%du", ord(strtolower($this->baseKey)), $modNumber);
            if ($input === $expectedCsiU1 || $input === $expectedCsiU2) {
                return true;
            }
        }

        return false;
    }

    /**
     * Parse human-readable combination string.
     */
    private function parseCombination(string $combination): void
    {
        $parts = preg_split('/[\+\-]/', trim($combination));
        if ($parts === false || empty($parts)) {
            throw new InvalidArgumentException("Invalid key combination: '$combination'");
        }

        $modifiers = self::MOD_NONE;
        $keyPart = '';

        foreach ($parts as $part) {
            $p = strtoupper(trim($part));
            switch ($p) {
                case 'CTRL':
                case 'CONTROL':
                    $modifiers |= self::MOD_CTRL;
                    break;
                case 'SHIFT':
                    $modifiers |= self::MOD_SHIFT;
                    break;
                case 'ALT':
                case 'OPT':
                case 'OPTION':
                    $modifiers |= self::MOD_ALT;
                    break;
                case 'META':
                case 'CMD':
                case 'COMMAND':
                case 'SUPER':
                case 'WIN':
                case 'WINDOWS':
                    $modifiers |= self::MOD_META;
                    break;
                default:
                    if ($keyPart !== '') {
                        throw new InvalidArgumentException("Multiple base keys specified in '$combination'");
                    }
                    $keyPart = trim($part);
                    break;
            }
        }

        if ($keyPart === '') {
            throw new InvalidArgumentException("No base key specified in '$combination'");
        }

        $this->modifiers = $modifiers;
        $this->baseKey = strtoupper($keyPart);

        // Build normalized string
        $norm = [];
        if ($this->hasCtrl())  $norm[] = 'Ctrl';
        if ($this->hasAlt())   $norm[] = 'Alt';
        if ($this->hasShift()) $norm[] = 'Shift';
        if ($this->hasMeta())  $norm[] = 'Meta';
        $norm[] = ucfirst(strtolower($this->baseKey));
        $this->normalizedString = implode('+', $norm);

        $this->resolveCodes();
    }

    /**
     * Compute the ASCII code and terminal escape sequence.
     */
    private function resolveCodes(): void
    {
        $key = $this->baseKey;
        $hasCtrl = $this->hasCtrl();
        $hasShift = $this->hasShift();
        $hasAlt = $this->hasAlt();
        $hasMeta = $this->hasMeta();

        // 1. Single-letter Ctrl key combinations (Ctrl+A = 1 ... Ctrl+Z = 26)
        if (strlen($key) === 1 && ctype_alpha($key)) {
            $char = strtoupper($key);
            $code = ord($char) - ord('A') + 1;

            if ($hasCtrl && !$hasAlt && !$hasMeta && !$hasShift) {
                // Standard single-byte ASCII control character
                $this->asciiCode = $code;
                $this->escapeSequence = null;
                return;
            }

            if ($hasCtrl && $hasShift && !$hasAlt && !$hasMeta) {
                // Ctrl+Shift+Letter (In raw TTY, traditionally sends standard Ctrl code or modern CSI u sequence)
                $this->asciiCode = $code;
                // Modern terminal sequence: \x1b[<char-ascii>;6u
                $this->escapeSequence = sprintf("\x1b[%d;6u", ord($char));
                return;
            }

            if ($hasAlt && !$hasCtrl && !$hasShift && !$hasMeta) {
                // Alt+Letter sends ESC + letter
                $this->asciiCode = null;
                $this->escapeSequence = "\x1b" . strtolower($char);
                return;
            }

            if (!$hasCtrl && !$hasAlt && !$hasMeta) {
                $this->asciiCode = $hasShift ? ord($char) : ord(strtolower($char));
                $this->escapeSequence = null;
                return;
            }
        }

        // 2. Special single keys (Enter, Tab, Esc, Backspace, Space)
        $specialMap = [
            'ENTER'     => 13,
            'RETURN'    => 13,
            'TAB'       => 9,
            'ESC'       => 27,
            'ESCAPE'    => 27,
            'BACKSPACE' => 127,
            'BS'        => 8,
            'SPACE'     => 32,
            'SPC'       => 32,
        ];

        if (isset($specialMap[$key]) && !$hasCtrl && !$hasAlt && !$hasShift && !$hasMeta) {
            $this->asciiCode = $specialMap[$key];
            $this->escapeSequence = null;
            return;
        }

        // Control characters for special keys
        if ($hasCtrl && !$hasAlt && !$hasShift && !$hasMeta) {
            switch ($key) {
                case '@':
                case '2':
                case 'SPACE':
                    $this->asciiCode = 0; // NUL
                    return;
                case '[':
                    $this->asciiCode = 27; // ESC
                    return;
                case '\\':
                    $this->asciiCode = 28; // FS
                    return;
                case ']':
                    $this->asciiCode = 29; // GS
                    return;
                case '^':
                case '6':
                    $this->asciiCode = 30; // RS
                    return;
                case '_':
                case '7':
                case '/':
                    $this->asciiCode = 31; // US
                    return;
                case '?':
                case '8':
                    $this->asciiCode = 127; // DEL
                    return;
            }
        }

        // 3. Navigation & Cursor Keys with modifier parameter:
        // Modifier value = 1 + (Shift ? 1 : 0) + (Alt ? 2 : 0) + (Ctrl ? 4 : 0) + (Meta ? 8 : 0)
        $modParam = 1 + ($hasShift ? 1 : 0) + ($hasAlt ? 2 : 0) + ($hasCtrl ? 4 : 0) + ($hasMeta ? 8 : 0);

        $cursorMap = [
            'UP'        => 'A',
            'DOWN'      => 'B',
            'RIGHT'     => 'C',
            'LEFT'      => 'D',
            'HOME'      => 'H',
            'END'       => 'F',
        ];

        if (isset($cursorMap[$key])) {
            $codeChar = $cursorMap[$key];
            if ($modParam === 1) {
                $this->asciiCode = null;
                $this->escapeSequence = "\x1b[" . $codeChar;
            } else {
                $this->asciiCode = null;
                $this->escapeSequence = sprintf("\x1b[1;%d%s", $modParam, $codeChar);
            }
            return;
        }

        // 4. Extended Keys (PageUp, PageDown, Insert, Delete)
        $extendedMap = [
            'INSERT'    => 2,
            'DELETE'    => 3,
            'DEL'       => 3,
            'PAGE_UP'   => 5,
            'PAGEUP'    => 5,
            'PGUP'      => 5,
            'PAGE_DOWN' => 6,
            'PAGEDOWN'  => 6,
            'PGDN'      => 6,
        ];

        if (isset($extendedMap[$key])) {
            $num = $extendedMap[$key];
            if ($modParam === 1) {
                $this->asciiCode = null;
                $this->escapeSequence = sprintf("\x1b[%d~", $num);
            } else {
                $this->asciiCode = null;
                $this->escapeSequence = sprintf("\x1b[%d;%d~", $num, $modParam);
            }
            return;
        }

        // 5. Function Keys (F1 - F12)
        if (preg_match('/^F([1-9]|1[0-2])$/', $key, $m)) {
            $fNum = (int)$m[1];
            $fCodes = [
                1 => 11, 2 => 12, 3 => 13, 4 => 14,
                5 => 15, 6 => 17, 7 => 18, 8 => 19,
                9 => 20, 10 => 21, 11 => 23, 12 => 24
            ];

            if ($fNum <= 4 && $modParam === 1) {
                $fChars = [1 => 'P', 2 => 'Q', 3 => 'R', 4 => 'S'];
                $this->asciiCode = null;
                $this->escapeSequence = "\x1bO" . $fChars[$fNum];
            } else {
                $this->asciiCode = null;
                $this->escapeSequence = sprintf("\x1b[%d;%d~", $fCodes[$fNum], $modParam);
            }
            return;
        }

        // Default fallback: single printable ASCII
        if (strlen($key) === 1 && !$hasCtrl && !$hasAlt && !$hasMeta) {
            $this->asciiCode = ord($key);
            $this->escapeSequence = null;
            return;
        }

        $this->asciiCode = null;
        $this->escapeSequence = null;
    }

    public function __toString(): string
    {
        return $this->normalizedString;
    }
}
