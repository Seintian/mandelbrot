#pragma once

#include <concepts>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "mb/core/image.hpp"
#include "mb/core/metrics.hpp"
#include "mb/fractal/mandelbrot_kernel.hpp"
#include "mb/scheduling/dynamic_tiles.hpp"
#include "mb/scheduling/execution_policy.hpp"
#include "mb/scheduling/single_threaded.hpp"
#include "mb/scheduling/static_cyclic_pixels.hpp"
#include "mb/scheduling/static_cyclic_tiles.hpp"
#include "mb/scheduling/strategy.hpp"

namespace mb {

[[nodiscard]] inline std::unique_ptr<scheduling::ISchedulingStrategy>
make_strategy(std::string_view name) {
  if (name == "single") {
    return std::make_unique<scheduling::SingleThreadedStrategy>();
  }
  if (name == "static_cyclic_pixels") {
    return std::make_unique<scheduling::StaticCyclicPixelsStrategy>();
  }
  if (name == "static_cyclic_tiles") {
    return std::make_unique<scheduling::StaticCyclicTilesStrategy>();
  }
  if (name == "dynamic_tiles") {
    return std::make_unique<scheduling::DynamicTilesStrategy>();
  }
  throw std::invalid_argument("Unknown scheduling strategy: " +
                              std::string(name));
}

struct UnconfiguredState {};
struct ConfiguredState {};
struct RenderedState {};
struct VerifiedState {};

template <typename State = UnconfiguredState> class RenderPipeline {
public:
  RenderPipeline()
    requires std::same_as<State, UnconfiguredState>
  = default;

  RenderPipeline(const RenderPipeline &) = delete;
  RenderPipeline &operator=(const RenderPipeline &) = delete;
  RenderPipeline(RenderPipeline &&) noexcept = default;
  RenderPipeline &operator=(RenderPipeline &&) noexcept = default;
  ~RenderPipeline() = default;

  [[nodiscard]] RenderPipeline<ConfiguredState>
  configure(fractal::MandelbrotConfig config,
            scheduling::ExecutionConfig exec_cfg,
            std::unique_ptr<scheduling::ISchedulingStrategy> strategy) &&
    requires std::same_as<State, UnconfiguredState>
  {
    if (!strategy) {
      throw std::invalid_argument(
          "RenderPipeline::configure requires a non-null strategy");
    }
    RenderPipeline<ConfiguredState> next;
    next.config_ = config;
    next.exec_cfg_ = exec_cfg;
    next.strategy_ = std::move(strategy);
    return next;
  }

  [[nodiscard]] RenderPipeline<ConfiguredState>
  configure(fractal::MandelbrotConfig config,
            scheduling::ExecutionConfig exec_cfg,
            std::string_view strategy_name) &&
    requires std::same_as<State, UnconfiguredState>
  {
    return std::move(*this).configure(config, exec_cfg,
                                      make_strategy(strategy_name));
  }

  [[nodiscard]] RenderPipeline<RenderedState> render() &&
    requires std::same_as<State, ConfiguredState>
  {
    fractal::MandelbrotKernel kernel(config_);
    core::Image img(config_.width, config_.height);
    core::RenderMetrics m = strategy_->render(kernel, img, exec_cfg_);
    m.image_hash = img.fnv1a_hash();

    RenderPipeline<RenderedState> next;
    next.config_ = config_;
    next.exec_cfg_ = exec_cfg_;
    next.strategy_ = std::move(strategy_);
    next.image_ = std::move(img);
    next.metrics_ = std::move(m);
    return next;
  }

  [[nodiscard]] RenderPipeline<VerifiedState>
  verify_against(const core::Image &reference) &&
    requires std::same_as<State, RenderedState>
  {
    core::ImageDiff diff = image_.compare(reference);

    RenderPipeline<VerifiedState> next;
    next.config_ = config_;
    next.exec_cfg_ = exec_cfg_;
    next.strategy_ = std::move(strategy_);
    next.image_ = std::move(image_);
    next.metrics_ = std::move(metrics_);
    next.diff_ = diff;
    return next;
  }

  [[nodiscard]] const fractal::MandelbrotConfig &config() const noexcept
    requires(!std::same_as<State, UnconfiguredState>)
  {
    return config_;
  }

  [[nodiscard]] const scheduling::ExecutionConfig &exec_config() const noexcept
    requires(!std::same_as<State, UnconfiguredState>)
  {
    return exec_cfg_;
  }

  [[nodiscard]] const core::Image &image() const noexcept
    requires(std::same_as<State, RenderedState> ||
             std::same_as<State, VerifiedState>)
  {
    return image_;
  }

  [[nodiscard]] const core::RenderMetrics &metrics() const noexcept
    requires(std::same_as<State, RenderedState> ||
             std::same_as<State, VerifiedState>)
  {
    return metrics_;
  }

  [[nodiscard]] const core::ImageDiff &diff() const noexcept
    requires std::same_as<State, VerifiedState>
  {
    return diff_;
  }

private:
  template <typename> friend class RenderPipeline;

  RenderPipeline()
    requires(!std::same_as<State, UnconfiguredState>)
  = default;

  fractal::MandelbrotConfig config_{};
  scheduling::ExecutionConfig exec_cfg_{};
  std::unique_ptr<scheduling::ISchedulingStrategy> strategy_{};
  core::Image image_{};
  core::RenderMetrics metrics_{};
  core::ImageDiff diff_{};
};

} // namespace mb
