<?php

declare(strict_types=1);

/*
 * Manual check for the Windows VT (ANSI) rendering mode.
 *
 * It must be run in a REAL console window (Windows Terminal or conhost),
 * not redirected to a file or pipe:
 *
 *   VT mode expected (default):
 *     php tests\manual\04_windows_vt_mode.php
 *
 *   Legacy fallback expected:
 *     set PHP_CONSOLE_NO_VT=1
 *     php tests\manual\04_windows_vt_mode.php --legacy
 *
 * Exit code is 0 when every check passes, 1 otherwise.
 */

if (PHP_OS_FAMILY !== 'Windows') {
    fwrite(STDERR, "SKIP: Windows only\n");
    exit(0);
}
if (!extension_loaded('console')) {
    fwrite(STDERR, "FAIL: console extension not loaded\n");
    exit(1);
}
if (!Console::isInteractive()) {
    fwrite(STDERR, "SKIP: run this script in a real console (stdin/stdout must not be redirected)\n");
    exit(0);
}

$legacy = in_array('--legacy', $argv, true);
$failures = 0;

function check(string $name, bool $ok, string $detail = ''): void
{
    global $failures;
    if (!$ok) {
        $failures++;
    }
    Console::writeLine(sprintf('[%s] %s%s', $ok ? 'PASS' : 'FAIL', $name, $detail !== '' ? " ($detail)" : ''));
}

/** Writes raw bytes straight to the console, bypassing the Console class. */
function raw(string $bytes): void
{
    echo $bytes;
    Console::flush();
}

Console::writeLine('--- Windows VT mode check (' . ($legacy ? 'legacy expected' : 'VT expected') . ') ---');

if ($legacy) {
    check('PHP_CONSOLE_NO_VT is set', getenv('PHP_CONSOLE_NO_VT') === '1',
        'run "set PHP_CONSOLE_NO_VT=1" first');
} else {
    check('PHP_CONSOLE_NO_VT is not set', getenv('PHP_CONSOLE_NO_VT') === false);
}

// 1. Capabilities reflect the active mode.
$caps = Console::getCapabilities();
check('color capability', $caps->color);
check('color256 matches mode', $caps->color256 === !$legacy);
check('trueColor matches mode', $caps->trueColor === !$legacy);

// 2. Behavioral probe: "ESC [ 10 C" moves the cursor right by 10 columns
//    only when the console interprets escape sequences. In legacy mode the
//    bytes are printed as text and the cursor advances differently.
$row = Console::getCursorPosition()['y'];
Console::setCursorPosition(0, $row);
raw("\x1b[10C");
$delta = Console::getCursorPosition()['x'];
Console::setCursorPosition(0, $row);
Console::clearLine();
if ($legacy) {
    check('escape sequences are NOT interpreted', $delta !== 10, "cursor moved $delta columns");
} else {
    check('escape sequences are interpreted', $delta === 10, "cursor moved $delta columns");
}

// 3. Save / restore cursor.
$row = Console::getCursorPosition()['y'];
Console::setCursorPosition(5, $row);
Console::saveCursorPosition();
Console::setCursorPosition(20, $row);
Console::restoreCursorPosition();
$after = Console::getCursorPosition();
check('save/restore cursor position', $after['x'] === 5 && $after['y'] === $row,
    "x={$after['x']}, y={$after['y']}");
Console::setCursorPosition(0, $row);

// 4. Alternate screen round trip leaves the cursor where it was.
$before = Console::getCursorPosition();
Console::enterAlternateScreen();
Console::writeLine('(alternate screen)');
Console::leaveAlternateScreen();
$back = Console::getCursorPosition();
check('alternate screen restores the cursor', $back === $before,
    "before={$before['x']},{$before['y']} after={$back['x']},{$back['y']}");

// 5. Visual samples (cannot be asserted automatically).
Console::writeLine('');
Console::writeLine('Visual check, each line must look as described:');
foreach (TextAttribute::cases() as $attribute) {
    Console::setAttribute($attribute, true);
    Console::write(str_pad($attribute->name, 14));
    Console::setAttribute($attribute, false);
    Console::writeLine(' <- ' . strtolower($attribute->name)
        . ($legacy && !in_array($attribute->name, ['BOLD', 'UNDERLINE', 'REVERSE'], true)
            ? ' (ignored in legacy mode, should look plain)' : ''));
}
Console::resetAttributes();
foreach (Color::cases() as $color) {
    if ($color === Color::DEFAULT) {
        continue;
    }
    Console::setBackgroundColor($color);
    Console::write('  ');
}
Console::resetAttributes();
Console::writeLine(' <- 16 background colors, then default');

Console::resetAttributes();
Console::writeLine('');
Console::writeLine($failures === 0 ? 'ALL CHECKS PASSED' : "$failures CHECK(S) FAILED");
exit($failures === 0 ? 0 : 1);
