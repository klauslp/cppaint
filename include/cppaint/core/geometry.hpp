#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>

namespace cppaint {

inline constexpr float kUnbounded = std::numeric_limits<float>::infinity();

struct Point {
  float x = 0.0f;
  float y = 0.0f;

  constexpr bool operator==(const Point&) const = default;
  constexpr Point operator+(Point rhs) const { return {x + rhs.x, y + rhs.y}; }
  constexpr Point operator-(Point rhs) const { return {x - rhs.x, y - rhs.y}; }
};

struct Size {
  float width = 0.0f;
  float height = 0.0f;

  constexpr bool operator==(const Size&) const = default;
};

struct Insets {
  float left = 0.0f;
  float top = 0.0f;
  float right = 0.0f;
  float bottom = 0.0f;

  constexpr float Horizontal() const { return left + right; }
  constexpr float Vertical() const { return top + bottom; }
  constexpr bool operator==(const Insets&) const = default;
};

struct Rect {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;

  constexpr Point Origin() const { return {x, y}; }
  constexpr Size GetSize() const { return {width, height}; }
  constexpr Rect LocalRect() const { return {0.0f, 0.0f, width, height}; }
  constexpr float Right() const { return x + width; }
  constexpr float Bottom() const { return y + height; }

  constexpr bool Contains(Point p) const {
    return p.x >= x && p.x < Right() && p.y >= y && p.y < Bottom();
  }

  constexpr Rect Deflate(Insets insets) const {
    return {
        x + insets.left,
        y + insets.top,
        std::max(0.0f, width - insets.Horizontal()),
        std::max(0.0f, height - insets.Vertical()),
    };
  }

  constexpr bool operator==(const Rect&) const = default;
};

struct Color {
  float r = 0.0f;
  float g = 0.0f;
  float b = 0.0f;
  float a = 1.0f;

  static constexpr Color FromRgba8(uint8_t r, uint8_t g, uint8_t b,
                                   uint8_t a = 255) {
    return {
        static_cast<float>(r) / 255.0f,
        static_cast<float>(g) / 255.0f,
        static_cast<float>(b) / 255.0f,
        static_cast<float>(a) / 255.0f,
    };
  }

  constexpr bool operator==(const Color&) const = default;
};

enum class Alignment {
  kStart,
  kCenter,
  kEnd,
  kStretch,
};

enum class FontWeight {
  kRegular,
  kMedium,
  kSemiBold,
  kBold,
};

struct FontDesc {
  std::string family = "Segoe UI";
  float size = 14.0f;
  FontWeight weight = FontWeight::kRegular;

  bool operator==(const FontDesc&) const = default;
};

struct SizeMetrics {
  Size min{0.0f, 0.0f};
  Size preferred{0.0f, 0.0f};
  Size max{kUnbounded, kUnbounded};

  constexpr bool operator==(const SizeMetrics&) const = default;
};

}  // namespace cppaint
