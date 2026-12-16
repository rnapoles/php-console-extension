<?php

declare(strict_types=1);

/*
 * Manual check for Console::readEvent(). Run in a real terminal and try:
 * letters, Ctrl+letters, Alt+letters, arrows, Shift/Ctrl+arrows, F-keys,
 * Shift+Tab, accented characters and emoji. Press ESC to quit.
 */

if (!Console::isInteractive()) {
    fwrite(STDERR, "SKIP: run this script in a real terminal\n");
    exit(0);
}

Console::enableRawMode();
try {
    Console::writeLine("Press keys (ESC to quit)\r");

    while (true) {
        $e = Console::readEvent();

        $mods = array_keys(array_filter(
            ['ctrl' => $e->ctrl, 'alt' => $e->alt, 'shift' => $e->shift]
        ));

        Console::writeLine(sprintf(
            "key=%-10s char=%-6s mods=%s\r",
            $e->key?->name ?? '-',
            $e->char === null ? '-' : json_encode($e->char, JSON_UNESCAPED_UNICODE),
            $mods ? implode('+', $mods) : '-'
        ));

        if ($e->key === Key::ESCAPE && !$mods) {
            break;
        }
    }
} finally {
    Console::disableRawMode();
}
