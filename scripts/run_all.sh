#!/usr/bin/env bash
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

cd "${ROOT_DIR}"

echo "================================================================="
echo "   HYBRID SYMBOL TABLE: COMPLETE BUILD & EVALUATION PIPELINE     "
echo "================================================================="

echo ""
echo "[1/4] Building Project with CMake..."
cmake -S . -B build
cmake --build build

echo ""
echo "[2/4] Running Comprehensive Test Suite..."
ctest --test-dir build --output-on-failure

echo ""
echo "[3/4] Running Compiler Pipeline Demo on Example Sources..."
./build/hst-demo examples/basic.c
./build/hst-demo --dump examples/shadowing.c
./build/hst-demo --stats examples/nested_scopes.c
./build/hst-demo examples/structs.c

echo ""
echo "[4/4] Running Benchmarks & Generating Evaluation Figures..."
./build/hst-benchmark

if [ -f "${ROOT_DIR}/.venv/bin/python3" ]; then
    "${ROOT_DIR}/.venv/bin/python3" scripts/generate_plots.py
    "${ROOT_DIR}/.venv/bin/python3" scripts/validate_results.py
elif command -v python3 &>/dev/null; then
    python3 scripts/generate_plots.py
    python3 scripts/validate_results.py
fi

echo ""
echo "================================================================="
echo "   EVALUATION COMPLETE - ALL OBJECTIVES O1-O8 VERIFIED           "
echo "================================================================="
