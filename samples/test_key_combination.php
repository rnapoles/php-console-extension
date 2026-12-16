<?php

declare(strict_types=1);

require_once __DIR__ . '/KeyCombination.php';

echo "=======================================================================\n";
echo "              KeyCombination Class - Demonstration & Tests             \n";
echo "=======================================================================\n\n";

$testCases = [
    'Ctrl+D'       => ['expected_code' => 4,    'expected_seq' => null],
    'CTRL+D'       => ['expected_code' => 4,    'expected_seq' => null],
    'ctrl+c'       => ['expected_code' => 3,    'expected_seq' => null],
    'Ctrl+A'       => ['expected_code' => 1,    'expected_seq' => null],
    'Ctrl+Z'       => ['expected_code' => 26,   'expected_seq' => null],
    'Enter'        => ['expected_code' => 13,   'expected_seq' => null],
    'Tab'          => ['expected_code' => 9,    'expected_seq' => null],
    'Esc'          => ['expected_code' => 27,   'expected_seq' => null],
    'CTRL+SHIFT+K' => ['expected_code' => 11,   'expected_seq' => "\x1b[75;6u"],
    'Ctrl+Up'      => ['expected_code' => null, 'expected_seq' => "\x1b[1;5A"],
    'Alt+Left'     => ['expected_code' => null, 'expected_seq' => "\x1b[1;3D"],
    'Shift+Down'   => ['expected_code' => null, 'expected_seq' => "\x1b[1;2B"],
    'Shift+F5'     => ['expected_code' => null, 'expected_seq' => "\x1b[15;2~"],
];

echo sprintf("%-18s | %-12s | %-18s | %s\n", "Input String", "ASCII Code", "Escape Sequence", "Matches Test");
echo str_repeat('-', 75) . "\n";

foreach ($testCases as $input => $expected) {
    $combo = KeyCombination::parse($input);
    $code = $combo->getAsciiCode();
    $seq = $combo->getEscapeSequence();

    $seqDisplay = $seq !== null ? addcslashes($seq, "\0..\37") : 'none';
    $codeDisplay = $code !== null ? (string)$code : 'none';

    $matchesInt = ($code !== null) ? $combo->matchesInput($code) : true;
    $matchesStr = ($seq !== null) ? $combo->matchesInput($seq) : true;
    $status = ($matchesInt && $matchesStr) ? "\033[32mPASS\033[0m" : "\033[31mFAIL\033[0m";

    echo sprintf("%-18s | %-12s | %-18s | %s\n",
        $combo->getNormalizedString(),
        $codeDisplay,
        $seqDisplay,
        $status
    );
}

echo "\n-----------------------------------------------------------------------\n";
echo " Direct Helper Functions Example:\n";
echo "   KeyCombination::getCode('Ctrl+D')       => " . var_export(KeyCombination::getCode('Ctrl+D'), true) . "\n";
echo "   KeyCombination::getCode('CTRL+SHIFT+K') => " . var_export(KeyCombination::getCode('CTRL+SHIFT+K'), true) . "\n";
echo "   KeyCombination::getSequence('CTRL+SHIFT+K') => " . var_export(addcslashes(KeyCombination::getSequence('CTRL+SHIFT+K') ?? '', "\0..\37"), true) . "\n";
echo "   KeyCombination::matches(4, 'Ctrl+D')   => " . var_export(KeyCombination::matches(4, 'Ctrl+D'), true) . "\n";
echo "   KeyCombination::matches(\"\\x1b[1;5A\", 'Ctrl+Up') => " . var_export(KeyCombination::matches("\x1b[1;5A", 'Ctrl+Up'), true) . "\n";
echo "=======================================================================\n";
