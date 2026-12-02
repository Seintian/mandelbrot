#pragma once

#include <concepts>
#include <string_view>

#include "mb/core/image.hpp"
#include "mb/core/metrics.hpp"
#include "mb/fractal/mandelbrot_kernel.hpp"
#include "mb/scheduling/execution_policy.hpp"

namespace mb::scheduling {

template <typename S>
concept SchedulingConcept =
    requires(const S &strategy, const fractal::MandelbrotKernel &kernel,
             core::Image &image, const ExecutionConfig &exec_cfg) {
      { strategy.name() } -> std::convertible_to<std::string_view>;
      {
        strategy.render(kernel, image, exec_cfg)
      } -> std::same_as<core::RenderMetrics>;
    };

class ISchedulingStrategy {
public:
  virtual ~ISchedulingStrategy() = default;

  [[nodiscard]] virtual std::string_view name() const noexcept = 0;

  [[nodiscard]] virtual core::RenderMetrics
  render(const fractal::MandelbrotKernel &kernel, core::Image &image,
         const ExecutionConfig &exec_cfg) const = 0;
};

} // namespace mb::scheduling
