#!/bin/bash
# Disableton iPhone helper (macOS): installs AltServer and downloads Disableton.ipa.
# Run with: curl -fsSL <raw URL of this file> | bash
set -euo pipefail

say() { printf '\n\033[1;33m%s\033[0m\n' "$1"; }

if [[ "$(uname)" != "Darwin" ]]; then
    echo "This helper is for a Mac. On Windows, follow AltStore's Windows guide instead."
    exit 1
fi
if [[ "$(sw_vers -productVersion | cut -d. -f1)" -lt 11 ]]; then
    echo "AltServer needs macOS 11 (Big Sur) or newer."
    exit 1
fi

folder="$HOME/Downloads/Disableton iPhone"
mkdir -p "$folder"

say "1/3  Downloading AltServer (the free helper that puts apps on your iPhone)..."
curl -fL --progress-bar -o "$folder/altserver.zip" https://cdn.altstore.io/file/altstore/altserver.zip
rm -rf "$folder/AltServer"
ditto -x -k "$folder/altserver.zip" "$folder/AltServer"
app="$(find "$folder/AltServer" -maxdepth 2 -name 'AltServer.app' | head -1)"
osascript -e 'tell application "AltServer" to quit' >/dev/null 2>&1 || true
rm -rf /Applications/AltServer.app
cp -R "$app" /Applications/

say "2/3  Downloading the newest Disableton for iPhone..."
curl -fL --progress-bar -o "$folder/Disableton.ipa" \
    https://github.com/MidasWall619/disableton/releases/download/ios-latest/Disableton.ipa

say "3/3  Starting AltServer..."
open -a /Applications/AltServer.app
open "$folder"

say "Done! AltServer now sits as a small icon in the menu bar, top right of your screen."
echo "Go back to the wizard page for the iPhone steps."
