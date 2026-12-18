#!/bin/sh
set -eu
cd "$(dirname "$0")"
: "${ZIG:=zig}"
mkdir -p ../build

# These are native tests. Zig defines NDEBUG at -O1 unless we undo it.
suffix=
set -- cc -std=gnu17 -O1 -UNDEBUG
if [ "${OS:-}" = Windows_NT ]; then
    suffix=.exe
    set -- "$@" -target x86_64-windows-gnu
fi

for test in test_*.c; do
    exe="../build/${test%.c}$suffix"
    echo "$test"
    "$ZIG" "$@" "$test" -lm -o "$exe"
    "$exe"
done
