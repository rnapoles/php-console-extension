<?php

declare(strict_types=1);

/**
 * Interactive Console Application Driven by KeyCombination.
 *
 * Demonstrates combining the `Console` PHP extension with the `KeyCombination` class
 * to build an interactive CLI application with keyboard shortcuts.
 *
 * Shortcuts registered:
 *   - Ctrl+D          : Display debug system status & memory usage
 *   - CTRL+SHIFT+K    : Clear current output buffer & notification
 *   - Ctrl+L          : Clear screen
 *   - Ctrl+T          : Cycle foreground theme colors
 *   - Ctrl+B          : Toggle Bold text attribute
 *   - Ctrl+A          : Toggle Alternate Screen buffer
 *   - F1 or Ctrl+H    : Display help overlay
 *   - Up / Down       : Increment / Decrement active counter
 *   - Ctrl+C / Ctrl+Q : Safely quit the application
 *
 * Usage:
 *   php human/console_shortcut_app.php
 * or in Docker:
 *   docker compose run --rm php83 php human/console_shortcut_app.php
 */

require_once __DIR__ . '/KeyCombination.php';

if (!extension_loaded('console')) {
    fwrite(STDERR, "Error: 'console' extension is not loaded.\n");
    exit(1);
}

class ConsoleShortcutApp
{
    private bool $running = true;
    private int $counter = 0;
    private bool $boldActive = false;
    private bool $altScreenActive = false;
    private int $colorIndex = 0;
    private string $statusMessage = "Press F1 or Ctrl+H for Help | Ctrl+D for Debug | Ctrl+Q to Exit";

    /** @var Color[] */
    private array $themeColors;

    /** @var array<string, array{combo: KeyCombination, description: string, handler: callable}> */
    private array $shortcuts = [];

    public function __construct()
    {
        $this->themeColors = [
            Color::BRIGHT_CYAN,
            Color::BRIGHT_GREEN,
            Color::BRIGHT_YELLOW,
            Color::BRIGHT_MAGENTA,
            Color::BRIGHT_WHITE,
        ];

        $this->registerShortcuts();
    }

    private function registerShortcuts(): void
    {
        // 1. Ctrl+D -> Status dump
        $this->addShortcut('Ctrl+D', 'Display debug status info', function () {
            $caps = Console::getCapabilities();
            $size = Console::getSize();
            $this->statusMessage = sprintf(
                "DEBUG: Size %dx%d | TrueColor: %s | Mouse: %s | Counter: %d | Mem: %.2f KB",
                $size['width'], $size['height'],
                $caps->trueColor ? 'YES' : 'NO',
                $caps->mouse ? 'YES' : 'NO',
                $this->counter,
                memory_get_usage() / 1024
            );
        });

        // 2. CTRL+SHIFT+K -> Clear notifications
        $this->addShortcut('CTRL+SHIFT+K', 'Clear active notification banner', function () {
            $this->statusMessage = "Notification cleared via [CTRL+SHIFT+K].";
        });

        // 3. Ctrl+L -> Clear screen
        $this->addShortcut('Ctrl+L', 'Clear screen', function () {
            Console::clear();
            $this->statusMessage = "Screen cleared via [Ctrl+L].";
        });

        // 4. Ctrl+T -> Cycle theme color
        $this->addShortcut('Ctrl+T', 'Cycle theme color', function () {
            $this->colorIndex = ($this->colorIndex + 1) % count($this->themeColors);
            $color = $this->themeColors[$this->colorIndex];
            $this->statusMessage = sprintf("Color changed to [%s].", $color->name);
        });

        // 5. Ctrl+B -> Toggle Bold
        $this->addShortcut('Ctrl+B', 'Toggle bold attribute', function () {
            $this->boldActive = !$this->boldActive;
            $this->statusMessage = sprintf("Bold attribute is now [%s].", $this->boldActive ? 'ON' : 'OFF');
        });

        // 6. Ctrl+A -> Toggle Alternate Screen Buffer
        $this->addShortcut('Ctrl+A', 'Toggle alternate screen buffer', function () {
            $this->altScreenActive = !$this->altScreenActive;
            if ($this->altScreenActive) {
                Console::enterAlternateScreen();
                Console::clear();
                $this->statusMessage = "Entered Alternate Screen Buffer via [Ctrl+A].";
            } else {
                Console::leaveAlternateScreen();
                $this->statusMessage = "Left Alternate Screen Buffer via [Ctrl+A].";
            }
        });

        // 7. Help overlay (F1 or Ctrl+H)
        $this->addShortcut('F1', 'Show help overlay', fn() => $this->showHelp());
        $this->addShortcut('Ctrl+H', 'Show help overlay', fn() => $this->showHelp());

        // 8. Navigation counter (Up / Down)
        $this->addShortcut('Up', 'Increment counter (+1)', function () {
            $this->counter++;
            $this->statusMessage = "Counter incremented: " . $this->counter;
        });

        $this->addShortcut('Down', 'Decrement counter (-1)', function () {
            $this->counter--;
            $this->statusMessage = "Counter decremented: " . $this->counter;
        });

        // 9. Exit (Ctrl+C, Ctrl+Q, Esc)
        $this->addShortcut('Ctrl+Q', 'Exit application', fn() => $this->quit());
        $this->addShortcut('Ctrl+C', 'Exit application', fn() => $this->quit());
        $this->addShortcut('Esc', 'Exit application', fn() => $this->quit());
    }

    private function addShortcut(string $comboString, string $description, callable $handler): void
    {
        $combo = KeyCombination::parse($comboString);
        $this->shortcuts[] = [
            'combo'       => $combo,
            'description' => $description,
            'handler'     => $handler,
        ];
    }

    public function run(): void
    {
        Console::setTitle("Console Shortcut Demo (KeyCombination)");
        Console::hideCursor();
        Console::enableRawMode();

        try {
            while ($this->running) {
                $this->render();

                // Read next input
                $input = $this->readKeyOrSequence();
                if ($input === null) {
                    continue;
                }

                $handled = false;
                foreach ($this->shortcuts as $shortcut) {
                    /** @var KeyCombination $combo */
                    $combo = $shortcut['combo'];
                    if ($combo->matchesInput($input)) {
                        ($shortcut['handler'])();
                        $handled = true;
                        break;
                    }
                }

                if (!$handled) {
                    if (is_int($input)) {
                        $charDesc = ($input >= 32 && $input <= 126) ? sprintf("'%s'", chr($input)) : "0x" . dechex($input);
                        $this->statusMessage = sprintf("Unmapped key code: %s (ASCII %d)", $charDesc, $input);
                    } else {
                        $this->statusMessage = "Unmapped escape sequence: " . addcslashes($input, "\0..\37");
                    }
                }
            }
        } finally {
            if ($this->altScreenActive) {
                Console::leaveAlternateScreen();
            }
            Console::resetAttributes();
            Console::showCursor();
            Console::disableRawMode();
            Console::writeLine("\n[App Exited Cleanly]");
        }
    }

    private function render(): void
    {
        Console::setCursorPosition(1, 1);
        $currentColor = $this->themeColors[$this->colorIndex];

        // Header
        Console::setAttribute(TextAttribute::BOLD, true);
        Console::setForegroundColor($currentColor);
        Console::writeLine("================================================================================");
        Console::writeLine("   PHP CONSOLE EXTENSION + KEYCOMBINATION SHORTCUT DRIVEN APP                 ");
        Console::writeLine("================================================================================");
        Console::resetAttributes();

        // App State
        Console::writeLine("");
        Console::write("  Active Theme Color : ");
        Console::setForegroundColor($currentColor);
        Console::writeLine(sprintf("%s (Ctrl+T to cycle)", $currentColor->name));
        Console::resetAttributes();

        Console::write("  Bold Formatting    : ");
        Console::setAttribute(TextAttribute::BOLD, $this->boldActive);
        Console::writeLine(sprintf("[%s] (Ctrl+B to toggle)", $this->boldActive ? 'ENABLED' : 'DISABLED'));
        Console::resetAttributes();

        Console::write("  Live Counter       : ");
        Console::setForegroundColor(Color::BRIGHT_YELLOW);
        Console::writeLine(sprintf("%-6d (Up/Down arrows to modify)", $this->counter));
        Console::resetAttributes();

        Console::write("  Screen Mode        : ");
        Console::writeLine(sprintf("[%s] (Ctrl+A to toggle)", $this->altScreenActive ? 'ALTERNATE BUFFER' : 'STANDARD BUFFER'));

        // Status Bar
        Console::writeLine("");
        Console::setBackgroundColor(Color::BLUE);
        Console::setForegroundColor(Color::BRIGHT_WHITE);
        Console::setAttribute(TextAttribute::BOLD, true);
        Console::write(sprintf("  STATUS: %-70s", $this->statusMessage));
        Console::resetAttributes();
        Console::writeLine("\n");

        // Quick Shortcuts Box
        Console::setForegroundColor(Color::BRIGHT_BLACK);
        Console::writeLine("  Registered Shortcuts:");
        Console::writeLine("   • [Ctrl+D] Debug Dump         • [CTRL+SHIFT+K] Clear Buffer   • [Ctrl+L] Clear");
        Console::writeLine("   • [Ctrl+T] Theme Color        • [Ctrl+B] Toggle Bold          • [Ctrl+A] Alt Screen");
        Console::writeLine("   • [F1 / Ctrl+H] Help          • [Up / Down] Counter           • [Ctrl+Q / Ctrl+C] Quit");
        Console::resetAttributes();
        Console::flush();
    }

    private function showHelp(): void
    {
        $this->statusMessage = "HELP: Use registered keys to trigger actions. All keys processed via KeyCombination!";
    }

    private function quit(): void
    {
        $this->running = false;
    }

    /**
     * Read an integer byte code or an assembled escape sequence.
     */
    private function readKeyOrSequence(): int|string|null
    {
        $code = Console::read();
        if ($code === -1) {
            return null;
        }

        if ($code === 27) { // ESC byte
            usleep(30000); // 30ms window
            if (Console::keyAvailable()) {
                $seq = '';
                while (Console::keyAvailable()) {
                    $b = Console::read();
                    if ($b === -1) break;
                    $seq .= chr($b);
                }
                return "\x1b" . $seq;
            }
            return 27; // standalone Esc
        }

        return $code;
    }
}

// Run interactive app if executed from CLI
if (php_sapi_name() === 'cli' && realpath($_SERVER['SCRIPT_FILENAME']) === __FILE__) {
    $app = new ConsoleShortcutApp();
    $app->run();
}
