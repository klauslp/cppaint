#pragma once

#include "cppaint/core/geometry.hpp"
#include "cppaint/render/render_context.hpp"

namespace cppaint {

// Reusable vertical scrollbar geometry, hit-testing, drag, and rendering
// helper shared by scrollable widgets (DataGrid, ScrollView, etc.).
class ScrollbarController {
 public:
  void SetMetrics(Rect track_rect, float content_height, float viewport_height);

  bool SetScrollY(float scroll_y);
  float ScrollY() const { return scroll_y_; }
  float MaxScrollY() const;
  bool IsVisible() const { return MaxScrollY() > 0.0f; }

  Rect TrackRect() const { return track_rect_; }
  Rect HitRect() const;
  Rect ThumbRect() const;

  bool IsDragging() const { return dragging_; }
  bool IsHovered() const { return hovered_; }

  // Returns true if the event was consumed by the scrollbar (hit-zone, track,
  // or active drag).
  bool OnMouseDown(Point local_point, bool& scroll_changed);
  bool OnMouseMove(Point local_point, bool& scroll_changed,
                   bool& hover_changed);
  bool OnMouseUp(bool& state_changed);
  bool OnMouseLeave();
  bool OnMouseWheel(float wheel_delta, float step = 36.0f);

  void Paint(IRenderContext& ctx) const;

  static constexpr float kVisualWidth = 8.0f;
  static constexpr float kHitWidth = 14.0f;
  static constexpr float kMinThumbHeight = 24.0f;

 private:
  Rect track_rect_{};
  float content_height_ = 0.0f;
  float viewport_height_ = 0.0f;
  float scroll_y_ = 0.0f;

  bool dragging_ = false;
  bool hovered_ = false;
  float drag_start_y_ = 0.0f;
  float drag_start_scroll_y_ = 0.0f;
};

}  // namespace cppaint
