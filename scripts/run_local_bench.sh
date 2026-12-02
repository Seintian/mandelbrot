#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build-local"
RESULTS_DIR="${ROOT_DIR}/results/local"

mkdir -p "${RESULTS_DIR}"

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=clang++ \
    -DCMAKE_CXX_STANDARD=23
cmake --build "${BUILD_DIR}" -j "$(nproc)"
ctest --test-dir "${BUILD_DIR}" --output-on-failure

# Quick terminal preview (ANSI truecolor)
"${BUILD_DIR}/bin/mandelbrot" \
    --mode render \
    --strategy dynamic_tiles \
    --width 120 --height 60 --max-iter 500 \
    --threads "$(nproc)" --tile-size 16 \
    --stdout

# Full 3840x2400 benchmark (3 repeats, median) + PPM/PGM/BMP outputs
"${BUILD_DIR}/bin/mandelbrot" \
    --mode benchmark \
    --width 3840 --height 2400 --max-iter 1000 \
    --thread-list 2,4 \
    --tile-list 16,32,64,128 \
    --repeats 3 \
    --ppm "${RESULTS_DIR}/mandelbrot_3840x2400.ppm" \
    --pgm "${RESULTS_DIR}/mandelbrot_3840x2400.pgm" \
    --bmp "${RESULTS_DIR}/mandelbrot_3840x2400.bmp" \
    --csv "${RESULTS_DIR}/summary.csv" \
    --thread-csv "${RESULTS_DIR}/threads.csv" \
    | tee "${RESULTS_DIR}/benchmark.txt"
