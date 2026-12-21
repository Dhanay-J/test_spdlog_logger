#!/usr/bin/env bash
# python_stub_gen.sh
# Generates build/logger_module.pyi using pybind11-stubgen.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

BUILD_DIR="build"
MODULE_NAME="logger_module"
STUB_FILE="$BUILD_DIR/$MODULE_NAME.pyi"
PKG_STUB="$BUILD_DIR/$MODULE_NAME/__init__.pyi"
PY="${PYTHON:-python3}"

mkdir -p "$BUILD_DIR"

# --- 1. Module must be importable (stubgen imports it to introspect) ---
if ! PYTHONPATH="$BUILD_DIR:${PYTHONPATH:-}" "$PY" -c "import $MODULE_NAME" 2>/tmp/stubgen_import_err; then
    echo "ERROR: cannot import $MODULE_NAME from $BUILD_DIR:" >&2
    cat /tmp/stubgen_import_err >&2
    echo "Check that build/${MODULE_NAME}*.so exists and its shared libs resolve." >&2
    exit 1
fi

# --- 2. pybind11-stubgen present for THIS interpreter? ---
if ! "$PY" -m pybind11_stubgen -h >/dev/null 2>&1; then
    echo "pybind11-stubgen not installed for $PY; writing hand-maintained stub." >&2
    cat > "$STUB_FILE" <<'PYI'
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
PYI
    echo "Stub file generated at $STUB_FILE"
    exit 0
fi

# --- 3. Detect stubgen major version for the right ignore flag ---
STUBGEN_VER="$("$PY" -c 'import importlib.metadata as m; print(m.version("pybind11-stubgen"))' 2>/dev/null || echo "0")"
STUBGEN_MAJOR="${STUBGEN_VER%%.*}"

IGNORE_ARGS=()
if [ "${STUBGEN_MAJOR:-0}" -ge 2 ]; then
    IGNORE_ARGS+=(--ignore-all-errors)
else
    IGNORE_ARGS+=(--ignore-invalid=all)
fi

# --- 4. Run stubgen (fail loudly on error; do NOT fall back) ---
echo "Generating stubs with pybind11-stubgen $STUBGEN_VER..."
rm -f "$STUB_FILE" "$PKG_STUB" 2>/dev/null || true

PYTHONPATH="$BUILD_DIR:${PYTHONPATH:-}" \
    "$PY" -m pybind11_stubgen "$MODULE_NAME" \
        --output-dir "$BUILD_DIR" \
        "${IGNORE_ARGS[@]}"

# --- 5. Verify output (module-style OR package-style) ---
if [ -f "$STUB_FILE" ]; then
    echo "Stub file generated at $STUB_FILE"
elif [ -f "$PKG_STUB" ]; then
    echo "Stub file generated at $PKG_STUB"
else
    echo "ERROR: stubgen ran but produced no .pyi under $BUILD_DIR." >&2
    find "$BUILD_DIR" -name "*.pyi" >&2
    exit 1
fi