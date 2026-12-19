--TEST--
KeyEvent / ConsoleCapabilities: construction failure paths and serialization are safe
--EXTENSIONS--
console
--FILE--
<?php
declare(strict_types=1);

$bad = [
    fn() => new KeyEvent("x"),
    fn() => new KeyEvent(Color::RED),
    fn() => new KeyEvent(null, 5),
    fn() => new KeyEvent(null, null, 1),
    fn() => new KeyEvent(Key::UP, "a", false, false, false, true),
];
foreach ($bad as $i => $f) {
    try {
        $f();
        echo "$i: no error\n";
    } catch (Throwable $e) {
        echo "$i: ", get_class($e), ": ", $e->getMessage(), "\n";
    }
}

// Object created without running the constructor: properties are uninitialized.
$e = (new ReflectionClass('KeyEvent'))->newInstanceWithoutConstructor();
try { var_dump($e->key); } catch (Error $err) { echo $err->getMessage(), "\n"; }

// Constructor invoked a second time must not overwrite readonly state.
$k = new KeyEvent(Key::UP, null, true);
try { $k->__construct(Key::DOWN); } catch (Error $err) { echo $err->getMessage(), "\n"; }
var_dump($k->key === Key::UP, $k->ctrl);

// Value objects cannot be (un)serialized into arbitrary state.
foreach ([fn() => serialize($k), fn() => unserialize('O:8:"KeyEvent":0:{}'),
          fn() => serialize(Console::getCapabilities())] as $f) {
    try { $f(); echo "no error\n"; } catch (Exception $ex) { echo $ex->getMessage(), "\n"; }
}
?>
--EXPECT--
0: TypeError: KeyEvent::__construct(): Argument #1 ($key) must be of type ?Key, string given
1: TypeError: KeyEvent::__construct(): Argument #1 ($key) must be of type ?Key, Color given
2: TypeError: KeyEvent::__construct(): Argument #2 ($char) must be of type ?string, int given
3: TypeError: KeyEvent::__construct(): Argument #3 ($ctrl) must be of type bool, int given
4: ArgumentCountError: KeyEvent::__construct() expects at most 5 arguments, 6 given
Typed property KeyEvent::$key must not be accessed before initialization
Cannot modify readonly property KeyEvent::$key
bool(true)
bool(true)
Serialization of 'KeyEvent' is not allowed
Unserialization of 'KeyEvent' is not allowed
Serialization of 'ConsoleCapabilities' is not allowed
