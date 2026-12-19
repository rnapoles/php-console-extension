--TEST--
getSize() ignores invalid COLUMNS/LINES values when stdout is not a TTY
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip POSIX only');
?>
--EXTENSIONS--
console
--FILE--
<?php
foreach ([['-5', '0'], ['abc', '12x'], ['99999', '70000'], ['120', '40']] as [$c, $l]) {
    putenv("COLUMNS=$c");
    putenv("LINES=$l");
    echo Console::getWidth(), 'x', Console::getHeight(), "\n";
}
?>
--EXPECT--
80x24
80x24
80x24
120x40
