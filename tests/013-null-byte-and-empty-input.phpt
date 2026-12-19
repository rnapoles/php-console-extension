--TEST--
Null bytes are rejected where they reach C strings; empty and binary-safe inputs behave
--EXTENSIONS--
console
--FILE--
<?php
foreach (["foo\0bar", "\0", "ok\0"] as $title) {
    try {
        Console::setTitle($title);
        echo "no error\n";
    } catch (ValueError $e) {
        echo $e->getMessage(), "\n";
    }
}

// write()/writeLine() are length-based (binary safe): NUL is data, not a terminator.
ob_start();
Console::write("a\0b");
Console::writeLine("");
echo bin2hex(ob_get_clean()), "\n";

// Empty input.
ob_start();
Console::write("");
var_dump(ob_get_clean());
?>
--EXPECT--
Console::setTitle(): Argument #1 ($title) must not contain any null bytes
Console::setTitle(): Argument #1 ($title) must not contain any null bytes
Console::setTitle(): Argument #1 ($title) must not contain any null bytes
6100620a
string(0) ""
