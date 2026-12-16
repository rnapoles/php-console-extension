--TEST--
write()/writeLine() emit exactly the given text (no TTY required)
--EXTENSIONS--
console
--FILE--
<?php
Console::write("hello");
Console::writeLine(" world");
Console::write("done");
?>
--EXPECT--
hello world
done
