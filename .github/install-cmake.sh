#!/bin/sh
# Installs the CMake that CI builds with into /usr/local (run as root), from
# Kitware's release. Not apt's: the images' Debian stays on an old CMake (3.31
# in gcc:16), so CI missed that CMake 4.5 broke native builds (fixed in 1.9.1).
#
# To update: change the version and both sums, which are in
# https://github.com/Kitware/CMake/releases/download/v<version>/cmake-<version>-SHA-256.txt
set -eu

version=4.5.2
case "$(uname -m)" in
  x86_64)  arch=x86_64;  sha256=0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a ;;
  aarch64) arch=aarch64; sha256=293b43e1be5c99147cdbe5eac3b217991df9da70657f45f04bf017d809faf553 ;;
  *) echo "install-cmake.sh: no CMake for $(uname -m)" >&2; exit 1 ;;
esac

name=cmake-$version-linux-$arch
archive=$(mktemp)
trap 'rm -f "$archive"' EXIT
curl -fsSL --retry 3 -o "$archive" "https://github.com/Kitware/CMake/releases/download/v$version/$name.tar.gz"
echo "$sha256  $archive" | sha256sum -c - > /dev/null
tar -xzf "$archive" -C /usr/local --strip-components=1 --no-same-owner "$name/bin" "$name/share"

# The cmake that the next steps find must be this one, not another in PATH.
found=$(cmake --version | head -n 1)
echo "$found ($(command -v cmake))"
[ "$found" = "cmake version $version" ] || { echo "install-cmake.sh: expected $version" >&2; exit 1; }
