--TEST--
ConsoleCapabilities is a final readonly class with the documented properties
--EXTENSIONS--
console
--FILE--
<?php
$caps = Console::getCapabilities();
var_dump($caps instanceof ConsoleCapabilities);
var_dump(is_bool($caps->color));
var_dump(is_bool($caps->color256));
var_dump(is_bool($caps->trueColor));
var_dump(is_bool($caps->unicode));
var_dump(is_bool($caps->mouse));
var_dump(is_bool($caps->alternateScreen));
var_dump(is_bool($caps->cursor));
var_dump(is_bool($caps->textAttributes));
var_dump(is_bool($caps->rawMode));

try {
    $caps->color = true;
    echo "FAIL: readonly not enforced\n";
} catch (\Error $e) {
    echo "OK: " . $e->getMessage() . "\n";
}
?>
--EXPECTF--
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
OK: %s
