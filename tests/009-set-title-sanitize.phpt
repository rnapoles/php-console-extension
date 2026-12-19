--TEST--
Console::setTitle() strips control characters so the title cannot inject escape sequences
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip POSIX terminals only (OSC title sequence)');
?>
--EXTENSIONS--
console
--FILE--
<?php
Console::setTitle("a\x07\x1b[2Jb\x00c\xC2\x9Bd");
echo "|done\n";
?>
--EXPECT--
]0;a[2Jbcd|done
