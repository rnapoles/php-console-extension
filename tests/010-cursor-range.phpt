--TEST--
Cursor coordinates and repeat counts are range checked (no int truncation)
--EXTENSIONS--
console
--FILE--
<?php
$calls = [
    fn() => Console::setCursorPosition(-1, 0),
    fn() => Console::setCursorPosition(0, -1),
    fn() => Console::setCursorPosition(2147483647, 0),
    fn() => Console::setCursorPosition(4294967297, 0),
    fn() => Console::setCursorPosition(0, PHP_INT_MAX),
    fn() => Console::moveCursorUp(-3),
    fn() => Console::moveCursorRight(4294967297),
];
foreach ($calls as $i => $call) {
    try {
        $call();
        echo "$i: no error\n";
    } catch (ValueError $e) {
        echo "$i: ", $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
0: Console::setCursorPosition(): Argument #1 ($x) must be between 0 and 32767
1: Console::setCursorPosition(): Argument #2 ($y) must be between 0 and 32767
2: Console::setCursorPosition(): Argument #1 ($x) must be between 0 and 32767
3: Console::setCursorPosition(): Argument #1 ($x) must be between 0 and 32767
4: Console::setCursorPosition(): Argument #2 ($y) must be between 0 and 32767
5: Console::moveCursorUp(): Argument #1 ($count) must be between 0 and 32767
6: Console::moveCursorRight(): Argument #1 ($count) must be between 0 and 32767
