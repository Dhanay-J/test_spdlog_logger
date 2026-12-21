#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"
BUILD_TYPE="${CMAKE_BUILD_TYPE:-Debug}"
TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"

# ---------------------------------------------------------------------------
# GUI flag: accept --gui or GUI=1 (env). Default: OFF (CLI build)
# ---------------------------------------------------------------------------
ENABLE_GUI="${GUI:-0}"
for arg in "$@"; do
    case "$arg" in
        --gui|-g) ENABLE_GUI=1 ;;
        --no-gui) ENABLE_GUI=0 ;;
        --help|-h)
            echo "Usage: $0 [--gui|-g] [--no-gui]"
            echo "  --gui     Build GUI target (gui.cpp + wxWidgets)"
            echo "  --no-gui  Build CLI target (main.cpp) [default]"
            echo "Env: GUI=1 equivalent to --gui"
            exit 0
            ;;
        *)
            echo "ERROR: Unknown argument: $arg" >&2
            echo "Try: $0 --help" >&2
            exit 1
            ;;
    esac
done

if [ "$ENABLE_GUI" = "1" ]; then
    CMAKE_GUI_OPT="ON"
else
    CMAKE_GUI_OPT="OFF"
fi

# ---------------------------------------------------------------------------
# Platform detection
# ---------------------------------------------------------------------------
case "$(uname -s)" in
    Linux*)
        PLATFORM="linux"
        TRIPLET="${VCPKG_TARGET_TRIPLET:-x64-linux}"
        GENERATOR="Unix Makefiles"
        if [ "$ENABLE_GUI" = "1" ]; then
            EXE="build/test_log_gui"
        else
            EXE="build/test_log"
        fi
        ;;
    MINGW*|MSYS*|CYGWIN*)
        PLATFORM="windows"
        TRIPLET="${VCPKG_TARGET_TRIPLET:-x64-mingw-dynamic}"
        GENERATOR="MinGW Makefiles"
        if [ "$ENABLE_GUI" = "1" ]; then
            EXE="build/test_log_gui.exe"
        else
            EXE="build/test_log.exe"
        fi
        ;;
    *)
        echo "ERROR: Unsupported platform: $(uname -s)" >&2
        exit 1
        ;;
esac

# ---------------------------------------------------------------------------
# vcpkg toolchain check
# ---------------------------------------------------------------------------
if [ ! -f "$TOOLCHAIN_FILE" ]; then
    echo "ERROR: vcpkg toolchain not found at: $TOOLCHAIN_FILE" >&2
    exit 1
fi

# ---------------------------------------------------------------------------
# Windows: ensure MinGW g++ is on PATH so CMake can find it
# ---------------------------------------------------------------------------
if [ "$PLATFORM" = "windows" ]; then
    if command -v g++ >/dev/null 2>&1; then
        MINGW_BIN="$(cd "$(dirname "$(command -v g++)")" && pwd)"
        export PATH="$MINGW_BIN:$PATH"
    fi
fi

# ---------------------------------------------------------------------------
# Configure & build
# ---------------------------------------------------------------------------
echo "Building with ENABLE_GUI=$CMAKE_GUI_OPT (target: $EXE)"
cmake -B build -G "$GENERATOR" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN_FILE" \
    -DVCPKG_TARGET_TRIPLET="$TRIPLET" \
    -DVCPKG_HOST_TRIPLET="$TRIPLET" \
    -DVCPKG_APPLOCAL_DEPS=ON \
    -DENABLE_GUI="$CMAKE_GUI_OPT"

cmake --build build -j

if [ ! -f "$EXE" ]; then
    echo "ERROR: $EXE was not built." >&2
    exit 1
fi

# ---------------------------------------------------------------------------
# Windows: verify & auto-fix DLL dependencies
# ---------------------------------------------------------------------------
if [ "$PLATFORM" = "windows" ]; then
    echo "Checking DLL dependencies for $EXE..."

    check_missing_dlls() {
        if command -v objdump >/dev/null 2>&1; then
            objdump -p "$EXE" | awk '/DLL Name:/ { print $3 }' | while read -r dll; do
                if [ -f "build/$dll" ]; then
                    continue
                fi
                case "$dll" in
                    KERNEL32.DLL|USER32.DLL|ADVAPI32.DLL|SHELL32.DLL| \
                    ole32.dll|OLE32.DLL|WS2_32.DLL|msvcrt.dll| \
                    bcrypt.dll|ucrtbase.dll|api-ms-win-*)
                        continue
                        ;;
                esac
                if ! command -v "$dll" >/dev/null 2>&1; then
                    echo "$dll"
                fi
            done
        fi
    }

    MISSING=$(check_missing_dlls || true)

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

        MISSING=$(check_missing_dlls || true)
        if [ -n "$MISSING" ]; then
            echo "ERROR: Still missing DLLs:" >&2
            echo "$MISSING" >&2
            exit 1
        fi
    fi
    echo "All DLL dependencies resolved."
fi

# ---------------------------------------------------------------------------
# Linux: optionally report ldd output (informational only)
# ---------------------------------------------------------------------------
if [ "$PLATFORM" = "linux" ]; then
    if command -v ldd >/dev/null 2>&1; then
        echo "Dependency check for $EXE:"
        ldd "$EXE" | grep -i "not found" && {
            echo "ERROR: Missing shared libraries." >&2
            exit 1
        } || echo "All shared libraries resolved."
    fi
fi