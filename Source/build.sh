#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${ZIG:=zig}"
sh dependencies.sh
# Keep the resource compiler's /fo switch intact under Git Bash.
export MSYS2_ARG_CONV_EXCL=/fo
set -- cc -target x86_64-windows-gnu -std=gnu17 -O2 -Wall -Wextra \
    -Wno-unused-function -s -Wl,--subsystem,windows

"$ZIG" rc /fo ../build/fpsworker.res fpsworker.rc
"$ZIG" "$@" fpsworker.c ../build/fpsworker.res -o ../build/AllyPadFPS.exe \
    -luser32 -lbcrypt -ladvapi32 -lshell32

"$ZIG" rc /fo ../build/app.res app.rc
"$ZIG" "$@" main.c puff.c ../build/app.res -o ../build/AllyPad_1.0.exe \
    -lws2_32 -lgdi32 -luser32 -lbcrypt -lxinput1_4 -lwinmm -liphlpapi \
    -lbthprops -lshell32 -lcrypt32 -ladvapi32 -lwinhttp -lole32 -loleaut32 -luuid -lpowrprof
