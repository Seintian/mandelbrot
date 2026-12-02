# 03 — Reproducibility Guide

This guide provides the exact commands required to build, verify, render outputs, and reproduce both the local laptop and Dijkstra Slurm cluster benchmarks.

---

## 1. Prerequisites

- **Compiler**: Any C++20-compliant compiler (`clang++ >= 15` or `g++ >= 11.5`; verified with `clang++ 23.1.5` in C++23 mode and `g++ 11.5.0` in C++20 mode).
- **Build System**: `cmake >= 3.20` and `make` (or `ninja`).
- **Cluster Access** (for Dijkstra runs): SSH access to `<user>@slurm.educ.di.unito.it` with Slurm `srun`.

---

## 2. Building & Verifying Locally

From the `mandelbrot/` directory:

```bash
cmake -S . -B build-local \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_COMPILER=clang++ \
    -DCMAKE_CXX_STANDARD=23

cmake --build build-local -j "$(nproc)"

# Run the 41-configuration bit-for-bit correctness test suite
ctest --test-dir build-local --output-on-failure
```

Expected output:

```text
1/1 Test #1: correctness_test .................   Passed
100% tests passed, 0 tests failed out of 1
```

---

## 3. Rendering Previews & Image Exports

```bash
# ANSI 24-bit truecolor half-block (▀) terminal preview
./build-local/bin/mandelbrot \
    --mode render --strategy dynamic_tiles \
    --width 120 --height 60 --max-iter 500 \
    --threads "$(nproc)" --tile-size 16 --stdout

# Plain ASCII terminal preview
./build-local/bin/mandelbrot \
    --mode render --strategy dynamic_tiles \
    --width 80 --height 30 --max-iter 500 \
    --threads "$(nproc)" --tile-size 16 --ascii

# Full 3840x2400 render exporting PPM, PGM (escape map), and 24-bit BMP
./build-local/bin/mandelbrot \
    --mode render --strategy dynamic_tiles \
    --width 3840 --height 2400 --max-iter 1000 \
    --threads "$(nproc)" --tile-size 32 \
    --ppm results/local/mandelbrot_3840x2400.ppm \
    --pgm results/local/mandelbrot_3840x2400.pgm \
    --bmp results/local/mandelbrot_3840x2400.bmp
```

---

## 4. Reproducing the Local Laptop Benchmark

Run the bundled script from `mandelbrot/`:

```bash
bash scripts/run_local_bench.sh
```

This builds with `clang++ -std=c++23`, runs `ctest`, prints an ANSI truecolor preview, runs the 3-repeat median `3840 × 2400` (`max_iter=1000`) benchmark across `--thread-list 2,4` and `--tile-list 16,32,64,128`, and archives `summary.csv`, `threads.csv`, `benchmark.txt`, and PPM/PGM/BMP images in `results/local/`.

---

## 5. Deploying & Reproducing on the Dijkstra Cluster

Note: `rsync` is not installed on Dijkstra, so source transfer and result retrieval use `tar` over `ssh`.

### Step 1 — Deploy Source Tree

```bash
tar -C /home/chrst/repos/cpp/mandelbrot --exclude='build-*' --exclude='results' -czf - . \
    | ssh -o BatchMode=yes st234987@slurm.educ.di.unito.it 'mkdir -p ~/mandelbrot && tar -C ~/mandelbrot -xzf -'
```

### Step 2 — Build, Test & Benchmark via Slurm (`srun`)

```bash
ssh -o BatchMode=yes st234987@slurm.educ.di.unito.it 'bash ~/mandelbrot/scripts/run_dijkstra_bench.sh'
```

`run_dijkstra_bench.sh` executes on an exclusive compute node (`srun -N 1 -n 1 -c 24 --exclusive`), compiles with `g++ 11.5.0 -std=c++20 -O3 -march=native -ffp-contract=off`, runs `ctest`, benchmarks `--thread-list 2,4,8,16 --tile-list 16,32,64,128 --repeats 3`, and performs a 2-node distributed verification (`srun -N 2 -n 2 -c 8`).

### Step 3 — Fetch Results Locally

```bash
mkdir -p results/dijkstra
ssh -o BatchMode=yes st234987@slurm.educ.di.unito.it 'tar -C ~/mandelbrot/results/dijkstra -czf - .' \
    | tar -C results/dijkstra -xzf -
```

---

## 6. Reference Determinism Checksum

Every valid `3840 × 2400` (`max_iter=1000`, `center=(-0.5, 0.0)`, `scale=3.2`, `palette=cosine`) run on any host, compiler, thread count, tile size, or scheduling strategy must produce:

```text
FNV-1a 64-bit Image Hash: 0x8677f92e9c862abc
```
