#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

# Only clean if build directory doesn't exist or CMakeCache is missing
if [ ! -d "build" ] || [ ! -f "build/CMakeCache.txt" ]; then
    rm -rf build
    mkdir -p build
else
    echo "Using existing build directory (incremental build)"
fi

VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"
BUILD_TYPE="${CMAKE_BUILD_TYPE:-Debug}"
TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"

# ---------------------------------------------------------------------------
# Build mode: 1=CLI, 2=GUI, 3=dynamic lib (pybind11)
# Default: 1 (CLI). Can also be set via BUILD_MODE env var.
# ---------------------------------------------------------------------------
BUILD_MODE="${BUILD_MODE:-1}"

usage() {
    echo "Usage: $0 [--build|-b <1|2|3>] [--help|-h]"
    echo "  -b, --build <mode>   Select build mode:"
    echo "                         1 = CLI executable   (main.cpp)          [default]"
    echo "                         2 = GUI executable   (gui.cpp + raylib)"
    echo "                         3 = Dynamic library  (logger_module.cpp + pybind11)"
    echo "  -h, --help           Show this help"
    echo "Env: BUILD_MODE=<1|2|3> equivalent to --build"
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --build|-b)
            if [[ $# -lt 2 ]]; then
                echo "ERROR: --build requires a value (1, 2, or 3)" >&2
                usage
                exit 1
            fi
            BUILD_MODE="$2"
            shift 2
            ;;
        --build=*)
            BUILD_MODE="${1#*=}"
            shift
            ;;
        --help|-h)
            usage
            exit 0
            ;;
        *)
            echo "ERROR: Unknown argument: $1" >&2
            usage
            exit 1
            ;;
    esac
done

# ---------------------------------------------------------------------------
# Map numeric mode -> CMake BUILD_MODE string
# ---------------------------------------------------------------------------
case "$BUILD_MODE" in
    1) CMAKE_BUILD_MODE="CLI" ;;
    2) CMAKE_BUILD_MODE="GUI" ;;
    3) CMAKE_BUILD_MODE="LIB" ;;
    *)
        echo "ERROR: Invalid build mode: $BUILD_MODE (expected 1, 2, or 3)" >&2
        exit 1
        ;;
esac

# ---------------------------------------------------------------------------
# Platform detection
# ---------------------------------------------------------------------------
case "$(uname -s)" in
    Linux*)
        PLATFORM="linux"
        TRIPLET="${VCPKG_TARGET_TRIPLET:-x64-linux}"
        GENERATOR="Unix Makefiles"
        case "$CMAKE_BUILD_MODE" in
            CLI) EXE="build/test_log" ;;
            GUI) EXE="build/test_log_gui" ;;
            LIB) EXE="build/logger_module*.so" ;;
        esac
        ;;
    MINGW*|MSYS*|CYGWIN*)
        PLATFORM="windows"
        TRIPLET="${VCPKG_TARGET_TRIPLET:-x64-mingw-dynamic}"
        GENERATOR="MinGW Makefiles"
        case "$CMAKE_BUILD_MODE" in
            CLI) EXE="build/test_log.exe" ;;
            GUI) EXE="build/test_log_gui.exe" ;;
            LIB) EXE="build/logger_module*.pyd" ;;
        esac
        ;;
    Darwin*)
        PLATFORM="macos"
        TRIPLET="${VCPKG_TARGET_TRIPLET:-x64-osx}"
        GENERATOR="Unix Makefiles"
        case "$CMAKE_BUILD_MODE" in
            CLI) EXE="build/test_log" ;;
            GUI) EXE="build/test_log_gui" ;;
            LIB) EXE="build/logger_module*.dylib" ;;
        esac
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
echo "Building with BUILD_MODE=$CMAKE_BUILD_MODE (mode=$BUILD_MODE, target: $EXE)"

# Reconfigure cleanly when mode changes (BUILD_MODE is a cache variable)
if [ -f build/CMakeCache.txt ]; then
    CACHED_MODE="$(grep -E '^BUILD_MODE:STRING=' build/CMakeCache.txt | cut -d= -f2 || true)"
    if [ "$CACHED_MODE" != "$CMAKE_BUILD_MODE" ]; then
        echo "Build mode changed ($CACHED_MODE -> $CMAKE_BUILD_MODE); cleaning build/ ..."
        rm -rf build
    fi
fi

cmake -B build -G "$GENERATOR" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN_FILE" \
    -DVCPKG_TARGET_TRIPLET="$TRIPLET" \
    -DVCPKG_HOST_TRIPLET="$TRIPLET" \
    -DVCPKG_APPLOCAL_DEPS=ON \
    -DBUILD_MODE="$CMAKE_BUILD_MODE"

cmake --build build -j

# Final existence check
if [ "$CMAKE_BUILD_MODE" = "LIB" ]; then
    # pybind11 appends the Python ABI tag (e.g. logger_module.cpython-314-x86_64-linux-gnu.so)
    # shellcheck disable=SC2086
    MATCHED_MODULE="$(ls $EXE 2>/dev/null | head -n 1 || true)"
    if [ -z "$MATCHED_MODULE" ]; then
        echo "ERROR: No module matching $EXE was built." >&2
        exit 1
    fi
    EXE="$MATCHED_MODULE"
    echo "Generating Python type stubs..."
    BUILD_DIR="build"
    if [ -z "${PYTHON:-}" ] && [ -f "$BUILD_DIR/python_interpreter.txt" ]; then
        # strip trailing CR (CMake on Windows may write CRLF)
        PYTHON="$(tr -d '\r' < "$BUILD_DIR/python_interpreter.txt")"
    fi
    PY="${PYTHON:-python3}"
    if ! "$PY" python_stub_gen.py; then
        echo "WARNING: stub generation failed (module built OK)." >&2
    fi
else
    if [ ! -f "$EXE" ]; then
        echo "ERROR: $EXE was not built." >&2
        exit 1
    fi
fi

# ---------------------------------------------------------------------------
# LIB mode: nothing to run/check further on Linux; on Windows we still want
# DLLs next to the .pyd so Python can import it.
# ---------------------------------------------------------------------------
if [ "$CMAKE_BUILD_MODE" = "LIB" ]; then
    echo "Dynamic library built: $EXE"
    if [ "$PLATFORM" = "linux" ]; then
        echo "Import it from Python with:"
        echo "  import sys; sys.path.insert(0, 'build'); import logger_module"
    fi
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
                    cp -f "$dir/$dll" "build/"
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
# Linux/macOS: informational ldd/otool check (only for executables, not the .so/.dylib module)
# ---------------------------------------------------------------------------
if [ "$CMAKE_BUILD_MODE" != "LIB" ]; then
    if [ "$PLATFORM" = "linux" ] && command -v ldd >/dev/null 2>&1; then
        echo "Dependency check for $EXE:"
        ldd "$EXE" | grep -i "not found" && {
            echo "ERROR: Missing shared libraries." >&2
            exit 1
        } || echo "All shared libraries resolved."
    elif [ "$PLATFORM" = "macos" ] && command -v otool >/dev/null 2>&1; then
        echo "Dependency check for $EXE:"
        otool -L "$EXE" | grep -i "not found" && {
            echo "ERROR: Missing shared libraries." >&2
            exit 1
        } || echo "All shared libraries resolved."
    fi
fi