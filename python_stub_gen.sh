#!/usr/bin/env bash
# python_stub_gen.sh
# Generates build/logger_module.pyi using pybind11-stubgen.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

BUILD_DIR="build"
MODULE_NAME="logger_module"
STUB_FILE="$BUILD_DIR/$MODULE_NAME.pyi"

mkdir -p "$BUILD_DIR"

# --- Option 1: pybind11-stubgen (preferred) ---
if python -m pybind11_stubgen --version >/dev/null 2>&1; then
    echo "Generating stubs with pybind11-stubgen..."
    # Add build/ to PYTHONPATH so the compiled extension is importable.
    PYTHONPATH="$BUILD_DIR:${PYTHONPATH:-}" \
        python -m pybind11_stubgen "$MODULE_NAME" \
            --output-dir "$BUILD_DIR" \
            --no-setup-py \
            --ignore-invalid=all
    if [ -f "$STUB_FILE" ]; then
        echo "Stub file generated at $STUB_FILE"
        exit 0
    fi
    echo "WARNING: pybind11-stubgen produced no output; falling back." >&2
fi

# --- Option 2: hand-written fallback (must be kept in sync with bindings.cpp) ---
echo "pybind11-stubgen not found; writing hand-maintained stub."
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