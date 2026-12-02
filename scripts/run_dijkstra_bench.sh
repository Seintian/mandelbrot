#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-dijkstra"
RESULTS_DIR="${ROOT_DIR}/results/dijkstra"

mkdir -p "${RESULTS_DIR}"

# Build & benchmark on an exclusive compute node so -march=native targets the compute CPU
srun -N 1 -n 1 -c 24 --exclusive bash -c '
    set -euo pipefail
    ROOT_DIR="$1"
    BUILD_DIR="$2"
    RESULTS_DIR="$3"
    hostname
    g++ --version | head -n 1
    lscpu | grep -E "Model name|CPU\(s\):|Core|Thread|L1|L2|L3"
    cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=20
    cmake --build "${BUILD_DIR}" -j 24
    ctest --test-dir "${BUILD_DIR}" --output-on-failure
    "${BUILD_DIR}/bin/mandelbrot" \
        --mode benchmark \
        --width 3840 --height 2400 --max-iter 1000 \
        --thread-list 2,4,8,16 \
        --tile-list 16,32,64,128 \
        --repeats 3 \
        --csv "${RESULTS_DIR}/summary.csv" \
        --thread-csv "${RESULTS_DIR}/threads.csv" \
        | tee "${RESULTS_DIR}/benchmark.txt"
' _ "${ROOT_DIR}" "${BUILD_DIR}" "${RESULTS_DIR}"

# 2-node distributed topology & verification check
srun -N 2 -n 2 -c 8 bash -c '
    set -euo pipefail
    BUILD_DIR="$1"
    echo "=== Rank ${SLURM_PROCID}/${SLURM_NTASKS} on $(hostname) (CPUS_PER_TASK=${SLURM_CPUS_PER_TASK}) ==="
    "${BUILD_DIR}/bin/mandelbrot" \
        --mode verify \
        --width 960 --height 600 --max-iter 1000 \
        --threads "${SLURM_CPUS_PER_TASK:-8}" \
        --tile-size 32
' _ "${BUILD_DIR}" | tee "${RESULTS_DIR}/distributed_check.txt"
