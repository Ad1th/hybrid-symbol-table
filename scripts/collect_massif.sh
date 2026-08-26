#!/usr/bin/env bash
# Valgrind Massif Heap Memory Profiling
# Objective O2: Heap Allocation & Footprint Analysis

if ! command -v valgrind &>/dev/null; then
    echo "[Info] 'valgrind' is not installed or current OS is macOS/BSD."
    echo "[Info] To run Massif memory profiling on Linux (Ubuntu 24.04 LTS):"
    echo "       sudo apt-get install valgrind"
    echo "       valgrind --tool=massif --massif-out-file=results/massif.out ./build/benchmarks/hst-benchmark"
    echo "       ms_print results/massif.out > results/massif_report.txt"
    exit 0
fi

mkdir -p results
echo "Running Valgrind Massif profiling..."
valgrind --tool=massif --massif-out-file=results/massif.out ./build/benchmarks/hst-benchmark
if command -v ms_print &>/dev/null; then
    ms_print results/massif.out > results/massif_report.txt
    echo "Massif heap profile saved to results/massif_report.txt"
fi
