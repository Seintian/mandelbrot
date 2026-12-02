#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "mb/core/color_map.hpp"

namespace mb::core {

struct ImageDiff {
  bool exact_match{true};
  std::size_t mismatch_count{0};
  int max_channel_diff{0};
  std::size_t first_mismatch_x{0};
  std::size_t first_mismatch_y{0};
};

class Image {
public:
  Image() = default;

  Image(std::size_t width, std::size_t height)
      : width_(width), height_(height) {
    if (width > 0 && height > std::numeric_limits<std::size_t>::max() / width) {
      throw std::overflow_error("Image dimensions overflow pixel count");
    }
    const std::size_t total = width * height;
    pixels_.resize(total);
    iterations_.resize(total, 0);
  }

  [[nodiscard]] std::size_t width() const noexcept { return width_; }
  [[nodiscard]] std::size_t height() const noexcept { return height_; }
  [[nodiscard]] std::size_t pixel_count() const noexcept {
    return pixels_.size();
  }

  void set_pixel(std::size_t x, std::size_t y, PixelRGB rgb,
                 std::uint32_t iter = 0) noexcept {
    const std::size_t idx = y * width_ + x;
    pixels_[idx] = rgb;
    iterations_[idx] = iter;
  }

  void set_pixel_linear(std::size_t index, PixelRGB rgb,
                        std::uint32_t iter = 0) noexcept {
    pixels_[index] = rgb;
    iterations_[index] = iter;
  }

  [[nodiscard]] PixelRGB get_pixel(std::size_t x,
                                   std::size_t y) const noexcept {
    return pixels_[y * width_ + x];
  }

  [[nodiscard]] std::uint32_t get_iter(std::size_t x,
                                       std::size_t y) const noexcept {
    return iterations_[y * width_ + x];
  }

  [[nodiscard]] const std::vector<PixelRGB> &data() const noexcept {
    return pixels_;
  }
  [[nodiscard]] std::vector<PixelRGB> &data() noexcept { return pixels_; }

  [[nodiscard]] const std::vector<std::uint32_t> &iterations() const noexcept {
    return iterations_;
  }
  [[nodiscard]] std::vector<std::uint32_t> &iterations() noexcept {
    return iterations_;
  }

  /// 64-bit FNV-1a digest over all RGB pixels for fast cross-run verification
  [[nodiscard]] std::uint64_t fnv1a_hash() const noexcept {
    return fnv1a_hash_rows(0, height_);
  }

  /// 64-bit FNV-1a digest over a horizontal row slab [y_begin, y_end)
  [[nodiscard]] std::uint64_t
  fnv1a_hash_rows(std::size_t y_begin, std::size_t y_end) const noexcept {
    constexpr std::uint64_t kOffsetBasis = 14695981039346656037ULL;
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    const std::size_t clamped_begin = std::min(y_begin, height_);
    const std::size_t clamped_end = std::min(y_end, height_);
    std::uint64_t hash = kOffsetBasis;
    for (std::size_t y = clamped_begin; y < clamped_end; ++y) {
      const std::size_t row_off = y * width_;
      for (std::size_t x = 0; x < width_; ++x) {
        const auto &p = pixels_[row_off + x];
        hash ^= p.r;
        hash *= kPrime;
        hash ^= p.g;
        hash *= kPrime;
        hash ^= p.b;
        hash *= kPrime;
      }
    }
    return hash;
  }

  [[nodiscard]] ImageDiff compare(const Image &other) const {
    if (width_ != other.width_ || height_ != other.height_) {
      throw std::invalid_argument(
          "Cannot compare images with different dimensions");
    }
    ImageDiff diff{};
    for (std::size_t y = 0; y < height_; ++y) {
      for (std::size_t x = 0; x < width_; ++x) {
        const auto a = get_pixel(x, y);
        const auto b = other.get_pixel(x, y);
        if (a != b) {
          if (diff.exact_match) {
            diff.exact_match = false;
            diff.first_mismatch_x = x;
            diff.first_mismatch_y = y;
          }
          ++diff.mismatch_count;
          const int dr =
              std::abs(static_cast<int>(a.r) - static_cast<int>(b.r));
          const int dg =
              std::abs(static_cast<int>(a.g) - static_cast<int>(b.g));
          const int db =
              std::abs(static_cast<int>(a.b) - static_cast<int>(b.b));
          diff.max_channel_diff = std::max({diff.max_channel_diff, dr, dg, db});
        }
      }
    }
    return diff;
  }

private:
  std::size_t width_{0};
  std::size_t height_{0};
  std::vector<PixelRGB> pixels_;
  std::vector<std::uint32_t> iterations_;
};

} // namespace mb::core
