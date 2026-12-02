#!/usr/bin/env bash
set -euo pipefail
trap 'echo "error: install.sh failed at line $LINENO: $BASH_COMMAND" >&2' ERR

cd "$(dirname "$0")"

die() { echo "error: $*" >&2; exit 1; }

command -v konsole >/dev/null || die "konsole is not installed"
for tool in cmake git c++; do
    command -v "$tool" >/dev/null || die "'$tool' not found — install the build dependencies listed in README.md"
done

# Qt prints harmless "QThreadStorage ... destroyed" warnings on stderr when konsole exits; drop them.
version=$(konsole --version 2>/dev/null | awk '/^konsole / && !f {print $2; f=1}')
[[ -n $version ]] || die "could not determine the Konsole version"
src=konsole-src

# Find where the distro keeps Konsole's libraries: /usr/lib on Arch,
# /usr/lib/x86_64-linux-gnu (or another multiarch dir) on Debian/Parrot/Ubuntu.
lib=$(ldd "$(command -v konsole)" | awk '/libkonsoleprivate\.so/ && !f {print $3; f=1}')
[[ -n $lib ]] || die "could not find libkonsoleprivate used by konsole"
libdir=$(dirname "$(realpath "$lib")")
[[ -e $libdir/libkonsoleapp.so.$version ]] || die "$libdir/libkonsoleapp.so.$version not found"

# Konsole loads plugins from <Qt plugin dir>/konsoleplugins, which lives under the same lib dir.
plugindir=$libdir/qt6/plugins/konsoleplugins
[[ -d $(dirname "$plugindir") ]] || die "Qt 6 plugin directory $(dirname "$plugindir") not found"

if [[ ! -d $src ]] || [[ $(git -C "$src" describe --tags 2>/dev/null) != "v$version" ]]; then
    echo ":: Fetching Konsole $version source (headers only)"
    rm -rf "$src"
    git clone --quiet --depth 1 --branch "v$version" https://invent.kde.org/utilities/konsole.git "$src"
fi

sed -i "s/^#define KONSOLE_VERSION .*/#define KONSOLE_VERSION \"$version\"/" compat/config-konsole.h
sed -i "s/\"Version\": \".*\"/\"Version\": \"$version\"/" src/konsole_filetree.json

echo ":: Building against Konsole $version"
echo "   libraries: $libdir"
echo "   plugin dir: $plugindir"
# Start from a clean build dir so paths cached by an earlier run can't leak in.
rm -rf build
cmake -B build -DCMAKE_BUILD_TYPE=Release \
    -DKONSOLE_VERSION="$version" \
    -DKONSOLE_LIB_DIR="$libdir" \
    -DKONSOLE_PLUGIN_DIR="$plugindir" >/dev/null
cmake --build build -j"$(nproc)"

echo ":: Installing (needs sudo)"
sudo cmake --install build

echo ":: Done. Restart Konsole, enable it in Settings > Configure Konsole > Plugins,"
echo "   then toggle the panel with Ctrl+Shift+F3 or Plugins > Show File Tree."
