<?php

declare(strict_types=1);

/**
 * Basic sample showcasing KeyCombination with Console.
 *
 * Demonstrates:
 *   1. Getting integer codes (e.g. Ctrl+D -> 4)
 *   2. Handling escape sequences (e.g. Ctrl+Up -> \x1b[1;5A)
 *   3. Event-driven matching in a Console raw mode loop
 */

require_once __DIR__ . '/KeyCombination.php';

// 1. Standalone Code Translation Examples:
echo "--- Key Combination Parsing Examples ---\n";
echo "KeyCombination::getCode('Ctrl+D')       => " . var_export(KeyCombination::getCode('Ctrl+D'), true) . "\n";       // 4
echo "KeyCombination::getCode('Ctrl+C')       => " . var_export(KeyCombination::getCode('Ctrl+C'), true) . "\n";       // 3
echo "KeyCombination::getCode('CTRL+SHIFT+K') => " . var_export(KeyCombination::getCode('CTRL+SHIFT+K'), true) . "\n"; // 11
echo "KeyCombination::getSequence('CTRL+SHIFT+K') => " . var_export(addcslashes(KeyCombination::getSequence('CTRL+SHIFT+K') ?? '', "\0..\37"), true) . "\n"; // "\x1b[75;6u"
echo "KeyCombination::getSequence('Ctrl+Up')   => " . var_export(addcslashes(KeyCombination::getSequence('Ctrl+Up') ?? '', "\0..\37"), true) . "\n"; // "\x1b[1;5A"

echo "\n--- Input Matching Examples ---\n";
echo "KeyCombination::matches(4, 'Ctrl+D')               => " . (KeyCombination::matches(4, 'Ctrl+D') ? 'true' : 'false') . "\n";
echo "KeyCombination::matches(\"\\x1b[1;5A\", 'Ctrl+Up')   => " . (KeyCombination::matches("\x1b[1;5A", 'Ctrl+Up') ? 'true' : 'false') . "\n";
echo "KeyCombination::matches(\"\\x1b[75;6u\", 'Ctrl+Shift+K') => " . (KeyCombination::matches("\x1b[75;6u", 'Ctrl+Shift+K') ? 'true' : 'false') . "\n";

// 2. Integration with Console Extension:
if (extension_loaded('console')) {
    echo "\n--- Console Raw Mode Demo (Waiting for keypress) ---\n";
    
    echo "Press [Ctrl+D] to trigger action, or [Ctrl+C] / [q] to exit:\n";
    Console::enableRawMode();
    try {
        while (true) {
            $code = Console::read();
            if ($code === -1) break;

            if (KeyCombination::matches($code, 'Ctrl+D')) {
                Console::writeLine("\n>> SUCCESS: Captured [Ctrl+D] (Code: 4)!");
            } elseif (KeyCombination::matches($code, 'Ctrl+C') || KeyCombination::matches($code, 'q')) {
                Console::writeLine("\n>> Quitting...");
                break;
            } else {
                Console::write(sprintf(" [Key code: %d] ", $code));
            }
        }
    } finally {
        Console::disableRawMode();
    }
}
