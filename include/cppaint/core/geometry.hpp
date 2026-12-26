#pragma once

#include <algorithm>
#include <cmath>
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

// Row-vector 3x2 affine 2D transform matching Direct2D's Matrix3x2F layout:
//   x' = x * m11 + y * m21 + dx
//   y' = x * m12 + y * m22 + dy
struct Transform2D {
  float m11 = 1.0f;
  float m12 = 0.0f;
  float m21 = 0.0f;
  float m22 = 1.0f;
  float dx = 0.0f;
  float dy = 0.0f;

  static constexpr Transform2D Identity() { return {}; }

  static constexpr Transform2D Translation(float x, float y) {
    return {1.0f, 0.0f, 0.0f, 1.0f, x, y};
  }

  static constexpr Transform2D Scale(float sx, float sy) {
    return {sx, 0.0f, 0.0f, sy, 0.0f, 0.0f};
  }

  static Transform2D Rotation(float radians) {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return {c, s, -s, c, 0.0f, 0.0f};
  }

  // Computes `this * rhs` (apply `this` first, then `rhs`).
  constexpr Transform2D Multiply(const Transform2D& rhs) const {
    return {
        m11 * rhs.m11 + m12 * rhs.m21,
        m11 * rhs.m12 + m12 * rhs.m22,
        m21 * rhs.m11 + m22 * rhs.m21,
        m21 * rhs.m12 + m22 * rhs.m22,
        dx * rhs.m11 + dy * rhs.m21 + rhs.dx,
        dx * rhs.m12 + dy * rhs.m22 + rhs.dy,
    };
  }

  constexpr Point TransformPoint(Point p) const {
    return {
        p.x * m11 + p.y * m21 + dx,
        p.x * m12 + p.y * m22 + dy,
    };
  }

  constexpr bool operator==(const Transform2D&) const = default;
};

}  // namespace cppaint
