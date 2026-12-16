<?php

declare(strict_types=1);

echo "--- Test 2: Static Methods Execution & Functionality ---\n";

if (!extension_loaded('console')) {
    echo "FAIL: console extension not loaded\n";
    exit(1);
}

// 1. Output methods
Console::write("[Test] write() without newline - ");
Console::writeLine("writeLine() with newline");
Console::flush();
echo "PASS: write, writeLine, flush executed.\n";

// 2. Capabilities & Interactive status
$caps = Console::getCapabilities();
if ($caps instanceof ConsoleCapabilities) {
    echo "PASS: getCapabilities() returned valid ConsoleCapabilities instance.\n";
} else {
    echo "FAIL: getCapabilities() invalid return.\n";
    exit(1);
}

$isInteractive = Console::isInteractive();
echo "PASS: isInteractive() returned: " . ($isInteractive ? "true" : "false") . "\n";

// 3. Screen Dimensions
$size = Console::getSize();
$w = Console::getWidth();
$h = Console::getHeight();
if (is_array($size) && isset($size['width'], $size['height']) && $size['width'] === $w && $size['height'] === $h) {
    echo "PASS: getSize() [{$w}x{$h}] matches getWidth() and getHeight().\n";
} else {
    echo "FAIL: Dimension mismatch: size=" . json_encode($size) . " w=$w h=$h\n";
    exit(1);
}

// 4. Color and Attribute manipulation
Console::setForegroundColor(Color::RED);
$fg = Console::getForegroundColor();
if ($fg === Color::RED) {
    echo "PASS: setForegroundColor(Color::RED) -> getForegroundColor() is Color::RED.\n";
} else {
    echo "FAIL: getForegroundColor() mismatch.\n";
    exit(1);
}

Console::setBackgroundColor(Color::BLUE);
$bg = Console::getBackgroundColor();
if ($bg === Color::BLUE) {
    echo "PASS: setBackgroundColor(Color::BLUE) -> getBackgroundColor() is Color::BLUE.\n";
} else {
    echo "FAIL: getBackgroundColor() mismatch.\n";
    exit(1);
}

Console::resetAttributes();
$fgReset = Console::getForegroundColor();
$bgReset = Console::getBackgroundColor();
if ($fgReset === Color::DEFAULT && $bgReset === Color::DEFAULT) {
    echo "PASS: resetAttributes() restored fg and bg to Color::DEFAULT.\n";
} else {
    echo "FAIL: resetAttributes() did not reset colors.\n";
    exit(1);
}

Console::setAttribute(TextAttribute::BOLD, true);
Console::setAttribute(TextAttribute::BOLD, false);
Console::resetAttributes();
echo "PASS: setAttribute() executed.\n";

// 5. Cursor & Modes
$cursorVisible = Console::isCursorVisible();
echo "PASS: isCursorVisible() returned: " . ($cursorVisible ? "true" : "false") . "\n";
Console::hideCursor();
Console::showCursor();

$rawMode = Console::isRawMode();
echo "PASS: isRawMode() returned: " . ($rawMode ? "true" : "false") . "\n";
Console::enableRawMode();
Console::disableRawMode();

Console::enableEcho();
Console::disableEcho();
Console::enableEcho();

Console::setCanonicalMode(true);

// 6. Title and Beep
Console::setTitle("PHP Console Static Test");
$title = Console::getTitle();
echo "PASS: setTitle / getTitle executed (Title: '$title').\n";

Console::beep();
echo "PASS: beep() executed.\n";

echo "Test 2 Completed Successfully.\n";
