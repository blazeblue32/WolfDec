#!/bin/sh
# Builds WolfDec and installs it for the current user (no root needed).
# Set PREFIX to install somewhere other than ~/.local.
set -e

cd "$(dirname "$0")"
prefix="${PREFIX:-$HOME/.local}"

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix"
cmake --build build --parallel
cmake --install build

# Refresh the desktop's caches so the menu entry and .wolf association show up.
update-desktop-database "$prefix/share/applications" 2>/dev/null || true
update-mime-database "$prefix/share/mime" 2>/dev/null || true

echo "Done. WolfDec is now in your application menu."
