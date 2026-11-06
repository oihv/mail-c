#!/usr/bin/env bash
set -e

# Parse flags
REBUILD_RAYLIB=0
for arg in "$@"; do
    case "$arg" in
        -r|--rebuild-raylib)
            REBUILD_RAYLIB=1
            ;;
        *)
            echo "Unknown flag: $arg" >&2
            echo "Usage: $0 [-r|--rebuild-raylib]" >&2
            exit 1
            ;;
    esac
done

# Clean logs
rm -f *.log
rm -f .log
rm -f server.log.*
rm -f client.log

# 1. Build raylib from submodule (only if needed)
RAYLIB_LIB="src/third_party/raylib/src/libraylib.a"

if [ "$REBUILD_RAYLIB" -eq 1 ] || [ ! -f "$RAYLIB_LIB" ]; then
    echo "==> Building raylib..."
    cd src/third_party/raylib/src
    if [ "$REBUILD_RAYLIB" -eq 1 ]; then
        make clean
    fi
    make PLATFORM=PLATFORM_DESKTOP
    cd - > /dev/null
else
    echo "==> Skipping raylib build (use -r to force rebuild)"
fi

# 2. Compile your programs
mkdir -p build

cflags="-g -I./src -isystem ./src/third_party/raylib/src -isystem ./src/third_party/clay -Wall -Werror -Wno-unused-function -Wno-unused-variable"
libs="-L./src/third_party/raylib/src -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lsqlite3 -lssl -lcrypto"

# gcc -g -I./src -lsqlite3 -lssl -lcrypto -Wall -Werror -Wno-unused-function src/server.c -o build/server

# Client (GUI with raylib + Clay)
gcc $cflags src/client.c $libs -o build/client

# Test
# gcc $flags src/test.c -o build/test

echo "==> Done"
