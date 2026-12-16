--TEST--
Console implements ConsoleInterface and basic getters work without a TTY
--EXTENSIONS--
console
--FILE--
<?php
$ref = new ReflectionClass(Console::class);
var_dump($ref->isAbstract());
var_dump($ref->isFinal());
var_dump($ref->implementsInterface(ConsoleInterface::class));

$size = Console::getSize();
var_dump(is_int($size['width']));
var_dump(is_int($size['height']));

var_dump(Console::getForegroundColor() instanceof Color);
var_dump(Console::getBackgroundColor() instanceof Color);
var_dump(is_bool(Console::isRawMode()));
var_dump(is_bool(Console::isCursorVisible()));
var_dump(is_bool(Console::isInteractive()));
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
