<?php

declare(strict_types=1);

echo "--- Test 1: Static Class Semantics & Reflection ---\n";

if (!extension_loaded('console')) {
    echo "FAIL: console extension not loaded\n";
    exit(1);
}

// 1. Instantiation must fail
try {
    // @phpstan-ignore-next-line
    new Console();
    echo "FAIL: Console was instantiated!\n";
    exit(1);
} catch (\Error $e) {
    echo "PASS: Cannot instantiate Console: " . $e->getMessage() . "\n";
}

// 2. Class Reflection verification
$refClass = new ReflectionClass(Console::class);
$refInterface = new ReflectionClass(ConsoleInterface::class);

echo "Console is abstract: " . ($refClass->isAbstract() ? "PASS (true)" : "FAIL (false)") . "\n";
echo "Console is final: " . ($refClass->isFinal() ? "PASS (true)" : "FAIL (false)") . "\n";
echo "Console implements ConsoleInterface: " . ($refClass->implementsInterface(ConsoleInterface::class) ? "PASS (true)" : "FAIL (false)") . "\n";

// 3. Verify all methods on Console are static
$allStatic = true;
$nonStaticMethods = [];
foreach ($refClass->getMethods() as $method) {
    if (!$method->isStatic()) {
        $allStatic = false;
        $nonStaticMethods[] = $method->getName();
    }
}

if ($allStatic) {
    echo "PASS: All " . count($refClass->getMethods()) . " methods in Console are static.\n";
} else {
    echo "FAIL: Non-static methods found: " . implode(', ', $nonStaticMethods) . "\n";
    exit(1);
}

// 4. Verify all methods in ConsoleInterface are static
$allInterfaceStatic = true;
foreach ($refInterface->getMethods() as $method) {
    if (!$method->isStatic()) {
        $allInterfaceStatic = false;
        echo "FAIL: Interface method " . $method->getName() . " is not static!\n";
    }
}
if ($allInterfaceStatic) {
    echo "PASS: All " . count($refInterface->getMethods()) . " methods in ConsoleInterface are static.\n";
}

echo "Test 1 Completed Successfully.\n";
