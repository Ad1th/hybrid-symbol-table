#!/usr/bin/env bash
# Hardware Performance Counter Collection via Linux perf stat
# Objective O5: Cache-conscious layout verification

BIN_PATH="./build/hst-benchmark"
if [ ! -f "$BIN_PATH" ]; then
    BIN_PATH="./build/benchmarks/hst-benchmark"
fi

if ! command -v perf &>/dev/null; then
    echo "[Info] 'perf' tool is not installed or current OS is macOS/BSD."
    echo "[Info] To collect hardware performance counters on Linux (Ubuntu 24.04 LTS):"
    echo "       sudo apt-get install -y linux-tools-common linux-tools-generic linux-tools-\$(uname -r)"
    echo "       sudo sysctl -w kernel.perf_event_paranoid=1"
    echo "       perf stat -e L1-dcache-loads,L1-dcache-load-misses,branches,branch-misses,cycles,instructions ${BIN_PATH}"
    exit 0
fi

if [ ! -f "$BIN_PATH" ]; then
    echo "[Error] Benchmark executable not found at ${BIN_PATH}. Build the project first."
    exit 1
fi

echo "Collecting hardware performance counters via perf stat on ${BIN_PATH}..."
perf stat -e L1-dcache-loads,L1-dcache-load-misses,branches,branch-misses,cycles,instructions \
    "${BIN_PATH}"
