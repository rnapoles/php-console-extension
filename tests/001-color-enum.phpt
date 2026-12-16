--TEST--
Color enum is registered with the expected int-backed cases
--EXTENSIONS--
console
--FILE--
<?php
var_dump(Color::RED->value);
var_dump(Color::DEFAULT->value);
var_dump(Color::BRIGHT_WHITE->value);
var_dump(Color::from(2) === Color::GREEN);
?>
--EXPECT--
int(1)
int(-1)
int(15)
bool(true)
