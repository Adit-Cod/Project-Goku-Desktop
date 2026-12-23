#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p dist
zig=${ZIG:-zig}
"$zig" rc /fo dist/widget.res widget.rc
"$zig" cc -target x86_64-windows-gnu -std=c++17 -DUNICODE -D_UNICODE -O2 -Wall -Wextra -fno-exceptions -fno-rtti -fno-threadsafe-statics -c src/windows.cpp -o dist/widget.o
"$zig" cc -target x86_64-windows-gnu -Wl,--subsystem,windows -s dist/widget.o dist/widget.res -lshcore -lgdiplus -lgdi32 -luser32 -lshell32 -lwinmm -ladvapi32 -lole32 -o dist/Goku3D.exe
