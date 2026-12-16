--TEST--
Windows: PHP_CONSOLE_NO_VT=1 forces the legacy API (no 256-color / true-color capability)
--SKIPIF--
<?php
if (PHP_OS_FAMILY !== 'Windows') die('skip Windows only');
?>
--EXTENSIONS--
console
--ENV--
PHP_CONSOLE_NO_VT=1
--FILE--
<?php
var_dump(getenv('PHP_CONSOLE_NO_VT'));

$caps = Console::getCapabilities();
var_dump($caps->color256);
var_dump($caps->trueColor);

Console::setAttribute(TextAttribute::ITALIC, true);
Console::setAttribute(TextAttribute::ITALIC, false);
Console::resetAttributes();
echo "done\n";
?>
--EXPECT--
string(1) "1"
bool(false)
bool(false)
done
