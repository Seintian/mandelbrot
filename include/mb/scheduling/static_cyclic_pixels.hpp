#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "mb/scheduling/farm.hpp"
#include "mb/scheduling/strategy.hpp"

namespace mb::scheduling {

class StaticCyclicPixelsStrategy final : public ISchedulingStrategy {
public:
  [[nodiscard]] std::string_view name() const noexcept override {
    return "static_cyclic_pixels";
  }

  [[nodiscard]] core::RenderMetrics
  render(const fractal::MandelbrotKernel &kernel, core::Image &image,
         const ExecutionConfig &exec_cfg) const override {
    const std::size_t width = image.width();
    const std::size_t height = image.height();
    const std::size_t total_pixels = width * height;
    const std::size_t n_threads =
        exec_cfg.num_threads > 0 ? exec_cfg.num_threads : 1;

    auto farm_res = TaskFarm::run_static(
        n_threads, [&](std::size_t tid, core::PerThreadStats &stats) {
          std::size_t rendered = 0;
          for (std::size_t idx = tid; idx < total_pixels; idx += n_threads) {
            const std::size_t x = idx % width;
            const std::size_t y = idx / width;
            const auto sample = kernel.evaluate_pixel(x, y);
            image.set_pixel_linear(idx, sample.rgb, sample.iterations);
            ++rendered;
          }
          stats.pixels_rendered = rendered;
          stats.tasks_claimed = rendered;
        });

    core::RenderMetrics metrics;
    metrics.strategy_name = std::string(name());
    metrics.num_threads = n_threads;
    metrics.tile_size = 0;
    metrics.width = width;
    metrics.height = height;
    metrics.max_iterations = kernel.config().max_iterations;
    metrics.wall_time_ms = farm_res.total_elapsed_ms;
    metrics.thread_stats = std::move(farm_res.per_thread);
    return metrics;
  }
};

static_assert(SchedulingConcept<StaticCyclicPixelsStrategy>);

} // namespace mb::scheduling
