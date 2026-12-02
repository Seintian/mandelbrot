# 01 — Architecture & Software Engineering Design

This document describes the modular architecture, branchless Mandelbrot escape-time kernel, concurrency abstractions, and modern C++20/23 design patterns implemented in `mandelbrot/`.

---

## 1. Module Layout (Separation of Concerns)

```text
mandelbrot/
├── CMakeLists.txt
├── README.md
├── docs/                             # Atomic documentation suite
│   ├── 01-architecture-and-design.md
│   ├── 02-testbed-and-environments.md
│   ├── 03-reproducibility-guide.md
│   ├── 04-results-local-laptop.md
│   ├── 05-results-dijkstra-cluster.md
│   └── 06-comparative-analysis.md
├── include/mb/
│   ├── core/                         # Color palettes, framebuffer, metrics, output encoders
│   │   ├── color_map.hpp
│   │   ├── image.hpp
│   │   ├── metrics.hpp
│   │   └── output_formats.hpp
│   ├── fractal/                      # Branchless Mandelbrot escape-time kernel
│   │   └── mandelbrot_kernel.hpp
│   ├── scheduling/                   # Host topology, farm engine, scheduling strategies
│   │   ├── execution_policy.hpp
│   │   ├── farm.hpp
│   │   ├── strategy.hpp
│   │   ├── single_threaded.hpp
│   │   ├── static_cyclic_pixels.hpp
│   │   ├── static_cyclic_tiles.hpp
│   │   └── dynamic_tiles.hpp
│   └── pipeline.hpp                  # Strategy factory + compile-time Type-State pipeline
├── src/main.cpp                      # CLI driver (render, verify, benchmark, CSV/image export)
├── tests/correctness_test.cpp        # 41-config bit-for-bit equivalence test suite
├── scripts/                          # Reproducible benchmark runners
│   ├── run_local_bench.sh
│   └── run_dijkstra_bench.sh
└── results/                          # Archived raw benchmark outputs (CSV, logs, images)
    ├── local/
    └── dijkstra/
```

The core library (`mb_core`) is a header-only `INTERFACE` target in CMake compiled with `-O3 -march=native -ffp-contract=off` so the compiler can inline the Mandelbrot kernel and palette math across translation units while guaranteeing identical IEEE-754 rounding across Clang and GCC.

---

## 2. Branchless Mandelbrot Kernel & Workload Model

| Parameter | Default Value | Implementation |
| --- | --- | --- |
| Resolution | `3840 × 2400` (`9,216,000` pixels) | `MandelbrotConfig` (`mandelbrot_kernel.hpp`) |
| Max Iterations | `1000` | `MandelbrotConfig::max_iterations` |
| Complex Viewport | `center = (-0.5, 0.0)`, `scale_x = 3.2`, `scale_y = 2.0` (`[-2.1, +1.1] × [-1.0, +1.0]`) | `MandelbrotKernel` constructor |
| Bailout Radius | `R = 16.0` (`R² = 256.0`) for smooth continuous potential | `kBailoutSq = 256.0` |
| Color Palettes | Cyclic Cosine (default), 5th-degree polynomial Turbo, 5th-degree polynomial Viridis | `color_map.hpp` |
| Output Formats | ANSI 24-bit half-block (`▀`) stdout, ASCII stdout, PPM (`P6`), PGM (`P5` escape map), 24-bit BMP | `output_formats.hpp` |

### Branchless Kernel Idioms (`MandelbrotKernel::evaluate_pixel`)

1. **Branchless Cardioid & Period-2 Bulb Fast-Reject**:
   - Evaluates `q = (cr - 0.25)² + ci²`, `in_cardioid = q * (q + cr - 0.25) <= 0.25 * ci²`, and `in_bulb = (cr + 1)² + ci² <= 0.0625`.
   - Combines both with bitwise OR (`|`) and uses conditional select (`cmov`) to set `loop_limit = known_interior ? 0 : max_iter` and `iter = known_interior ? max_iter : 0`, eliminating wasted iterations on the large interior bulbs without introducing an unpredictable data-dependent branch.
2. **8× Unrolled Branchless Active-Mask Iteration Loop**:
   - Each inner step computes `active = (r2 <= 256.0)` and freezes `(zr, zi)` at the exact escape radius via conditional moves (`zr = active ? next_zr : zr`), incrementing `iter += static_cast<uint32_t>(active)`.
   - Unrolling 8 steps per loop guard (`while (step + 8 <= loop_limit && r2 <= kBailoutSq)`) amortizes loop-exit checks by 8× while keeping the hot arithmetic path free of unpredictable per-iteration branches.
3. **Branchless Smooth Coloring & Interior Masking**:
   - Computes continuous escape potential `μ = iter + 1 - log₂(max(0.5 · log₂(max(r², 4.0)), 1.0))`, avoiding `NaN`/`Inf` without branching.
   - Maps `μ` through the branchless palette (`clamp01` → `minsd`/`maxsd`, `to_u8_branchless`) and masks interior pixels to pure black `(0, 0, 0)` using a bitwise mask (`-static_cast<int>(escaped)`).

### Extreme Spatial Workload Heterogeneity

Unlike uniform image filters, the Mandelbrot set exhibits extreme spatial cost variance across the `[-2.1, +1.1] × [-1.0, +1.0]` viewport:

- **Outer background** escapes in `1–8` iterations.
- **Main cardioid & period-2 bulb** are fast-rejected in `0` loop iterations.
- **Fractal boundary filaments & mini-brots** run up to all `1000` iterations (`>100×` more expensive than exterior/bulb regions).

This stark, localized cost gradient makes Mandelbrot an ideal stress test for static vs. dynamic parallel scheduling.

### Determinism & Cross-Compiler Bit-for-Bit Verification

- `-ffp-contract=off` disables compiler-dependent FMA contraction differences between Clang 23 and GCC 11.5.
- Every scheduling strategy invokes the exact same pure `MandelbrotKernel::evaluate_pixel(x, y)` function writing to disjoint pixel coordinates `(x, y)` in `Image`.
- Every run is verified against the single-threaded baseline via pixel-by-pixel `Image::compare()` and 64-bit FNV-1a digest (`Image::fnv1a_hash()`).

---

## 3. Software Engineering Patterns & Modern C++ Idioms

| Pattern / Paradigm | Where Implemented | Purpose & Guarantee |
| --- | --- | --- |
| **Type-State Pipeline** | `RenderPipeline<State>` (`pipeline.hpp`) | Enforces `UnconfiguredState → ConfiguredState → RenderedState → VerifiedState` at **compile time** using move-only (`&&`-qualified) transitions and C++20 `requires` clauses. |
| **Strategy Pattern (Static + Dynamic)** | `SchedulingConcept`, `ISchedulingStrategy` (`strategy.hpp`) | Combines a C++20 `concept` (`static_assert` on every concrete strategy) with a runtime polymorphic interface for CLI dispatch without duplicating kernel logic. |
| **Factory Pattern** | `make_strategy(std::string_view)` (`pipeline.hpp`) | Centralizes instantiation of `single`, `static_cyclic_pixels`, `static_cyclic_tiles`, and `dynamic_tiles`. |
| **Farm Parallelism Pattern** | `TaskFarm` (`farm.hpp`) | Decouples work emission (`run_static` vs lock-free `run_dynamic`), RAII `std::jthread` worker lifecycle, and per-thread telemetry. |
| **Cache-Line Hygiene** | `alignas(64) PerThreadStats`, `alignas(64) AlignedCounter` | Prevents false sharing in both the dynamic atomic tile counter (`fetch_add(1, memory_order_relaxed)`) and per-thread timing instrumentation. |
| **Host-Agnostic Topology Discovery** | `ExecutionTopology::detect_host()` (`execution_policy.hpp`) | Auto-detects `std::thread::hardware_concurrency()` and Slurm environment variables (`SLURM_CPUS_PER_TASK`, `SLURM_PROCID`, `SLURM_NTASKS`). |

---

## 4. Scheduling Strategies Implemented

| Strategy | Work Granularity | Assignment Policy | Key Characteristics |
| --- | --- | --- | --- |
| `single` | Full image | 1 thread, row-major scanlines | Deterministic baseline (`1.00×`). |
| `static_cyclic_pixels` | 1 pixel | Pixel `idx` → thread `idx % P` | Good static load balance, but causes severe 64 B cache-line false sharing (`PixelRGB` is 3 B + `uint32_t` iter is 4 B) and destroys 2D spatial coherence. |
| `static_cyclic_tiles` | `T × T` tile | Tile `k` → thread `k % P` | Zero synchronization overhead and strong L1/L2 locality, but vulnerable to fractal boundary alignment on specific threads and OS/SMT jitter. |
| `dynamic_tiles` | `T × T` tile | Lock-free `std::atomic<size_t>::fetch_add(1, relaxed)` | Combines contiguous 2D tile locality with adaptive load balancing across both fractal heterogeneity and runtime execution-rate variance. |
