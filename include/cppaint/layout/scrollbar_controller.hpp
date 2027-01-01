#pragma once

#include "cppaint/core/geometry.hpp"
#include "cppaint/render/render_context.hpp"

namespace cppaint {

enum class ScrollOrientation {
  kVertical,
  kHorizontal,
};

// Reusable vertical/horizontal scrollbar geometry, hit-testing, drag, and
// rendering helper shared by scrollable widgets (DataGrid, TextArea, etc.).
class ScrollbarController {
 public:
  explicit ScrollbarController(
      ScrollOrientation orientation = ScrollOrientation::kVertical);

  ScrollOrientation Orientation() const { return orientation_; }

  void SetMetrics(Rect track_rect, float content_size, float viewport_size);

  bool SetScroll(float scroll);
  float Scroll() const { return scroll_; }
  float MaxScroll() const;

  // Backward-compatible vertical aliases.
  bool SetScrollY(float scroll_y) { return SetScroll(scroll_y); }
  float ScrollY() const { return Scroll(); }
  float MaxScrollY() const { return MaxScroll(); }

  bool IsVisible() const { return MaxScroll() > 0.0f; }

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
  ScrollOrientation orientation_ = ScrollOrientation::kVertical;
  Rect track_rect_{};
  float content_size_ = 0.0f;
  float viewport_size_ = 0.0f;
  float scroll_ = 0.0f;

  bool dragging_ = false;
  bool hovered_ = false;
  float drag_start_pos_ = 0.0f;
  float drag_start_scroll_ = 0.0f;
};

}  // namespace cppaint
