#pragma once

#include <chrono>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "mb/scheduling/strategy.hpp"

namespace mb::scheduling {

class SingleThreadedStrategy final : public ISchedulingStrategy {
public:
  [[nodiscard]] std::string_view name() const noexcept override {
    return "single";
  }

  [[nodiscard]] core::RenderMetrics
  render(const fractal::MandelbrotKernel &kernel, core::Image &image,
         const ExecutionConfig & /*exec_cfg*/) const override {
    const std::size_t width = image.width();
    const std::size_t height = image.height();

    const auto t_start = std::chrono::steady_clock::now();
    for (std::size_t y = 0; y < height; ++y) {
      for (std::size_t x = 0; x < width; ++x) {
        const auto sample = kernel.evaluate_pixel(x, y);
        image.set_pixel(x, y, sample.rgb, sample.iterations);
      }
    }
    const auto t_end = std::chrono::steady_clock::now();
    const double elapsed_ms =
        std::chrono::duration<double, std::milli>(t_end - t_start).count();

    core::PerThreadStats stats;
    stats.thread_id = 0;
    stats.elapsed_ms = elapsed_ms;
    stats.pixels_rendered = width * height;
    stats.tasks_claimed = 1;

    core::RenderMetrics metrics;
    metrics.strategy_name = std::string(name());
    metrics.num_threads = 1;
    metrics.tile_size = 0;
    metrics.width = width;
    metrics.height = height;
    metrics.max_iterations = kernel.config().max_iterations;
    metrics.wall_time_ms = elapsed_ms;
    metrics.thread_stats = {stats};
    return metrics;
  }
};

static_assert(SchedulingConcept<SingleThreadedStrategy>);

} // namespace mb::scheduling
