#!/bin/sh
set -eu
cd "$(dirname "$0")"

if [ "$(uname -s)" != Darwin ]; then
    printf '%s\n' 'Build this target on macOS with Xcode or the Command Line Tools.' >&2
    exit 1
fi

app="dist/Goku 3D.app"
resources="$app/Contents/Resources"
exe="$app/Contents/MacOS/Goku3D"
archive="dist/Goku3D-macOS-universal.zip"
mkdir -p "$resources" "$app/Contents/MacOS"

cp macos/Info.plist "$app/Contents/Info.plist"
cp macos/Goku.icns assets/adult.mesh assets/*.wav "$resources/"
xcrun --sdk macosx clang++ -arch arm64 -arch x86_64 -mmacosx-version-min=13.0 \
    -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter -fobjc-arc \
    src/macos.mm -framework AppKit -framework CoreGraphics -framework ServiceManagement \
    -o "$exe"

lipo "$exe" -verify_arch arm64 x86_64
lipo "$exe" -archs
plutil -lint "$app/Contents/Info.plist"
codesign --force --sign "${GOKU_SIGN_IDENTITY:--}" "$app"
codesign --verify --strict "$app"
"$exe" --smoke-test
if [ -f "$archive" ]; then
    # Write the rebuilt bundle to a fresh ZIP rather than updating stale entries.
    archive_temp="$(mktemp -d dist/goku-zip.XXXXXX)/Goku3D-macOS-universal.zip"
    ditto -c -k --keepParent --sequesterRsrc "$app" "$archive_temp"
    mv "$archive_temp" "$archive"
    rmdir "$(dirname "$archive_temp")"
else
    ditto -c -k --keepParent --sequesterRsrc "$app" "$archive"
fi
unzip -tq "$archive"
printf 'Built %s\n' "$archive"
