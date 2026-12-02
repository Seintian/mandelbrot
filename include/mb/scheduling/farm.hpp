#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <new>
#include <thread>
#include <vector>

#include "mb/core/metrics.hpp"

namespace mb::scheduling {

class TaskFarm {
public:
  using Clock = std::chrono::steady_clock;

  struct FarmResult {
    double total_elapsed_ms{0.0};
    std::vector<core::PerThreadStats> per_thread;
  };

  /// Static Farm execution: launches `num_threads` std::jthread workers.
  /// Each worker invokes `worker_fn(tid, stats)` where `stats` is its own
  /// cache-line-aligned PerThreadStats slot (preventing false sharing).
  template <typename WorkerFn>
  static FarmResult run_static(std::size_t num_threads, WorkerFn &&worker_fn) {
    const std::size_t n_threads = num_threads > 0 ? num_threads : 1;
    FarmResult result;
    result.per_thread.resize(n_threads);
    for (std::size_t t = 0; t < n_threads; ++t) {
      result.per_thread[t].thread_id = t;
    }

    const auto t_start = Clock::now();
    {
      std::vector<std::jthread> workers;
      workers.reserve(n_threads);
      for (std::size_t tid = 0; tid < n_threads; ++tid) {
        workers.emplace_back(
            [tid, &worker_fn, &stats = result.per_thread[tid]]() {
              const auto w_start = Clock::now();
              worker_fn(tid, stats);
              const auto w_end = Clock::now();
              stats.elapsed_ms =
                  std::chrono::duration<double, std::milli>(w_end - w_start)
                      .count();
            });
      }
    } // RAII std::jthread join barrier
    const auto t_end = Clock::now();

    result.total_elapsed_ms =
        std::chrono::duration<double, std::milli>(t_end - t_start).count();
    return result;
  }

  /// Dynamic Farm execution: lock-free atomic task counter on its own 64-byte
  /// cache line. Workers dynamically claim task indices [0, total_tasks) via
  /// fetch_add(1, memory_order_relaxed) and invoke `task_fn(task_idx, tid,
  /// stats)`.
  template <typename TaskFn>
  static FarmResult run_dynamic(std::size_t num_threads,
                                std::size_t total_tasks, TaskFn &&task_fn) {
    const std::size_t n_threads = num_threads > 0 ? num_threads : 1;
    FarmResult result;
    result.per_thread.resize(n_threads);
    for (std::size_t t = 0; t < n_threads; ++t) {
      result.per_thread[t].thread_id = t;
    }

    struct alignas(64) AlignedCounter {
      std::atomic<std::size_t> next{0};
    };
    AlignedCounter counter;

    const auto t_start = Clock::now();
    {
      std::vector<std::jthread> workers;
      workers.reserve(n_threads);
      for (std::size_t tid = 0; tid < n_threads; ++tid) {
        workers.emplace_back([tid, total_tasks, &counter, &task_fn,
                              &stats = result.per_thread[tid]]() {
          const auto w_start = Clock::now();
          while (true) {
            const std::size_t task_idx =
                counter.next.fetch_add(1, std::memory_order_relaxed);
            if (task_idx >= total_tasks) {
              break;
            }
            task_fn(task_idx, tid, stats);
            ++stats.tasks_claimed;
          }
          const auto w_end = Clock::now();
          stats.elapsed_ms =
              std::chrono::duration<double, std::milli>(w_end - w_start)
                  .count();
        });
      }
    } // RAII std::jthread join barrier
    const auto t_end = Clock::now();

    result.total_elapsed_ms =
        std::chrono::duration<double, std::milli>(t_end - t_start).count();
    return result;
  }
};

} // namespace mb::scheduling
