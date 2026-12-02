#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

version=$(konsole --version | awk '{print $2}')
src=konsole-src

if [[ ! -d $src ]] || [[ $(git -C "$src" describe --tags 2>/dev/null) != "v$version" ]]; then
    echo ":: Fetching Konsole $version source (headers only)"
    rm -rf "$src"
    git clone --quiet --depth 1 --branch "v$version" https://invent.kde.org/utilities/konsole.git "$src"
fi

sed -i "s/^#define KONSOLE_VERSION .*/#define KONSOLE_VERSION \"$version\"/" compat/config-konsole.h
sed -i "s/\"Version\": \".*\"/\"Version\": \"$version\"/" src/konsole_filetree.json

echo ":: Building against Konsole $version"
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DKONSOLE_VERSION="$version" >/dev/null
cmake --build build -j"$(nproc)"

echo ":: Installing (needs sudo)"
sudo cmake --install build

echo ":: Done. Restart Konsole, enable it in Settings > Configure Konsole > Plugins,"
echo "   then toggle the panel with Ctrl+Shift+F3 or Plugins > Show File Tree."
