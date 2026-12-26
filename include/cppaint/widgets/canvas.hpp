#pragma once

#include <functional>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

// General-purpose 2D custom-drawing widget. Automatically clips rendering to
// its local bounds and exposes ergonomic paint, mouse, keyboard, and cursor
// callbacks. Focusable by default so editor shortcuts work cleanly when clicked.
class Canvas : public Widget {
 public:
  Canvas();
  explicit Canvas(Size preferred_size);

  void SetPreferredSize(Size size);
  void Redraw() { MarkPaintDirty(); }

  CursorType CursorAt(Point local_point) const override;
  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnMouseWheel(const MouseEvent& event) override;
  EventResult OnKeyDown(const KeyEvent& event) override;
  EventResult OnKeyUp(const KeyEvent& event) override;

  std::function<void(IRenderContext& ctx, Rect bounds)> on_paint;
  std::function<EventResult(const MouseEvent&)> on_mouse_down;
  std::function<EventResult(const MouseEvent&)> on_mouse_move;
  std::function<EventResult(const MouseEvent&)> on_mouse_up;
  std::function<EventResult(const MouseEvent&)> on_mouse_wheel;
  std::function<EventResult(const KeyEvent&)> on_key_down;
  std::function<EventResult(const KeyEvent&)> on_key_up;
  std::function<CursorType(Point local_point)> on_cursor_at;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  Size preferred_size_{200.0f, 200.0f};
};

}  // namespace cppaint
