#!/usr/bin/env bash
# Builds the user's own plug-ins and copies their VST3s into DEST, the folder Disableton searches
# inside itself (disableton/include/disableton/StockPlugins.hpp). Each build workflow runs it:
#   disableton/packaging/stock_plugins.sh <DEST> [cmake args...]
set -euo pipefail

DEST="$1"
shift
WORK="${RUNNER_TEMP:-/tmp}/stock-plugins"
mkdir -p "$DEST" "$WORK"

# 3003-y (acid bass synth). Pinned so a release always holds a known build.
Y3003_REPO="https://github.com/MidasWall619/3003-y.git"
Y3003_COMMIT="c8ca9c7824fe6873e19a6c5649f7c4039c3ecf46"
if [ ! -d "$WORK/3003-y/.git" ]; then
    git init -q "$WORK/3003-y"
    git -C "$WORK/3003-y" remote add origin "$Y3003_REPO"
fi
git -C "$WORK/3003-y" fetch -q --depth 1 origin "$Y3003_COMMIT"
git -C "$WORK/3003-y" checkout -q FETCH_HEAD

cmake -S "$WORK/3003-y" -B "$WORK/3003-y/build" -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build "$WORK/3003-y/build" --config Release --target Y3003y_VST3 --parallel 4
VST3="$(find "$WORK/3003-y/build" -type d -name '3003-y.vst3' -path '*Release*' | head -1)"
test -n "$VST3" || { echo "::error::3003-y.vst3 was not built"; exit 1; }
rm -rf "$DEST/3003-y.vst3"
cp -R "$VST3" "$DEST/"

ls -la "$DEST"
