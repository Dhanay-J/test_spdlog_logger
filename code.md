Project Path: test_spdlog_logger

Source Tree:

```txt
test_spdlog_logger
├── CMakeLists.txt
├── README.md
├── build
├── build.sh
├── code.md
├── gui.cpp
├── logger_module.cpp
├── main.cpp
└── main.py

```

`CMakeLists.txt`:

```txt
cmake_minimum_required(VERSION 3.16)
project(test_log CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Build mode: CLI | GUI | LIB
# Default: CLI
# ---------------------------------------------------------------------------
set(BUILD_MODE "CLI" CACHE STRING "Build mode: CLI, GUI, or LIB")
set_property(CACHE BUILD_MODE PROPERTY STRINGS CLI GUI LIB)

if(NOT BUILD_MODE MATCHES "^(CLI|GUI|LIB)$")
    message(FATAL_ERROR "BUILD_MODE must be CLI, GUI, or LIB (got: '${BUILD_MODE}')")
endif()

find_package(spdlog CONFIG REQUIRED)

if(BUILD_MODE STREQUAL "CLI")
    add_executable(test_log main.cpp)
    target_link_libraries(test_log PRIVATE spdlog::spdlog)
    set(TARGET_NAME test_log)
    set(TARGET_IS_MODULE FALSE)

elseif(BUILD_MODE STREQUAL "GUI")
    find_package(wxWidgets CONFIG REQUIRED)
    add_executable(test_log_gui gui.cpp)
    target_link_libraries(test_log_gui PRIVATE spdlog::spdlog wx::core wx::base)
    set(TARGET_NAME test_log_gui)
    set(TARGET_IS_MODULE FALSE)

elseif(BUILD_MODE STREQUAL "LIB")
    find_package(pybind11 CONFIG REQUIRED)
    pybind11_add_module(logger_module logger_module.cpp)
    target_link_libraries(logger_module PRIVATE spdlog::spdlog)
    set(TARGET_NAME logger_module)
    set(TARGET_IS_MODULE TRUE)
endif()

# ---------------------------------------------------------------------------
# Windows-only runtime deployment (vcpkg DLLs + MinGW runtime DLLs)
# Skipped for LIB mode on Linux; still applied on Windows so the .pyd can
# be imported by Python.
# ---------------------------------------------------------------------------
if(WIN32)
    set(_vcpkg_installed "${VCPKG_INSTALLED_DIR}")
    if(NOT _vcpkg_installed AND DEFINED _VCPKG_INSTALLED_DIR)
        set(_vcpkg_installed "${_VCPKG_INSTALLED_DIR}")
    endif()
    if(NOT _vcpkg_installed AND DEFINED CMAKE_TOOLCHAIN_FILE)
        get_filename_component(_tc_dir "${CMAKE_TOOLCHAIN_FILE}" DIRECTORY)
        get_filename_component(_vcpkg_root "${_tc_dir}/../.." ABSOLUTE)
        if(EXISTS "${_vcpkg_root}/installed")
            set(_vcpkg_installed "${_vcpkg_root}/installed")
        endif()
    endif()

    if(_vcpkg_installed AND DEFINED VCPKG_TARGET_TRIPLET)
        set(_rel_bin "${_vcpkg_installed}/${VCPKG_TARGET_TRIPLET}/bin")
        set(_dbg_bin "${_vcpkg_installed}/${VCPKG_TARGET_TRIPLET}/debug/bin")

        set(_dll_dirs "")
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            if(EXISTS "${_dbg_bin}")
                list(APPEND _dll_dirs "${_dbg_bin}")
            endif()
            if(EXISTS "${_rel_bin}")
                list(APPEND _dll_dirs "${_rel_bin}")
            endif()
        else()
            if(EXISTS "${_rel_bin}")
                list(APPEND _dll_dirs "${_rel_bin}")
            endif()
            if(EXISTS "${_dbg_bin}")
                list(APPEND _dll_dirs "${_dbg_bin}")
            endif()
        endif()

        set(_vcpkg_dlls "")
        foreach(_dir IN LISTS _dll_dirs)
            file(GLOB _found "${_dir}/*.dll")
            list(APPEND _vcpkg_dlls ${_found})
        endforeach()

        if(_vcpkg_dlls)
            add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${_vcpkg_dlls}
                    $<TARGET_FILE_DIR:${TARGET_NAME}>
                COMMENT "Copying vcpkg runtime DLLs (${CMAKE_BUILD_TYPE}) next to ${TARGET_NAME}"
            )
        endif()
    endif()
endif()

# ---------------------------------------------------------------------------
# MinGW-specific runtime DLLs (only when building with MinGW, not MSVC)
# ---------------------------------------------------------------------------
if(MINGW)
    get_filename_component(_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(_mingw_runtime_dlls
        "${_mingw_bin}/libgcc_s_seh-1.dll"
        "${_mingw_bin}/libstdc++-6.dll"
        "${_mingw_bin}/libwinpthread-1.dll"
    )
    set(_existing_mingw_dlls "")
    foreach(_dll IN LISTS _mingw_runtime_dlls)
        if(EXISTS "${_dll}")
            list(APPEND _existing_mingw_dlls "${_dll}")
        endif()
    endforeach()

    if(_existing_mingw_dlls)
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${_existing_mingw_dlls}
                $<TARGET_FILE_DIR:${TARGET_NAME}>
            COMMENT "Copying MinGW runtime DLLs next to ${TARGET_NAME}"
        )
    endif()
endif()

# ---------------------------------------------------------------------------
# Linux: nothing special needed — binaries/modules link against system/vcpkg libs.
# ---------------------------------------------------------------------------
```
`README.md`:

```md
# Setup
```bash
git clone https://github.com/Dhanay-J/test_spdlog_logger.git
cd test_spdlog_logger
chmod +x build.sh
```

## Build options
```bash
# CLI (default)
./build.sh
./build.sh --build 1
./build.sh -b 1

# GUI (wxWidgets)
./build.sh --build 2
./build.sh -b 2

# Dynamic library (pybind11 module)
./build.sh --build 3
./build.sh -b 3

# Via env var
BUILD_MODE=3 ./build.sh

# Help
./build.sh --help
```

## Deps
* cmake
* vcpkg

```
`build.sh`:

```sh
#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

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
    echo "                         2 = GUI executable   (gui.cpp + wxWidgets)"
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
    MATCHED_MODULE="$(ls $EXE 2>/dev/null | head -n 1 || true)"
    if [ -z "$MATCHED_MODULE" ]; then
        echo "ERROR: No module matching $EXE was built." >&2
        exit 1
    fi
    EXE="$MATCHED_MODULE"   # keep the real path for later messages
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
# Linux: informational ldd check (only for executables, not the .so module)
# ---------------------------------------------------------------------------
if [ "$PLATFORM" = "linux" ] && [ "$CMAKE_BUILD_MODE" != "LIB" ]; then
    if command -v ldd >/dev/null 2>&1; then
        echo "Dependency check for $EXE:"
        ldd "$EXE" | grep -i "not found" && {
            echo "ERROR: Missing shared libraries." >&2
            exit 1
        } || echo "All shared libraries resolved."
    fi
fi
```
`gui.cpp`:

```cpp
#include <wx/wx.h>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/base_sink.h>
#include <mutex>

// Custom sink: forwards spdlog logs to wxTextCtrl
class WxLogSink : public spdlog::sinks::base_sink<std::mutex>
{
public:
    explicit WxLogSink(wxTextCtrl *target) : textCtrl_(target) {}

protected:
    void sink_it_(const spdlog::details::log_msg &msg) override
    {
        spdlog::memory_buf_t formatted;
        formatter_->format(msg, formatted);
        wxString text = wxString::FromUTF8(formatted.data(), formatted.size());

        // Cross-thread safety: wxWidgets UI updates must occur on main thread
        wxTheApp->CallAfter([this, text]()
                            { textCtrl_->AppendText(text + "\n"); });
    }

    void flush_() override {}

private:
    wxTextCtrl *textCtrl_;
};

class MyApp : public wxApp
{
public:
    bool OnInit() override
    {
        auto *frame = new wxFrame(nullptr, wxID_ANY, "spdlog GUI Demo",
                                  wxDefaultPosition, wxSize(600, 400));
        auto *textCtrl = new wxTextCtrl(frame, wxID_ANY, "",
                                        wxDefaultPosition, wxDefaultSize,
                                        wxTE_MULTILINE | wxTE_READONLY);

        // Create custom sink and set as default logger
        auto sink = std::make_shared<WxLogSink>(textCtrl);
        auto logger = std::make_shared<spdlog::logger>("gui_logger", sink);
        spdlog::set_default_logger(logger);

        // Log output will now appear in the GUI
        spdlog::info("hello world {}", 42);
        spdlog::warn("This is a warning");
        spdlog::error("Something went wrong");

        frame->Show();
        return true;
    }
};

wxIMPLEMENT_APP(MyApp);
```
`logger_module.cpp`:

```cpp
#include <pybind11/pybind11.h>
#include <pybind11/functional.h>
#include "spdlog/spdlog.h"
#include "spdlog/sinks/base_sink.h"
#include <mutex>

namespace py = pybind11;

class PyCallbackSink : public spdlog::sinks::base_sink<std::mutex>
{
public:
    explicit PyCallbackSink(std::function<void(const std::string &)> cb)
        : cb_(std::move(cb)) {}

protected:
    void sink_it_(const spdlog::details::log_msg &msg) override
    {
        // Key: skip callback when interpreter is finalizing
        if (Py_IsInitialized() == 0)
        {
            return;
        }
#if PY_VERSION_HEX >= 0x030D0000
        if (Py_IsFinalizing())
        {
            return;
        }
#else
        if (_Py_IsFinalizing())
        {
            return;
        }
#endif

        spdlog::memory_buf_t formatted;
        formatter_->format(msg, formatted);
        std::string line(formatted.data(), formatted.size());
        cb_(line);
    }
    void flush_() override {}

private:
    std::function<void(const std::string &)> cb_;
};

void set_log_callback(std::function<void(const std::string &)> cb)
{
    auto sink = std::make_shared<PyCallbackSink>(std::move(cb));
    auto logger = std::make_shared<spdlog::logger>("gui", sink);
    spdlog::set_default_logger(logger);
}

void log_hello(int num)
{
    spdlog::info("hello world {}", num);
    spdlog::default_logger()->flush();
}

void clear_log_callback()
{
    // Called from Python while the GIL is still available.

    auto replacement = std::make_shared<spdlog::logger>(
        "shutdown");

    // Replace the logger that owns the Python callback.
    // This releases the old logger and its sink.
    spdlog::set_default_logger(replacement);
}

PYBIND11_MODULE(logger_module, m)
{
    m.def("set_log_callback", &set_log_callback);
    m.def("log_hello", &log_hello, py::arg("num") = 0);
    m.def("clear_log_callback", &clear_log_callback);
}
```
`main.cpp`:

```cpp
#include "spdlog/spdlog.h"
#include "spdlog/sinks/stdout_color_sinks.h"

int main(int argc, char* argv[]) {
    // Create a colored console logger and register it as the default logger
    auto console = spdlog::stdout_color_mt("console");
    spdlog::set_default_logger(console);

    const char* arg1 = (argc > 1) ? argv[1] : "world";
    int num = std::atoi(arg1);

    spdlog::info("hello world {}", num);

    // Optional: flush to ensure output is visible before exit
    spdlog::default_logger()->flush();

    return 0;
}
```
`main.py`:

```py
# import sys
# sys.path.insert(0, 'build')
# import logger_module
# logger_module.log_hello(42)

import sys
import tkinter as tk
from tkinter import scrolledtext

# Make the compiled module importable
sys.path.insert(0, "build")
import logger_module


class LoggerGUI:
    def __init__(self, root: tk.Tk):
        self.root = root
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.title("spdlog Tkinter Demo")
        root.geometry("640x420")

        # Log output area
        self.log_area = scrolledtext.ScrolledText(
            root, wrap=tk.WORD, state=tk.DISABLED, height=15
        )
        self.log_area.pack(fill=tk.BOTH, expand=True, padx=8, pady=8)

        # Input + button row
        frame = tk.Frame(root)
        frame.pack(fill=tk.X, padx=8, pady=(0, 8))

        tk.Label(frame, text="Number:").pack(side=tk.LEFT)
        self.num_entry = tk.Entry(frame, width=10)
        self.num_entry.insert(0, "42")
        self.num_entry.pack(side=tk.LEFT, padx=(4, 8))

        tk.Button(frame, text="Log", command=self.on_log).pack(side=tk.LEFT)
        tk.Button(frame, text="Clear", command=self.clear_log).pack(side=tk.LEFT, padx=(4, 0))

        # Register the Python callback sink with spdlog
        logger_module.set_log_callback(self.append_log)

    def append_log(self, line: str):
        """Called from C++ for every spdlog message."""
        # Safe here because log_hello() is invoked on the main thread.
        self.log_area.configure(state=tk.NORMAL)
        self.log_area.insert(tk.END, line + "\n")
        self.log_area.see(tk.END)
        self.log_area.configure(state=tk.DISABLED)

    def clear_log(self):
        self.log_area.configure(state=tk.NORMAL)
        self.log_area.delete("1.0", tk.END)
        self.log_area.configure(state=tk.DISABLED)

    def on_log(self):
        try:
            num = int(self.num_entry.get())
        except ValueError:
            num = 0
        # This calls into C++ -> spdlog -> PyCallbackSink -> append_log()
        logger_module.log_hello(num)
    
    def close(self):
        logger_module.clear_log_callback()
        self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    
    LoggerGUI(root)
    root.mainloop()
```