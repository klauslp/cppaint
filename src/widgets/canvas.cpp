#include "cppaint/widgets/canvas.hpp"

namespace cppaint {

Canvas::Canvas() { SetFocusable(true); }

Canvas::Canvas(Size preferred_size) : preferred_size_(preferred_size) {
  SetFocusable(true);
}

void Canvas::SetPreferredSize(Size size) {
  if (preferred_size_ == size) {
    return;
  }
  preferred_size_ = size;
  MarkLayoutDirty();
}

CursorType Canvas::CursorAt(Point local_point) const {
  return on_cursor_at ? on_cursor_at(local_point) : CursorType::kArrow;
}

EventResult Canvas::OnMouseDown(const MouseEvent& event) {
  return on_mouse_down ? on_mouse_down(event) : EventResult::kIgnored;
}

EventResult Canvas::OnMouseMove(const MouseEvent& event) {
  return on_mouse_move ? on_mouse_move(event) : EventResult::kIgnored;
}

EventResult Canvas::OnMouseUp(const MouseEvent& event) {
  return on_mouse_up ? on_mouse_up(event) : EventResult::kIgnored;
}

EventResult Canvas::OnMouseWheel(const MouseEvent& event) {
  return on_mouse_wheel ? on_mouse_wheel(event) : EventResult::kIgnored;
}

EventResult Canvas::OnKeyDown(const KeyEvent& event) {
  return on_key_down ? on_key_down(event) : EventResult::kIgnored;
}

EventResult Canvas::OnKeyUp(const KeyEvent& event) {
  return on_key_up ? on_key_up(event) : EventResult::kIgnored;
}

SizeMetrics Canvas::MeasureCore(const MeasureContext& /*ctx*/,
                                Size /*available*/) {
  return {
      .min = {0.0f, 0.0f},
      .preferred = preferred_size_,
      .max = {kUnbounded, kUnbounded},
  };
}

void Canvas::PaintSelf(IRenderContext& ctx) {
  if (!on_paint) {
    return;
  }
  const Rect local = bounds_.LocalRect();
  ctx.PushClip(local);
  on_paint(ctx, local);
  ctx.PopClip();
}

}  // namespace cppaint
