--TEST--
KeyEvent is a final readonly class with the documented properties
--EXTENSIONS--
console
--FILE--
<?php
$rc = new ReflectionClass('KeyEvent');
var_dump($rc->isFinal());
var_dump(array_map(fn($p) => $p->getName(), $rc->getProperties()));

$e = new KeyEvent();
var_dump($e->key, $e->char, $e->ctrl, $e->alt, $e->shift);

$e = new KeyEvent(Key::UP, null, true, false, true);
var_dump($e->key === Key::UP, $e->char, $e->ctrl, $e->alt, $e->shift);

$e = new KeyEvent(char: 'x', alt: true);
var_dump($e->key, $e->char, $e->alt);

try {
    $e->char = 'y';
} catch (Error $err) {
    echo get_class($err), ': ', $err->getMessage(), "\n";
}

var_dump(method_exists('Console', 'readEvent'));
var_dump((new ReflectionClass('ConsoleInterface'))->hasMethod('readEvent'));
?>
--EXPECT--
bool(true)
array(5) {
  [0]=>
  string(3) "key"
  [1]=>
  string(4) "char"
  [2]=>
  string(4) "ctrl"
  [3]=>
  string(3) "alt"
  [4]=>
  string(5) "shift"
}
NULL
NULL
bool(false)
bool(false)
bool(false)
bool(true)
NULL
bool(true)
bool(false)
bool(true)
NULL
string(1) "x"
bool(true)
Error: Cannot modify readonly property KeyEvent::$char
bool(true)
bool(true)
