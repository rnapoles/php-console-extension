--TEST--
Windows: without a console (redirected output) VT mode stays off and no escape codes leak
--SKIPIF--
<?php
if (PHP_OS_FAMILY !== 'Windows') die('skip Windows only');
?>
--EXTENSIONS--
console
--FILE--
<?php
$caps = Console::getCapabilities();
var_dump($caps->color, $caps->color256, $caps->trueColor);

ob_start();
foreach (TextAttribute::cases() as $attribute) {
    Console::setAttribute($attribute, true);
    Console::setAttribute($attribute, false);
}
Console::setForegroundColor(Color::RED);
Console::setBackgroundColor(Color::BRIGHT_BLUE);
Console::resetAttributes();
Console::clearLine();
Console::clearToEndOfLine();
Console::clearToBeginningOfLine();
Console::saveCursorPosition();
Console::restoreCursorPosition();
Console::enterAlternateScreen();
Console::leaveAlternateScreen();
Console::write('plain');
$out = ob_get_clean();

var_dump($out);
var_dump(str_contains($out, "\x1b"));
?>
--EXPECT--
bool(false)
bool(false)
bool(false)
string(5) "plain"
bool(false)
