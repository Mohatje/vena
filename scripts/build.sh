#!/bin/sh
# Use "sh scripts/build.sh" in a clean source checkout.
set -eu
cd "$(dirname "$0")/.."
mkdir -p out dist
os=$(uname -s)
blood pkg fetch
blood --frozen pkg fetch
blood --all-errors check
blood --frozen lint harepath

case "$os" in
    Linux)
        python3 scripts/linux.py
        python3 tests/smoke.py dist/harepath
        ;;
    Darwin)
        if [ "${HAREPATH_TEST:-0}" = 1 ]; then
            BLOOD_NO_VERDICT_CACHE=1 blood --frozen test --release --timeout 90
        fi
        app=dist/Harepath.app
        mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
        cp assets/brand/Harepath.icns "$app/Contents/Resources/Harepath.icns"
        cp scripts/Info.plist "$app/Contents/Info.plist"
        blood --frozen build --release -o "$app/Contents/MacOS/Harepath"
        codesign --force --sign - "$app"
        python3 tests/smoke.py "$app/Contents/MacOS/Harepath"
        ;;
    *)
        echo "Use scripts/build.ps1 for Windows." >&2
        exit 1
        ;;
esac
