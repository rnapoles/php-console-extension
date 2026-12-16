# Installing with PIE

[PIE](https://github.com/php/pie) (PHP Installer for Extensions) is the official replacement for `pecl install`. It reads the `composer.json` in this repository (`"type": "php-ext"`), downloads the sources, builds the extension with `phpize` and installs it.

## Before you publish

Edit these placeholders:

- `composer.json`: replace `rnapoles/php-console` with your real package name, and add a `license` field.
- `package.xml` (PECL only): set the `<lead>` details and the `<license>`.

Check the file with:

```sh
composer validate
```

## Install the extension (users)

1. Install PIE: download `pie.phar` from the [PIE releases](https://github.com/php/pie/releases) and put it on your `PATH` as `pie`.
2. Install the build tools (Linux/macOS/FreeBSD): a C compiler, `make`, `autoconf` and the PHP development package (`phpize`, `php-config`).
3. Install the extension:

```sh
pie install rnapoles/php-console
```

PIE builds the extension from the `extension/` folder (set by `build-path` in `composer.json`), copies the module to your PHP extension directory and enables it. Verify:

```sh
php -m | grep console
```

Useful options:

```sh
pie install rnapoles/php-console:^0.1      # version constraint
pie install rnapoles/php-console --with-php-config=/usr/bin/php-config8.3
```

### Windows

PIE does not compile on Windows. It downloads a prebuilt `php_console-<version>-<php>-<nts|ts>-<vs>-<arch>.zip` from the GitHub release of the package, so every release needs one asset per PHP version, thread-safety mode and architecture. These can be produced with [php-windows-builder](https://github.com/php/php-windows-builder). To build locally instead, see [win32-howto.md](win32-howto.md).

## Publish a release (maintainers)

1. Push the repository to GitHub.
2. Submit it to [Packagist](https://packagist.org/packages/submit). PIE finds packages with `type: php-ext` there.
3. Create a version tag and a GitHub release, for example `v0.1.0`. The tag is the package version, so `composer.json` has no `version` field.
4. Attach the Windows binaries to the release.

## PECL (optional)

`package.xml` is included for the classic PECL channel. PECL needs `config.m4` at the package root, so use the helper script, which stages the files flat and runs `pecl package`:

```sh
./scripts/build-pecl.sh        # creates console-0.1.0.tgz
pecl install console-0.1.0.tgz
```

When you release a new version, update `<version>`, `<date>`, `<notes>` and the `<changelog>` in `package.xml`, and add any new source files to `<contents>`.
