#include "cppaint/layout/splitter.hpp"

#include <algorithm>
#include <cmath>

namespace cppaint {

Splitter::Splitter(SplitOrientation orientation) : orientation_(orientation) {}

void Splitter::SetPanes(Widget& first, Widget& second) {
  if (first_ != nullptr) {
    RemoveChild(*first_);
  }
  if (second_ != nullptr) {
    RemoveChild(*second_);
  }
  first_ = &first;
  second_ = &second;
  AddChild(first);
  AddChild(second);
}

void Splitter::SetRatio(float ratio) {
  const float clamped = std::clamp(ratio, 0.05f, 0.95f);
  if (clamped == ratio_) {
    return;
  }
  ratio_ = clamped;
  MarkLayoutDirty();
}

void Splitter::SetMinPaneSize(float min_size) {
  min_pane_size_ = std::max(0.0f, min_size);
  MarkLayoutDirty();
}

void Splitter::OnChildRemoved(Widget* child) {
  if (first_ == child) {
    first_ = nullptr;
  }
  if (second_ == child) {
    second_ = nullptr;
  }
}

bool Splitter::BothPanesVisible() const {
  return first_ != nullptr && first_->IsVisible() && second_ != nullptr &&
         second_->IsVisible();
}

float Splitter::ComputeFirstSize(float total_main) const {
  const float usable = std::max(0.0f, total_main - kHandleThickness);
  const float min_clamped = std::min(min_pane_size_, usable * 0.5f);
  return std::clamp(usable * ratio_, min_clamped, usable - min_clamped);
}

Rect Splitter::HandleRect() const {
  if (!BothPanesVisible()) {
    return {};
  }
  if (orientation_ == SplitOrientation::kHorizontal) {
    const float first_w = ComputeFirstSize(bounds_.width);
    return {first_w, 0.0f, kHandleThickness, bounds_.height};
  }
  const float first_h = ComputeFirstSize(bounds_.height);
  return {0.0f, first_h, bounds_.width, kHandleThickness};
}

SizeMetrics Splitter::MeasureCore(const MeasureContext& ctx, Size available) {
  const bool first_vis = first_ != nullptr && first_->IsVisible();
  const bool second_vis = second_ != nullptr && second_->IsVisible();

  if (first_vis != second_vis) {
    Widget* only = first_vis ? first_ : second_;
    return only->Measure(ctx, available);
  }
  if (!first_vis && !second_vis) {
    return {};
  }

  const bool horizontal = (orientation_ == SplitOrientation::kHorizontal);
  const float total_main = horizontal ? available.width : available.height;

  if (std::isfinite(total_main)) {
    const float first_main = ComputeFirstSize(total_main);
    const float second_main =
        std::max(0.0f, total_main - kHandleThickness - first_main);
    first_->Measure(ctx, horizontal ? Size{first_main, available.height}
                                    : Size{available.width, first_main});
    second_->Measure(ctx, horizontal ? Size{second_main, available.height}
                                     : Size{available.width, second_main});
  } else {
    first_->Measure(ctx, available);
    second_->Measure(ctx, available);
  }

  return {
      .min = {min_pane_size_ * 2.0f + kHandleThickness, min_pane_size_},
      .preferred = {std::isfinite(available.width) ? available.width : 300.0f,
                    std::isfinite(available.height) ? available.height : 200.0f},
      .max = {kUnbounded, kUnbounded},
  };
}

void Splitter::Arrange(Rect bounds) {
  bounds_ = bounds;
  const bool first_vis = first_ != nullptr && first_->IsVisible();
  const bool second_vis = second_ != nullptr && second_->IsVisible();

  if (first_vis != second_vis) {
    Widget* only = first_vis ? first_ : second_;
    only->Arrange({0.0f, 0.0f, bounds.width, bounds.height});
    return;
  }
  if (!first_vis && !second_vis) {
    return;
  }

  const bool horizontal = (orientation_ == SplitOrientation::kHorizontal);

  if (horizontal) {
    const float first_w = ComputeFirstSize(bounds.width);
    const float second_x = first_w + kHandleThickness;
    const float second_w = std::max(0.0f, bounds.width - second_x);
    first_->Arrange({0.0f, 0.0f, first_w, bounds.height});
    second_->Arrange({second_x, 0.0f, second_w, bounds.height});
  } else {
    const float first_h = ComputeFirstSize(bounds.height);
    const float second_y = first_h + kHandleThickness;
    const float second_h = std::max(0.0f, bounds.height - second_y);
    first_->Arrange({0.0f, 0.0f, bounds.width, first_h});
    second_->Arrange({0.0f, second_y, bounds.width, second_h});
  }
}

Widget* Splitter::HitTest(Point local_point) {
  if (!IsVisible() || !bounds_.LocalRect().Contains(local_point)) {
    return nullptr;
  }
  if (HandleRect().Contains(local_point)) {
    return this;
  }
  return Widget::HitTest(local_point);
}

CursorType Splitter::CursorAt(Point local_point) const {
  if (dragging_ || HandleRect().Contains(local_point)) {
    return orientation_ == SplitOrientation::kHorizontal
               ? CursorType::kSizeHorizontal
               : CursorType::kSizeVertical;
  }
  return CursorType::kArrow;
}

EventResult Splitter::OnMouseDown(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft ||
      !HandleRect().Contains(event.position)) {
    return EventResult::kIgnored;
  }
  dragging_ = true;
  MarkPaintDirty();
  return EventResult::kHandled;
}

EventResult Splitter::OnMouseMove(const MouseEvent& event) {
  const bool over_handle = HandleRect().Contains(event.position);
  if (over_handle != handle_hovered_) {
    handle_hovered_ = over_handle;
    MarkPaintDirty();
  }

  if (!dragging_) {
    return EventResult::kIgnored;
  }

  const bool horizontal = (orientation_ == SplitOrientation::kHorizontal);
  const float total_main = horizontal ? bounds_.width : bounds_.height;
  const float usable = std::max(1.0f, total_main - kHandleThickness);
  const float pos = horizontal ? event.position.x : event.position.y;
  const float new_ratio =
      std::clamp((pos - kHandleThickness * 0.5f) / usable, 0.05f, 0.95f);

  if (new_ratio != ratio_) {
    ratio_ = new_ratio;
    MarkLayoutDirty();
    Arrange(bounds_);
    MarkPaintDirty();
  }
  return EventResult::kHandled;
}

EventResult Splitter::OnMouseUp(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || !dragging_) {
    return EventResult::kIgnored;
  }
  dragging_ = false;
  MarkPaintDirty();
  return EventResult::kHandled;
}

void Splitter::OnMouseLeave() {
  Widget::OnMouseLeave();
  if (handle_hovered_) {
    handle_hovered_ = false;
    MarkPaintDirty();
  }
}

void Splitter::Paint(IRenderContext& ctx) {
  if (!IsVisible()) {
    return;
  }
  PaintSelf(ctx);
  for (Widget* child = FirstChild(); child != nullptr;
       child = child->NextSibling()) {
    if (!child->IsVisible()) {
      continue;
    }
    ctx.PushOffset(child->Bounds().Origin());
    ctx.PushClip(child->Bounds().LocalRect());
    child->Paint(ctx);
    ctx.PopClip();
    ctx.PopOffset();
  }
}

void Splitter::PaintSelf(IRenderContext& ctx) {
  if (!BothPanesVisible()) {
    return;
  }
  const Theme& theme = ctx.CurrentTheme();
  const Rect handle = HandleRect();
  const Color color =
      (dragging_ || handle_hovered_) ? theme.accent : theme.border;

  if (orientation_ == SplitOrientation::kHorizontal) {
    const float mid_x = handle.x + handle.width * 0.5f;
    ctx.DrawLine({mid_x, 4.0f}, {mid_x, std::max(4.0f, handle.height - 4.0f)},
                 color, (dragging_ || handle_hovered_) ? 2.0f : 1.0f);
  } else {
    const float mid_y = handle.y + handle.height * 0.5f;
    ctx.DrawLine({4.0f, mid_y}, {std::max(4.0f, handle.width - 4.0f), mid_y},
                 color, (dragging_ || handle_hovered_) ? 2.0f : 1.0f);
  }
}

}  // namespace cppaint
