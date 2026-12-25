#!/bin/sh
# Use "sh scripts/build.sh" in a clean source checkout.
set -eu
cd "$(dirname "$0")/.."
mkdir -p out dist
os=$(uname -s)
blood pkg fetch
blood --frozen pkg fetch
blood --all-errors check
blood --frozen lint vena

case "$os" in
    Linux)
        python3 scripts/linux.py
        python3 tests/smoke.py dist/vena
        ;;
    Darwin)
        if [ "${VENA_TEST:-0}" = 1 ]; then
            BLOOD_NO_VERDICT_CACHE=1 blood --frozen test --release --timeout 90
        fi
        app=dist/Vena.app
        mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" out/Vena.iconset
        xcrun clang -fobjc-arc -framework AppKit -framework CoreGraphics scripts/icon.m -o out/vena-icon
        out/vena-icon out/Vena.iconset
        iconutil -c icns out/Vena.iconset -o "$app/Contents/Resources/Vena.icns"
        cp scripts/Info.plist "$app/Contents/Info.plist"
        blood --frozen build --release -o "$app/Contents/MacOS/Vena"
        codesign --force --sign - "$app"
        python3 tests/smoke.py "$app/Contents/MacOS/Vena"
        ;;
    *)
        echo "Use scripts/build.ps1 for Windows." >&2
        exit 1
        ;;
esac
