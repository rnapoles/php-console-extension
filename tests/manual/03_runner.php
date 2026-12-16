<?php

declare(strict_types=1);

echo "=======================================================\n";
echo " Running Static Console Test Suite\n";
echo "=======================================================\n\n";

$tests = [
    '01_static_class_instantiation.php',
    '02_static_methods_execution.php',
];

$allPassed = true;

foreach ($tests as $testFile) {
    $path = __DIR__ . '/' . $testFile;
    echo ">>> Running $testFile ...\n";
    $cmd = escapeshellarg(PHP_BINARY) . ' ' . escapeshellarg($path);
    passthru($cmd, $returnCode);
    if ($returnCode !== 0) {
        echo "FAILED with exit code $returnCode\n\n";
        $allPassed = false;
    } else {
        echo "PASSED\n\n";
    }
}

echo "=======================================================\n";
if ($allPassed) {
    echo " ALL TESTS PASSED! Static Console like C# verified.\n";
} else {
    echo " SOME TESTS FAILED.\n";
}
echo "=======================================================\n";

exit($allPassed ? 0 : 1);
