<?php

declare(strict_types=1);

/**
 * Interactive Visual & Input Demo for Human Verification.
 *
 * Usage:
 *   php human/interactive_demo.php
 * or in Docker:
 *   docker compose run --rm php83 php human/interactive_demo.php
 */

if (!extension_loaded('console')) {
    fwrite(STDERR, "Error: 'console' extension is not loaded.\n");
    exit(1);
}

function banner(string $title): void
{
    Console::resetAttributes();
    Console::setForegroundColor(Color::BRIGHT_YELLOW);
    Console::setAttribute(TextAttribute::BOLD, true);
    Console::writeLine("=== $title ===");
    Console::resetAttributes();
}

while (true) {
    banner("PHP CONSOLE EXTENSION - INTERACTIVE VERIFICATION");
    echo " 1. Test 16-Color Palette (Foreground & Background)\n";
    echo " 2. Test Text Attributes (Bold, Underline, Reverse, etc.)\n";
    echo " 3. Test Terminal Dimensions & Title\n";
    echo " 4. Test Cursor Movement & Visibility\n";
    echo " 5. Test Alternate Screen Buffer\n";
    echo " 6. Test Key Reading (Live Keystroke Detector)\n";
    echo " 7. Test Password Input (Masked / Silent)\n";
    echo " 8. Run Automated Test Suite & Update Report\n";
    echo " 0. Exit\n\n";

    echo "Select an option [0-8]: ";
    $line = trim((string)fgets(STDIN));

    switch ($line) {
        case '1':
            banner("COLOR PALETTE TEST");
            echo "Foreground Colors:\n";
            foreach (Color::cases() as $color) {
                if ($color === Color::DEFAULT) continue;
                Console::setForegroundColor($color);
                Console::write(sprintf(" %-15s", $color->name));
                if (in_array($color, [Color::WHITE, Color::BRIGHT_WHITE])) echo "\n";
            }
            Console::resetAttributes();
            echo "\nBackground Colors:\n";
            foreach (Color::cases() as $color) {
                if ($color === Color::DEFAULT) continue;
                Console::setBackgroundColor($color);
                Console::setForegroundColor(Color::BLACK);
                Console::write(sprintf(" %-15s", $color->name));
                if (in_array($color, [Color::WHITE, Color::BRIGHT_WHITE])) echo "\n";
            }
            Console::resetAttributes();
            echo "\n\nPress Enter to return to menu...";
            fgets(STDIN);
            break;

        case '2':
            banner("TEXT ATTRIBUTES TEST");
            foreach (TextAttribute::cases() as $attr) {
                Console::setAttribute($attr, true);
                Console::writeLine("This text demonstrates attribute: " . $attr->name);
                Console::setAttribute($attr, false);
            }
            Console::resetAttributes();
            echo "\nPress Enter to return to menu...";
            fgets(STDIN);
            break;

        case '3':
            banner("DIMENSIONS & METADATA");
            $size = Console::getSize();
            echo sprintf(" Terminal Width : %d cols\n", $size['width']);
            echo sprintf(" Terminal Height: %d rows\n", $size['height']);
            echo sprintf(" Is Interactive : %s\n", Console::isInteractive() ? 'true' : 'false');
            echo sprintf(" Current Title  : '%s'\n", Console::getTitle());
            Console::setTitle("Console Extension Demo - " . date('H:i:s'));
            echo " (Updated title to show timestamp)\n";
            echo "\nPress Enter to return to menu...";
            fgets(STDIN);
            break;

        case '4':
            banner("CURSOR TEST");
            echo "Hiding cursor for 2 seconds...\n";
            Console::hideCursor();
            sleep(2);
            echo "Showing cursor again...\n";
            Console::showCursor();
            echo "Cursor position before move: ";
            print_r(Console::getCursorPosition());
            echo "Moving cursor up 1 line and writing...\n";
            Console::moveCursorUp(1);
            Console::setForegroundColor(Color::GREEN);
            Console::writeLine(" [Cursor overwritten line successfully] ");
            Console::resetAttributes();
            echo "\nPress Enter to return to menu...";
            fgets(STDIN);
            break;

        case '5':
            banner("ALTERNATE SCREEN BUFFER TEST");
            echo "Switching to alternate screen in 1 second...\n";
            sleep(1);
            Console::enterAlternateScreen();
            Console::clear();
            Console::setForegroundColor(Color::BRIGHT_CYAN);
            Console::writeLine("Welcome to the Alternate Screen Buffer!");
            Console::writeLine("Notice your previous shell content is safely preserved.");
            Console::resetAttributes();
            echo "\nPress Enter to restore original screen...";
            fgets(STDIN);
            Console::leaveAlternateScreen();
            echo "Returned to main screen buffer.\n\nPress Enter to return to menu...";
            fgets(STDIN);
            break;

        case '6':
            banner("LIVE KEYSTROKE DETECTOR (Press 'q', ESC, or Ctrl+C to quit)");
            echo "Enabling raw mode... Press any keys (arrows, F-keys, Enter, Tab, letters, etc.):\n";
            Console::enableRawMode();
            try {
                while (true) {
                    $code = Console::read();
                    if ($code === -1 || $code === 3 || $code === 4 || $code === 113 || $code === 81) {
                        $reason = match ($code) {
                            3 => 'Ctrl+C',
                            4 => 'Ctrl+D',
                            113 => "'q'",
                            81 => "'Q'",
                            default => 'EOF',
                        };
                        Console::writeLine("Exiting detector (Pressed $reason)...");
                        break;
                    }

                    if ($code === 27) {
                        // Check if this is an escape sequence (e.g. arrow key) or a standalone Escape press
                        usleep(30000); // 30ms window for terminal escape sequence bytes
                        if (Console::keyAvailable()) {
                            $seq = '';
                            while (Console::keyAvailable()) {
                                $b = Console::read();
                                if ($b === -1) break;
                                $seq .= chr($b);
                            }
                            $keyName = match ($seq) {
                                '[A', 'OA' => 'Key::UP',
                                '[B', 'OB' => 'Key::DOWN',
                                '[C', 'OC' => 'Key::RIGHT',
                                '[D', 'OD' => 'Key::LEFT',
                                '[H', '[1~', 'OH' => 'Key::HOME',
                                '[F', '[4~', 'OF' => 'Key::END',
                                '[2~' => 'Key::INSERT',
                                '[3~' => 'Key::DELETE',
                                '[5~' => 'Key::PAGE_UP',
                                '[6~' => 'Key::PAGE_DOWN',
                                'OP', '[11~' => 'Key::F1',
                                'OQ', '[12~' => 'Key::F2',
                                'OR', '[13~' => 'Key::F3',
                                'OS', '[14~' => 'Key::F4',
                                '[15~' => 'Key::F5',
                                '[17~' => 'Key::F6',
                                '[18~' => 'Key::F7',
                                '[19~' => 'Key::F8',
                                '[20~' => 'Key::F9',
                                '[21~' => 'Key::F10',
                                '[23~' => 'Key::F11',
                                '[24~' => 'Key::F12',
                                default => "ESC sequence: '\\x1b" . addcslashes($seq, "\0..\37") . "'",
                            };
                            Console::writeLine("Detected Special Key: $keyName");
                        } else {
                            Console::writeLine("Exiting detector (Pressed ESC)...");
                            break;
                        }
                    } elseif ($code === 13 || $code === 10) {
                        Console::writeLine("Detected Key: Key::ENTER (Code: $code)");
                    } elseif ($code === 9) {
                        Console::writeLine("Detected Key: Key::TAB (Code: $code)");
                    } elseif ($code === 127 || $code === 8) {
                        Console::writeLine("Detected Key: Key::BACKSPACE (Code: $code)");
                    } elseif ($code >= 32 && $code <= 126) {
                        Console::writeLine(sprintf("Detected Character: '%s' (ASCII %d)", chr($code), $code));
                    } else {
                        Console::writeLine(sprintf("Detected Control Byte: 0x%02X (%d)", $code, $code));
                    }
                }
            } finally {
                Console::disableRawMode();
            }
            echo "Raw mode disabled.\n\nPress Enter to return to menu...";
            fgets(STDIN);
            break;

        case '7':
            banner("PASSWORD INPUT TEST");
            echo "Please type a secret password (input should not echo): ";
            $pwd = Console::readPassword();
            echo sprintf("\nCaptured password length: %d chars. (Secret value: '%s')\n", strlen($pwd ?? ''), $pwd ?? '');
            echo "\nPress Enter to return to menu...";
            fgets(STDIN);
            break;

        case '8':
            require_once __DIR__ . '/manual_test.php';
            echo "\nPress Enter to return to menu...";
            fgets(STDIN);
            break;

        case '0':
            echo "Goodbye!\n";
            exit(0);

        default:
            echo "Invalid selection.\n";
            break;
    }
    echo "\n";
}
