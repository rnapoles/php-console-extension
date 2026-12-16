--TEST--
Key enum is a pure enum with the documented cases
--EXTENSIONS--
console
--FILE--
<?php
var_dump(Key::UP instanceof Key);
var_dump(Key::F12 instanceof Key);
var_dump(Key::UP === Key::UP);
var_dump(Key::UP === Key::DOWN);
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(false)
