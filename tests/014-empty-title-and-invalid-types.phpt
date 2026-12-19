--TEST--
setTitle("") emits an empty OSC title; wrong argument types throw TypeError
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip POSIX only (OSC sequence on stdout)');
?>
--EXTENSIONS--
console
--FILE--
<?php
declare(strict_types=1);

Console::setTitle("");
echo "|";

$bad = [
    fn() => Console::setTitle([]),
    fn() => Console::setTitle(123),
    fn() => Console::setCursorPosition("1", 1),
    fn() => Console::setCursorPosition(1.0, 1),
    fn() => Console::moveCursorUp(null),
    fn() => Console::setForegroundColor("red"),
    fn() => Console::setForegroundColor(TextAttribute::BOLD),
    fn() => Console::setAttribute(Color::RED, true),
];
foreach ($bad as $i => $f) {
    try {
        $f();
        echo "$i: no error\n";
    } catch (TypeError $e) {
        echo "$i: ", $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
]0;|0: Console::setTitle(): Argument #1 ($title) must be of type string, array given
1: Console::setTitle(): Argument #1 ($title) must be of type string, int given
2: Console::setCursorPosition(): Argument #1 ($x) must be of type int, string given
3: Console::setCursorPosition(): Argument #1 ($x) must be of type int, float given
4: Console::moveCursorUp(): Argument #1 ($count) must be of type int, null given
5: Console::setForegroundColor(): Argument #1 ($color) must be of type Color, string given
6: Console::setForegroundColor(): Argument #1 ($color) must be of type Color, TextAttribute given
7: Console::setAttribute(): Argument #1 ($attribute) must be of type TextAttribute, Color given
