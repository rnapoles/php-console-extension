#!/usr/bin/env sh
# Builds the PECL tarball (console-<version>.tgz) in the repository root.
# PECL needs config.m4 at the package root, so the sources are staged flat first.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT

cp -R "$root/extension/." "$stage/"
cp -R "$root/tests" "$root/samples" "$stage/"
cp "$root/README.md" "$root/package.xml" "$stage/"
find "$stage" -name .libs -type d -prune -exec rm -rf {} +

(cd "$stage" && pecl package package.xml)
cp "$stage"/*.tgz "$root/"
echo "Created: $(ls "$root"/console-*.tgz)"
