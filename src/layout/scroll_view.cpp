#include "cppaint/layout/scroll_view.hpp"

#include <algorithm>
#include <cmath>

namespace cppaint {

void ScrollView::SetContent(Widget& content) {
  if (content_ == &content) {
    return;
  }
  if (content_ != nullptr) {
    RemoveChild(*content_);
  }
  content_ = &content;
  AddChild(content);
}

void ScrollView::OnChildRemoved(Widget* child) {
  if (content_ == child) {
    content_ = nullptr;
    content_height_ = 0.0f;
    scroll_y_ = 0.0f;
  }
}

float ScrollView::MaxScrollY() const {
  return std::max(0.0f, content_height_ - bounds_.height);
}

void ScrollView::SetScrollY(float scroll_y) {
  const float clamped = std::clamp(scroll_y, 0.0f, MaxScrollY());
  if (clamped == scroll_y_) {
    return;
  }
  scroll_y_ = clamped;
  ArrangeContent();
  MarkPaintDirty();
}

SizeMetrics ScrollView::MeasureCore(const MeasureContext& ctx, Size available) {
  if (content_ == nullptr || !content_->IsVisible()) {
    content_height_ = 0.0f;
    return {.min = {0.0f, 0.0f},
            .preferred = {0.0f, 0.0f},
            .max = {kUnbounded, kUnbounded}};
  }

  const float content_avail_w =
      std::isfinite(available.width)
          ? std::max(0.0f, available.width - kScrollbarWidth - kScrollbarMargin)
          : kUnbounded;
  const SizeMetrics content_metrics =
      content_->Measure(ctx, {content_avail_w, kUnbounded});
  content_height_ = content_metrics.preferred.height;

  return {
      .min = {0.0f, 0.0f},
      .preferred = {content_metrics.preferred.width + kScrollbarWidth +
                        kScrollbarMargin,
                    std::isfinite(available.height)
                        ? std::min(available.height, content_height_)
                        : content_height_},
      .max = {kUnbounded, kUnbounded},
  };
}

void ScrollView::ArrangeContent() {
  if (content_ == nullptr || !content_->IsVisible()) {
    return;
  }
  const bool needs_bar = MaxScrollY() > 0.0f;
  const float content_w =
      needs_bar ? std::max(0.0f, bounds_.width - kScrollbarWidth - kScrollbarMargin)
                : bounds_.width;
  const float arranged_h = std::max(bounds_.height, content_height_);
  content_->Arrange({0.0f, -scroll_y_, content_w, arranged_h});
}

void ScrollView::Arrange(Rect bounds) {
  bounds_ = bounds;
  scroll_y_ = std::clamp(scroll_y_, 0.0f, MaxScrollY());
  ArrangeContent();
}

Rect ScrollView::ScrollbarThumbRect() const {
  const float max_scroll = MaxScrollY();
  if (max_scroll <= 0.0f || bounds_.height <= 0.0f || content_height_ <= 0.0f) {
    return {};
  }
  const float track_h = std::max(1.0f, bounds_.height - kScrollbarMargin * 2.0f);
  const float thumb_h =
      std::max(24.0f, track_h * (bounds_.height / content_height_));
  const float scrollable_track = std::max(1.0f, track_h - thumb_h);
  const float thumb_y =
      kScrollbarMargin + (scroll_y_ / max_scroll) * scrollable_track;
  return {bounds_.width - kScrollbarWidth - kScrollbarMargin, thumb_y,
          kScrollbarWidth, thumb_h};
}

void ScrollView::Paint(IRenderContext& ctx) {
  if (!IsVisible()) {
    return;
  }
  ctx.PushClip(bounds_.LocalRect());
  Widget::Paint(ctx);

  if (MaxScrollY() > 0.0f) {
    const Theme& theme = ctx.CurrentTheme();
    const Rect thumb = ScrollbarThumbRect();
    const Color thumb_color =
        dragging_thumb_ ? theme.accent : theme.border;
    ctx.FillRoundedRect(thumb, kScrollbarWidth * 0.5f, thumb_color);
  }
  ctx.PopClip();
}

EventResult ScrollView::OnMouseWheel(const MouseEvent& event) {
  if (MaxScrollY() <= 0.0f) {
    return EventResult::kIgnored;
  }
  SetScrollY(scroll_y_ - event.wheel_delta * kWheelStep);
  return EventResult::kHandled;
}

EventResult ScrollView::OnMouseDown(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || MaxScrollY() <= 0.0f) {
    return EventResult::kIgnored;
  }
  const Rect thumb = ScrollbarThumbRect();
  if (thumb.Contains(event.position)) {
    dragging_thumb_ = true;
    drag_start_y_ = event.position.y;
    drag_start_scroll_y_ = scroll_y_;
    MarkPaintDirty();
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

EventResult ScrollView::OnMouseMove(const MouseEvent& event) {
  if (!dragging_thumb_) {
    return EventResult::kIgnored;
  }
  const Rect thumb = ScrollbarThumbRect();
  const float track_h = std::max(1.0f, bounds_.height - kScrollbarMargin * 2.0f);
  const float scrollable_track = std::max(1.0f, track_h - thumb.height);
  const float delta_y = event.position.y - drag_start_y_;
  SetScrollY(drag_start_scroll_y_ + (delta_y / scrollable_track) * MaxScrollY());
  return EventResult::kHandled;
}

EventResult ScrollView::OnMouseUp(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || !dragging_thumb_) {
    return EventResult::kIgnored;
  }
  dragging_thumb_ = false;
  MarkPaintDirty();
  return EventResult::kHandled;
}

}  // namespace cppaint
