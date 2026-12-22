#pragma once

#include <functional>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

// General-purpose 2D custom-drawing widget. Automatically clips rendering to
// its local bounds and exposes ergonomic paint and mouse callbacks.
class Canvas : public Widget {
 public:
  Canvas() = default;
  explicit Canvas(Size preferred_size);

  void SetPreferredSize(Size size);
  void Redraw() { MarkPaintDirty(); }

  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnMouseWheel(const MouseEvent& event) override;

  std::function<void(IRenderContext& ctx, Rect bounds)> on_paint;
  std::function<EventResult(const MouseEvent&)> on_mouse_down;
  std::function<EventResult(const MouseEvent&)> on_mouse_move;
  std::function<EventResult(const MouseEvent&)> on_mouse_up;
  std::function<EventResult(const MouseEvent&)> on_mouse_wheel;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  Size preferred_size_{200.0f, 200.0f};
};

}  // namespace cppaint
