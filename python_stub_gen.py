#!/usr/bin/env python3
"""
stub_gen.py
Generates build/logger_module.pyi using pybind11-stubgen.

Python port of python_stub_gen.sh. Handles:
  - interpreter resolution (PYTHON env -> build/python_interpreter.txt -> default)
  - Windows ABI check: interpreter's EXT_SUFFIX must match a .pyd in build/
  - Windows DLL search dirs via os.add_dll_directory (Python 3.8+ ignores PATH)
  - running pybind11-stubgen (or writing a hand-maintained stub if absent)
"""

from __future__ import annotations

import os
import subprocess
import sys
import sysconfig
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
BUILD_DIR = SCRIPT_DIR / "build"
MODULE_NAME = "logger_module"
STUB_FILE = BUILD_DIR / f"{MODULE_NAME}.pyi"
PKG_STUB = BUILD_DIR / MODULE_NAME / "__init__.pyi"
INTERPRETER_FILE = BUILD_DIR / "python_interpreter.txt"

HAND_MAINTAINED_STUB = """\
# Hand-maintained stub for logger_module.
# Keep in sync with python/bindings.cpp.
from typing import List

def initialize_logging() -> None: ...
def get_logs(max_items: int = 200) -> List[str]: ...
def clear_logs() -> None: ...
def get_dropped_count() -> int: ...
def log_hello(num: int = 0) -> None: ...

class Application:
    def __init__(self) -> None: ...
    def start(self) -> None: ...
    def stop(self) -> None: ...
    def process(self, value: int) -> None: ...
    def is_running(self) -> bool: ...
    def get_logs(self) -> List[str]: ...
"""


def is_windows() -> bool:
    return sys.platform == "win32"


def resolve_interpreter() -> str:
    """Pick the interpreter that built the module.

    Precedence:
      1. $PYTHON (explicit override)
      2. build/python_interpreter.txt (written by CMake at configure time)
      3. platform default (python3.14 on Windows, python3 elsewhere)
    """
    if os.environ.get("PYTHON"):
        return os.environ["PYTHON"]

    if INTERPRETER_FILE.is_file():
        # strip trailing CR (CMake on Windows may write CRLF)
        raw = INTERPRETER_FILE.read_text(encoding="utf-8", errors="replace")
        path = raw.strip()
        if path:
            return path

    if is_windows():
        # prefer the MSYS2 MinGW Python if present
        for cand in (r"C:\msys64\mingw64\bin\python3.14.exe",
                     r"C:\msys64\mingw64\bin\python3.exe"):
            if Path(cand).is_file():
                return cand
        return "python3.14"
    return "python3"


def ensure_running_under(target: str) -> None:
    """Re-exec this script under `target` if we aren't already.

    This guarantees the import + stubgen steps run with the interpreter that
    built the .pyd, regardless of which `python` the user invoked.
    """
    try:
        current = Path(sys.executable).resolve()
        want = Path(target).resolve()
    except OSError:
        return  # couldn't resolve; let the caller proceed

    if current == want:
        return

    # Re-exec with the target interpreter, preserving args and passing a flag
    # so we don't loop.
    env = os.environ.copy()
    env["_STUB_GEN_REEXEC"] = "1"
    if env.get("_STUB_GEN_REEXEC") == "1":
        # Already re-exec'd once and still not matching; proceed anyway.
        return
    os.execve(str(want), [str(want), str(Path(__file__).resolve()), *sys.argv[1:]], env)


def register_dll_dirs() -> None:
    """Register DLL search dirs on Windows (Python 3.8+ ignores PATH)."""
    if not is_windows():
        return
    interp_dir = Path(sys.executable).resolve().parent
    for d in (BUILD_DIR, interp_dir, Path(r"C:\msys64\mingw64\bin")):
        if d.is_dir():
            try:
                os.add_dll_directory(str(d))
            except (OSError, AttributeError):
                pass


def check_abi_windows() -> None:
    """The interpreter's EXT_SUFFIX must match a .pyd in build/."""
    if not is_windows():
        return
    ext_suffix = sysconfig.get_config_var("EXT_SUFFIX") or ""
    if not ext_suffix:
        raise SystemExit("ERROR: could not query EXT_SUFFIX")
    expected = BUILD_DIR / f"{MODULE_NAME}{ext_suffix}"
    if expected.is_file():
        return

    built = sorted(str(p) for p in BUILD_DIR.glob(f"{MODULE_NAME}*.pyd"))
    lines = [
        "ERROR: ABI mismatch.",
        f"  Interpreter: {sys.executable}",
        f"  EXT_SUFFIX:  {ext_suffix}",
        f"  Expected:    {expected} (not found)",
        "  Built files:",
        (f"    {p}" for p in built) or "    (none)",
        "The .pyd was built for a different Python ABI than this interpreter.",
        f"Re-run CMake with -DPython_EXECUTABLE=<the MSYS2 MinGW python>, or run:",
        f"  PYTHON=/mingw64/bin/python3.14.exe {Path(__file__).name}",
    ]
    raise SystemExit("\n".join(lines))


def import_check() -> None:
    """Import the module the way main.py does; fail with the real traceback."""
    register_dll_dirs()
    sys.path.insert(0, str(BUILD_DIR))
    try:
        __import__(MODULE_NAME)
    except Exception as exc:  # noqa: BLE001 - surface the real error
        hint_lines = [
            f"ERROR: cannot import {MODULE_NAME} from {BUILD_DIR} using {sys.executable}:",
            f"{type(exc).__name__}: {exc}",
        ]
        if is_windows():
            hint_lines += [
                "",
                "If this says ModuleNotFoundError, a DLL is likely missing.",
                "Diagnose the real load error with:",
                f'  "{sys.executable}" -c "import ctypes, os, glob; '
                f'[os.add_dll_directory(d) for d in (r\'{BUILD_DIR}\', '
                f'r\'{Path(sys.executable).parent}\', r\'C:\\msys64\\mingw64\\bin\') '
                f'if os.path.isdir(d)]; '
                f'ctypes.WinDLL(next(iter(glob.glob(r\'{BUILD_DIR}\\{MODULE_NAME}*.pyd\'))))"',
                f"Check that {BUILD_DIR}/{MODULE_NAME}*.pyd exists and matches this "
                f"Python's ABI, and that python3XX.dll + libspdlogd.dll + libfmtd.dll "
                f"+ MinGW runtime resolve.",
            ]
        elif sys.platform == "darwin":
            hint_lines += [f"Check that {BUILD_DIR}/{MODULE_NAME}*.dylib exists and "
                           "its shared libs resolve (otool -L)."]
        else:
            hint_lines += [f"Check that {BUILD_DIR}/{MODULE_NAME}*.so exists and "
                           "its shared libs resolve (ldd)."]
        raise SystemExit("\n".join(hint_lines))


def stubgen_available() -> bool:
    try:
        import pybind11_stubgen  # noqa: F401
        return True
    except ImportError:
        return False


def stubgen_version() -> str:
    try:
        from importlib.metadata import version
        return version("pybind11-stubgen")
    except Exception:  # noqa: BLE001
        return "0"


def write_hand_stub() -> None:
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    STUB_FILE.write_text(HAND_MAINTAINED_STUB, encoding="utf-8")
    print(f"Stub file generated at {STUB_FILE}")


def run_stubgen() -> None:
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    # clean previous outputs
    for p in (STUB_FILE, PKG_STUB):
        try:
            p.unlink()
        except FileNotFoundError:
            pass

    ver = stubgen_version()
    major = int(ver.split(".")[0]) if ver and ver[0].isdigit() else 0
    ignore = ["--ignore-all-errors"] if major >= 2 else ["--ignore-invalid=all"]

    print(f"Generating stubs with pybind11-stubgen {ver}...")
    # Register DLL dirs and run stubgen in-process. pybind11_stubgen's main()
    # accepts argv-style args.
    register_dll_dirs()
    sys.path.insert(0, str(BUILD_DIR))
    os.environ["PYTHONPATH"] = f"{BUILD_DIR}{os.pathsep}{os.environ.get('PYTHONPATH', '')}"

    from pybind11_stubgen import main as stubgen_main  # type: ignore

    argv = [MODULE_NAME, "--output-dir", str(BUILD_DIR), *ignore]
    old_argv = sys.argv
    sys.argv = ["pybind11-stubgen", *argv]
    try:
        rc = stubgen_main()
    finally:
        sys.argv = old_argv
    if rc not in (None, 0):
        raise SystemExit(f"ERROR: pybind11-stubgen exited with {rc}")


def verify_output() -> None:
    if STUB_FILE.is_file():
        print(f"Stub file generated at {STUB_FILE}")
    elif PKG_STUB.is_file():
        print(f"Stub file generated at {PKG_STUB}")
    else:
        found = sorted(str(p) for p in BUILD_DIR.rglob("*.pyi"))
        raise SystemExit(
            "ERROR: stubgen ran but produced no .pyi under build/.\n"
            + ("\n".join(found) or "  (none found)")
        )


def main() -> int:
    target = resolve_interpreter()
    ensure_running_under(target)

    BUILD_DIR.mkdir(parents=True, exist_ok=True)

    check_abi_windows()
    import_check()

    if not stubgen_available():
        print(
            f"pybind11-stubgen not installed for {sys.executable}; "
            "writing hand-maintained stub.",
            file=sys.stderr,
        )
        write_hand_stub()
        return 0

    run_stubgen()
    verify_output()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())