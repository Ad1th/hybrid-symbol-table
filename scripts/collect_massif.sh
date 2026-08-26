#!/usr/bin/env bash
# Valgrind Massif Heap Memory Profiling
# Objective O2: Heap Allocation & Footprint Analysis

BIN_PATH="./build/hst-benchmark"
if [ ! -f "$BIN_PATH" ]; then
    BIN_PATH="./build/benchmarks/hst-benchmark"
fi

if ! command -v valgrind &>/dev/null; then
    echo "[Info] 'valgrind' is not installed or current OS is macOS/BSD."
    echo "[Info] To run Massif memory profiling on Linux (Ubuntu 24.04 LTS):"
    echo "       sudo apt-get install -y valgrind"
    echo "       valgrind --tool=massif --massif-out-file=results/massif.out ${BIN_PATH}"
    echo "       ms_print results/massif.out > results/massif_report.txt"
    exit 0
fi

if [ ! -f "$BIN_PATH" ]; then
    echo "[Error] Benchmark executable not found at ${BIN_PATH}. Build the project first."
    exit 1
fi

mkdir -p results
echo "Running Valgrind Massif profiling on ${BIN_PATH}..."
valgrind --tool=massif --massif-out-file=results/massif.out "${BIN_PATH}"
if command -v ms_print &>/dev/null; then
    ms_print results/massif.out > results/massif_report.txt
    echo "Massif heap profile saved to results/massif_report.txt"
fi
