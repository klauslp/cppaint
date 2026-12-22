#pragma once

#include <span>
#include <string_view>

#include "cppaint/core/geometry.hpp"
#include "cppaint/core/theme.hpp"

namespace cppaint {

enum class TextAlignment {
  kLeading,
  kCenter,
  kTrailing,
};

enum class TextOverflow {
  kWrap,
  kClip,
  kEllipsis,
};

class IRenderContext {
 public:
  virtual ~IRenderContext() = default;

  virtual void BeginDraw(Size viewport_dip) = 0;
  // Returns false if the GPU render target was lost and recreated, signaling
  // that a full repaint should be scheduled.
  virtual bool EndDraw() = 0;

  virtual void Clear(Color color) = 0;
  virtual void FillRect(Rect rect, Color color) = 0;
  virtual void FillRoundedRect(Rect rect, float radius, Color color) = 0;
  virtual void StrokeRect(Rect rect, Color color, float stroke_width = 1.0f) = 0;
  virtual void StrokeRoundedRect(Rect rect, float radius, Color color,
                                 float stroke_width = 1.0f) = 0;
  virtual void FillEllipse(Point center, float radius_x, float radius_y,
                           Color color) = 0;
  virtual void StrokeEllipse(Point center, float radius_x, float radius_y,
                             Color color, float stroke_width = 1.0f) = 0;
  virtual void DrawLine(Point from, Point to, Color color,
                        float stroke_width = 1.0f) = 0;
  virtual void DrawPolyline(std::span<const Point> points, Color color,
                            float stroke_width = 1.0f) = 0;
  virtual void DrawString(std::string_view text, Rect bounds,
                          const FontDesc& font, Color color,
                          TextAlignment h_align = TextAlignment::kLeading,
                          TextAlignment v_align = TextAlignment::kCenter,
                          TextOverflow overflow = TextOverflow::kWrap) = 0;

  virtual void PushOffset(Point offset) = 0;
  virtual void PopOffset() = 0;
  virtual void PushClip(Rect rect) = 0;
  virtual void PopClip() = 0;

  virtual const Theme& CurrentTheme() const = 0;
  virtual void SetTheme(const Theme& theme) = 0;
};

}  // namespace cppaint
