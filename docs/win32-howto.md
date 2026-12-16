# Building the `console` extension on Windows

A short guide to compiling `php_console.dll` with the PHP SDK and Visual Studio.

## 1. Prerequisites

| Tool | Notes |
|------|-------|
| **Visual Studio Build Tools** | Install the *Desktop development with C++* workload. The toolset must match your PHP build: **vs16** (VS 2019) for PHP 8.2/8.3, **vs17** (VS 2022) for PHP 8.4. |
| **PHP for Windows** | Zip from <https://downloads.php.net/~windows/releases/>. Pick the exact version, **x64/x86**, and **TS/NTS** you will run the extension with. |
| **PHP devel pack** | `php-devel-pack-<version>-<nts\|Win32>-<vsXX>-<arch>.zip` from the same page. It must match the PHP zip exactly. |
| **PHP SDK binary tools** | <https://github.com/php/php-sdk-binary-tools> |
| **Git** | Optional, used to clone the SDK. |

Example layout used below:

```
C:\php-sdk\                       PHP SDK
C:\php\php-8.3.x\                 PHP runtime (unzipped)
C:\php\php-8.3.x-devel-pack\      devel pack (unzipped)
C:\src\php-console-ext\           this repository
```

## 2. Open the SDK shell

```bat
git clone https://github.com/php/php-sdk-binary-tools C:\php-sdk
C:\php-sdk\phpsdk-vs16-x64.bat
```

Use the script matching your toolset and architecture (for example `phpsdk-vs17-x64.bat` for PHP 8.4 x64). All following commands run inside this shell.

## 3. Put the devel pack and PHP on `PATH`

```bat
set PATH=C:\php\php-8.3.x-devel-pack;C:\php\php-8.3.x;%PATH%
php -v
```

`phpize.bat` is provided by the devel pack. `php -v` must report the version you intend to target.

## 4. Build

The sources live in the `extension\` folder.

```bat
cd C:\src\php-console-ext\extension
phpize
configure --enable-console=shared
nmake
```

`--enable-console=shared` is required to produce a loadable DLL. Without `=shared`, `config.w32` configures a static build.

The result is written to:

```
extension\x64\Release\php_console.dll       (NTS)
extension\x64\Release_TS\php_console.dll    (TS)
```

(`x86\...` for 32-bit builds.)

## 5. Install

```bat
copy x64\Release\php_console.dll C:\php\php-8.3.x\ext\
```

Add the following line to `C:\php\php-8.3.x\php.ini`:

```ini
extension=php_console.dll
```

Check that it loads:

```bat
php -m | findstr /i console
php -r "var_dump(Console::getCapabilities());"
```

## 6. Run the tests

The PHPT tests do not need a TTY:

```bat
cd C:\src\php-console-ext\extension
php run-tests.php -P ..\tests\*.phpt
```

`run-tests.php` is copied here by `phpize`. If it is missing, take it from the php-src repository for your PHP version. Set `TEST_PHP_EXECUTABLE` to the full path of `php.exe` if needed.

To try colors, cursor movement and raw mode interactively, run the scripts in `samples\` from a real console window (Windows Terminal or `conhost`).

## Troubleshooting

- **`phpize` is not recognized**: the devel pack folder is not on `PATH`, or you are not inside the SDK shell.
- **`The specified module could not be found` when loading**: the DLL does not match PHP's TS/NTS flavor, architecture, or VS toolset. Rebuild against the matching devel pack.
- **`Unable to start`/`ZEND_MODULE_API_NO` mismatch**: the DLL was built against a different PHP minor version than the runtime. Rebuild with the matching devel pack.
- **Clean rebuild**: run `nmake clean` and `phpize --clean`, then repeat step 4.
