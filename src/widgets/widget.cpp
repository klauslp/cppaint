#include "cppaint/widgets/widget.hpp"

#include "cppaint/widgets/window.hpp"

namespace cppaint {

Widget::~Widget() {
  if (window_ != nullptr) {
    window_->NotifyWidgetDestroyed(this);
  }

  if (parent_ != nullptr) {
    parent_->RemoveChild(*this);
  }

  // Detach all remaining children safely (handles arbitrary C++ member
  // destruction order).
  Widget* child = first_child_;
  while (child != nullptr) {
    Widget* next = child->next_sibling_;
    child->parent_ = nullptr;
    child->prev_sibling_ = nullptr;
    child->next_sibling_ = nullptr;
    child->SetOwnerWindowRecursive(nullptr);
    child = next;
  }
  first_child_ = nullptr;
  last_child_ = nullptr;
}

Point Widget::LocalToWindow(Point local) const {
  Point result = local;
  const Widget* current = this;
  while (current != nullptr) {
    result = result + current->bounds_.Origin();
    current = current->parent_;
  }
  return result;
}

void Widget::SetVisible(bool visible) {
  if (visible_ == visible) {
    return;
  }
  visible_ = visible;
  MarkLayoutDirty();
}

void Widget::SetEnabled(bool enabled) {
  const bool disabled = !enabled;
  if (state_.disabled == disabled) {
    return;
  }
  state_.disabled = disabled;
  if (disabled) {
    state_.hovered = false;
    state_.pressed = false;
    state_.focused = false;
  }
  MarkPaintDirty();
}

void Widget::SetClipChildren(bool clip) {
  if (clip_children_ == clip) {
    return;
  }
  clip_children_ = clip;
  MarkPaintDirty();
}

void Widget::SetStyleOverride(StyleOverride style) {
  if (style_override_ == style) {
    return;
  }
  const bool layout_changed =
      (style_override_.font_size != style.font_size) ||
      (style_override_.background.has_value() != style.background.has_value());
  style_override_ = std::move(style);
  if (layout_changed) {
    MarkLayoutDirty();
  }
  MarkPaintDirty();
}

SizeMetrics Widget::Measure(const MeasureContext& ctx, Size available) {
  if (!layout_dirty_ && has_cached_measure_ && cached_available_ == available) {
    return cached_metrics_;
  }
  cached_available_ = available;
  cached_metrics_ = MeasureCore(ctx, available);
  has_cached_measure_ = true;
  layout_dirty_ = false;
  return cached_metrics_;
}

void Widget::Arrange(Rect bounds) { bounds_ = bounds; }

void Widget::MarkLayoutDirty() {
  Widget* current = this;
  while (current != nullptr) {
    current->layout_dirty_ = true;
    current->has_cached_measure_ = false;
    current = current->parent_;
  }
  if (window_ != nullptr) {
    window_->RequestLayout();
  }
}

void Widget::MarkPaintDirty() {
  if (window_ != nullptr) {
    window_->RequestPaint();
  }
}

void Widget::InvalidateSubtreeLayout() {
  layout_dirty_ = true;
  has_cached_measure_ = false;
  for (Widget* child = first_child_; child != nullptr;
       child = child->next_sibling_) {
    child->InvalidateSubtreeLayout();
  }
}

void Widget::Paint(IRenderContext& ctx) {
  if (!visible_) {
    return;
  }
  PaintSelf(ctx);
  if (clip_children_) {
    ctx.PushClip(bounds_.LocalRect());
  }
  for (Widget* child = first_child_; child != nullptr;
       child = child->next_sibling_) {
    if (!child->IsVisible()) {
      continue;
    }
    ctx.PushOffset(child->Bounds().Origin());
    child->Paint(ctx);
    ctx.PopOffset();
  }
  if (clip_children_) {
    ctx.PopClip();
  }
}

Widget* Widget::HitTest(Point local_point) {
  if (!visible_ || !bounds_.LocalRect().Contains(local_point)) {
    return nullptr;
  }
  // Traverse children in reverse paint order (topmost first).
  for (Widget* child = last_child_; child != nullptr;
       child = child->prev_sibling_) {
    if (!child->IsVisible()) {
      continue;
    }
    const Point child_local = local_point - child->Bounds().Origin();
    if (Widget* hit = child->HitTest(child_local)) {
      return hit;
    }
  }
  return this;
}

CursorType Widget::CursorAt(Point /*local_point*/) const {
  return CursorType::kArrow;
}

void Widget::OnMouseEnter() {
  if (!state_.disabled && !state_.hovered) {
    state_.hovered = true;
    MarkPaintDirty();
  }
}

void Widget::OnMouseLeave() {
  if (state_.hovered) {
    state_.hovered = false;
    MarkPaintDirty();
  }
}

EventResult Widget::OnMouseMove(const MouseEvent& /*event*/) {
  return EventResult::kIgnored;
}

EventResult Widget::OnMouseDown(const MouseEvent& /*event*/) {
  return EventResult::kIgnored;
}

EventResult Widget::OnMouseUp(const MouseEvent& /*event*/) {
  return EventResult::kIgnored;
}

EventResult Widget::OnMouseWheel(const MouseEvent& /*event*/) {
  return EventResult::kIgnored;
}

EventResult Widget::OnKeyDown(const KeyEvent& /*event*/) {
  return EventResult::kIgnored;
}

EventResult Widget::OnKeyUp(const KeyEvent& /*event*/) {
  return EventResult::kIgnored;
}

EventResult Widget::OnTextInput(const TextInputEvent& /*event*/) {
  return EventResult::kIgnored;
}

void Widget::OnFocusGained() {
  if (!state_.focused) {
    state_.focused = true;
    MarkPaintDirty();
  }
}

void Widget::OnFocusLost() {
  if (state_.focused) {
    state_.focused = false;
    MarkPaintDirty();
  }
}

void Widget::AddChild(Widget& child) {
  if (child.parent_ == this) {
    return;
  }
  if (child.parent_ != nullptr) {
    child.parent_->RemoveChild(child);
  }

  child.parent_ = this;
  child.prev_sibling_ = last_child_;
  child.next_sibling_ = nullptr;

  if (last_child_ != nullptr) {
    last_child_->next_sibling_ = &child;
  } else {
    first_child_ = &child;
  }
  last_child_ = &child;

  child.SetOwnerWindowRecursive(window_);
  MarkLayoutDirty();
}

void Widget::RemoveChild(Widget& child) {
  if (child.parent_ != this) {
    return;
  }

  if (child.prev_sibling_ != nullptr) {
    child.prev_sibling_->next_sibling_ = child.next_sibling_;
  } else {
    first_child_ = child.next_sibling_;
  }

  if (child.next_sibling_ != nullptr) {
    child.next_sibling_->prev_sibling_ = child.prev_sibling_;
  } else {
    last_child_ = child.prev_sibling_;
  }

  child.parent_ = nullptr;
  child.prev_sibling_ = nullptr;
  child.next_sibling_ = nullptr;
  child.SetOwnerWindowRecursive(nullptr);

  OnChildRemoved(&child);
  MarkLayoutDirty();
}

void Widget::OnChildRemoved(Widget* /*child*/) {}

SizeMetrics Widget::MeasureCore(const MeasureContext& /*ctx*/,
                                Size /*available*/) {
  return {};
}

void Widget::PaintSelf(IRenderContext& /*ctx*/) {}

const ISurfacePainter& Widget::SurfacePainter() const {
  static const DefaultSurfacePainter kFallback;
  return window_ != nullptr ? window_->SurfacePainter()
                            : static_cast<const ISurfacePainter&>(kFallback);
}

void Widget::SetOwnerWindowRecursive(Window* window) {
  window_ = window;
  for (Widget* child = first_child_; child != nullptr;
       child = child->next_sibling_) {
    child->SetOwnerWindowRecursive(window);
  }
}

}  // namespace cppaint
