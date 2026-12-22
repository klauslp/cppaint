#include "win32_default_icon.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cppaint::win32 {

namespace {

struct Rgba {
  float r = 0.0f;
  float g = 0.0f;
  float b = 0.0f;
  float a = 0.0f;
};

// Signed distance to a rounded box centered at (0, 0) with half-extents (bx, by).
float SdfRoundedBox(float px, float py, float bx, float by, float radius) {
  const float qx = std::fabs(px) - bx + radius;
  const float qy = std::fabs(py) - by + radius;
  const float ox = std::max(qx, 0.0f);
  const float oy = std::max(qy, 0.0f);
  return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) -
         radius;
}

float SdfCircle(float px, float py, float cx, float cy, float r) {
  const float dx = px - cx;
  const float dy = py - cy;
  return std::sqrt(dx * dx + dy * dy) - r;
}

Rgba BlendOver(Rgba dst, Rgba src) {
  const float out_a = src.a + dst.a * (1.0f - src.a);
  if (out_a <= 0.0001f) {
    return {0.0f, 0.0f, 0.0f, 0.0f};
  }
  return {
      (src.r * src.a + dst.r * dst.a * (1.0f - src.a)) / out_a,
      (src.g * src.a + dst.g * dst.a * (1.0f - src.a)) / out_a,
      (src.b * src.a + dst.b * dst.a * (1.0f - src.a)) / out_a,
      out_a,
  };
}

// Evaluates the cppaint logo at normalized coordinates u, v in [-1, 1].
Rgba SampleLogo(float u, float v) {
  Rgba out{0.0f, 0.0f, 0.0f, 0.0f};

  // Rounded dark badge with subtle vertical gradient (borderless).
  const float badge_d = SdfRoundedBox(u, v, 0.92f, 0.92f, 0.28f);
  if (badge_d <= 0.0f) {
    const float t = std::clamp((v + 1.0f) * 0.5f, 0.0f, 1.0f);
    out = {
        0.13f - 0.03f * t,
        0.14f - 0.03f * t,
        0.18f - 0.03f * t,
        1.0f,
    };
  }

  // Stylized geometric "C" ring (left/top/bottom arc, open on the right).
  const float cx = -0.06f;
  const float cy = 0.0f;
  const float dx = u - cx;
  const float dy = v - cy;
  const float dist = std::sqrt(dx * dx + dy * dy);
  const float ring_half_w = 0.145f;
  const float ring_r = 0.50f;
  const bool in_open_wedge = (dx > 0.10f) && (std::fabs(dy) < dx * 0.72f);

  if (!in_open_wedge && std::fabs(dist - ring_r) <= ring_half_w) {
    out = BlendOver(out, {0.30f, 0.64f, 1.00f, 1.0f});
  }

  // Three vibrant paint dots representing cppaint's drawing palette.
  if (SdfCircle(u, v, 0.32f, -0.30f, 0.15f) <= 0.0f) {
    out = BlendOver(out, {1.00f, 0.42f, 0.42f, 1.0f});  // Coral red
  }
  if (SdfCircle(u, v, 0.41f, 0.02f, 0.15f) <= 0.0f) {
    out = BlendOver(out, {1.00f, 0.82f, 0.40f, 1.0f});  // Warm gold
  }
  if (SdfCircle(u, v, 0.28f, 0.33f, 0.15f) <= 0.0f) {
    out = BlendOver(out, {0.18f, 0.84f, 0.56f, 1.0f});  // Mint green
  }

  return out;
}

}  // namespace

HICON CreateDefaultAppIcon(int size) {
  if (size <= 0) {
    return nullptr;
  }

  BITMAPV5HEADER bi{};
  bi.bV5Size = sizeof(BITMAPV5HEADER);
  bi.bV5Width = size;
  bi.bV5Height = -size;  // Top-down DIB
  bi.bV5Planes = 1;
  bi.bV5BitCount = 32;
  bi.bV5Compression = BI_BITFIELDS;
  bi.bV5RedMask = 0x00FF0000;
  bi.bV5GreenMask = 0x0000FF00;
  bi.bV5BlueMask = 0x000000FF;
  bi.bV5AlphaMask = 0xFF000000;

  void* bits = nullptr;
  HDC screen_dc = GetDC(nullptr);
  HBITMAP color_bitmap =
      CreateDIBSection(screen_dc, reinterpret_cast<const BITMAPINFO*>(&bi),
                       DIB_RGB_COLORS, &bits, nullptr, 0);
  ReleaseDC(nullptr, screen_dc);

  if (color_bitmap == nullptr || bits == nullptr) {
    return nullptr;
  }

  auto* pixels = static_cast<uint32_t*>(bits);
  constexpr int kSamples = 4;  // 4x4 supersampling for crisp edges
  constexpr float kInvSamples = 1.0f / static_cast<float>(kSamples * kSamples);

  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      float acc_r = 0.0f;
      float acc_g = 0.0f;
      float acc_b = 0.0f;
      float acc_a = 0.0f;

      for (int sy = 0; sy < kSamples; ++sy) {
        for (int sx = 0; sx < kSamples; ++sx) {
          const float fx =
              (static_cast<float>(x) + (static_cast<float>(sx) + 0.5f) / kSamples) /
              static_cast<float>(size);
          const float fy =
              (static_cast<float>(y) + (static_cast<float>(sy) + 0.5f) / kSamples) /
              static_cast<float>(size);
          const Rgba s = SampleLogo(fx * 2.0f - 1.0f, fy * 2.0f - 1.0f);
          acc_r += s.r * s.a;
          acc_g += s.g * s.a;
          acc_b += s.b * s.a;
          acc_a += s.a;
        }
      }

      const float a = std::clamp(acc_a * kInvSamples, 0.0f, 1.0f);
      float r = 0.0f;
      float g = 0.0f;
      float b = 0.0f;
      if (acc_a > 0.0001f) {
        r = std::clamp(acc_r / acc_a, 0.0f, 1.0f);
        g = std::clamp(acc_g / acc_a, 0.0f, 1.0f);
        b = std::clamp(acc_b / acc_a, 0.0f, 1.0f);
      }

      const auto byte_a = static_cast<uint32_t>(std::lround(a * 255.0f));
      const auto byte_r = static_cast<uint32_t>(std::lround(r * 255.0f));
      const auto byte_g = static_cast<uint32_t>(std::lround(g * 255.0f));
      const auto byte_b = static_cast<uint32_t>(std::lround(b * 255.0f));

      pixels[y * size + x] =
          (byte_a << 24) | (byte_r << 16) | (byte_g << 8) | byte_b;
    }
  }

  HBITMAP mask_bitmap = CreateBitmap(size, size, 1, 1, nullptr);

  ICONINFO icon_info{};
  icon_info.fIcon = TRUE;
  icon_info.hbmMask = mask_bitmap;
  icon_info.hbmColor = color_bitmap;
  HICON icon = CreateIconIndirect(&icon_info);

  DeleteObject(color_bitmap);
  if (mask_bitmap != nullptr) {
    DeleteObject(mask_bitmap);
  }
  return icon;
}

}  // namespace cppaint::win32
