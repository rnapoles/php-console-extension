--TEST--
readLine(): empty lines, empty input and EOF
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip POSIX only (reads stdin bytes)');
?>
--EXTENSIONS--
console
--STDIN--

abc
--FILE--
<?php
var_dump(Console::readLine());
var_dump(Console::readLine());
var_dump(Console::readLine());
var_dump(Console::readPassword());
?>
--EXPECT--
string(0) ""
string(3) "abc"
NULL
NULL
