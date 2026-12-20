#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"
TRIPLET="${VCPKG_TARGET_TRIPLET:-x64-mingw-dynamic}"
BUILD_TYPE="${CMAKE_BUILD_TYPE:-Debug}"
TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"

if [ ! -f "$TOOLCHAIN_FILE" ]; then
    echo "ERROR: vcpkg toolchain not found at: $TOOLCHAIN_FILE" >&2
    exit 1
fi

if command -v g++ >/dev/null 2>&1; then
    MINGW_BIN="$(cd "$(dirname "$(command -v g++)")" && pwd)"
    export PATH="$MINGW_BIN:$PATH"
fi

cmake -B build -G "MinGW Makefiles" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN_FILE" \
    -DVCPKG_TARGET_TRIPLET="$TRIPLET" \
    -DVCPKG_HOST_TRIPLET="$TRIPLET" \
    -DVCPKG_APPLOCAL_DEPS=ON

cmake --build build -j

EXE="build/test_log.exe"
if [ ! -f "$EXE" ]; then
    echo "ERROR: $EXE was not built." >&2
    exit 1
fi

check_missing_dlls() {
    ldd "$EXE" | awk '/not found/ { print $1 }'
}

if command -v ldd >/dev/null 2>&1; then
    echo "Checking DLL dependencies for $EXE..."
    MISSING=$(check_missing_dlls)

    if [ -n "$MISSING" ]; then
        echo "Missing DLLs detected; attempting auto-fix from vcpkg & MinGW..."
        SEARCH_DIRS=(
            "$VCPKG_ROOT/installed/$TRIPLET/debug/bin"
            "$VCPKG_ROOT/installed/$TRIPLET/bin"
            "${MINGW_BIN:-}"
        )
        for dll in $MISSING; do
            for dir in "${SEARCH_DIRS[@]}"; do
                if [ -n "$dir" ] && [ -f "$dir/$dll" ]; then
                    cp -u "$dir/$dll" "build/"
                    echo "  Copied $dll from $dir"
                    break
                fi
            done
        done

        MISSING=$(check_missing_dlls)
        if [ -n "$MISSING" ]; then
            echo "ERROR: Still missing DLLs:" >&2
            echo "$MISSING" >&2
            exit 1
        fi
    fi
    echo "All DLL dependencies resolved."
fi