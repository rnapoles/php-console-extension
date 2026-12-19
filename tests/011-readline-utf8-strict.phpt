--TEST--
readLine()/readPassword() decode UTF-8 strictly (overlong, surrogate and truncated input become U+FFFD)
--SKIPIF--
<?php
if (PHP_OS_FAMILY === 'Windows') die('skip POSIX only (reads stdin bytes)');
?>
--EXTENSIONS--
console
--STDIN--
¿Ø
√©
‚Ça
Ì†Ä
ÙêÄÄ
secret
--FILE--
<?php
for ($i = 0; $i < 5; $i++) {
    echo bin2hex(Console::readLine()), "\n";
}
echo bin2hex(Console::readPassword()), "\n";
var_dump(Console::readLine());
?>
--EXPECT--
efbfbdefbfbd
c3a9
efbfbd61
efbfbd
efbfbd
736563726574
NULL
