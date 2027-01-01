#include "cppaint/layout/scrollbar_controller.hpp"

#include <algorithm>

namespace cppaint {

ScrollbarController::ScrollbarController(ScrollOrientation orientation)
    : orientation_(orientation) {}

void ScrollbarController::SetMetrics(Rect track_rect, float content_size,
                                     float viewport_size) {
  track_rect_ = track_rect;
  content_size_ = std::max(0.0f, content_size);
  viewport_size_ = std::max(0.0f, viewport_size);
  scroll_ = std::clamp(scroll_, 0.0f, MaxScroll());
}

float ScrollbarController::MaxScroll() const {
  return std::max(0.0f, content_size_ - viewport_size_);
}

bool ScrollbarController::SetScroll(float scroll) {
  const float clamped = std::clamp(scroll, 0.0f, MaxScroll());
  if (clamped == scroll_) {
    return false;
  }
  scroll_ = clamped;
  return true;
}

Rect ScrollbarController::HitRect() const {
  if (!IsVisible()) {
    return {};
  }
  if (orientation_ == ScrollOrientation::kHorizontal) {
    const float bottom = track_rect_.Bottom();
    return {track_rect_.x, bottom - kHitWidth, track_rect_.width, kHitWidth};
  }
  const float right = track_rect_.Right();
  return {right - kHitWidth, track_rect_.y, kHitWidth, track_rect_.height};
}

Rect ScrollbarController::ThumbRect() const {
  const float max_scroll = MaxScroll();
  if (max_scroll <= 0.0f || content_size_ <= 0.0f) {
    return {};
  }
  if (orientation_ == ScrollOrientation::kHorizontal) {
    if (track_rect_.width <= 0.0f) {
      return {};
    }
    const float thumb_w = std::max(
        kMinThumbHeight, track_rect_.width * (viewport_size_ / content_size_));
    const float clamped_w = std::min(thumb_w, track_rect_.width);
    const float scrollable_track =
        std::max(1.0f, track_rect_.width - clamped_w);
    const float thumb_x =
        track_rect_.x + (scroll_ / max_scroll) * scrollable_track;
    return {thumb_x, track_rect_.Bottom() - kVisualWidth, clamped_w,
            kVisualWidth};
  }
  if (track_rect_.height <= 0.0f) {
    return {};
  }
  const float thumb_h = std::max(
      kMinThumbHeight, track_rect_.height * (viewport_size_ / content_size_));
  const float clamped_h = std::min(thumb_h, track_rect_.height);
  const float scrollable_track = std::max(1.0f, track_rect_.height - clamped_h);
  const float thumb_y =
      track_rect_.y + (scroll_ / max_scroll) * scrollable_track;
  return {track_rect_.Right() - kVisualWidth, thumb_y, kVisualWidth, clamped_h};
}

bool ScrollbarController::OnMouseDown(Point local_point, bool& scroll_changed) {
  scroll_changed = false;
  const Rect hit = HitRect();
  if (!IsVisible() || !hit.Contains(local_point)) {
    return false;
  }

  const Rect thumb = ThumbRect();
  const float page = std::max(1.0f, viewport_size_);

  if (orientation_ == ScrollOrientation::kHorizontal) {
    const Rect thumb_hit{thumb.x, hit.y, thumb.width, hit.height};
    if (thumb_hit.Contains(local_point)) {
      dragging_ = true;
      drag_start_pos_ = local_point.x;
      drag_start_scroll_ = scroll_;
      return true;
    }
    if (local_point.x < thumb.x) {
      scroll_changed = SetScroll(scroll_ - page);
    } else {
      scroll_changed = SetScroll(scroll_ + page);
    }
    return true;
  }

  const Rect thumb_hit{hit.x, thumb.y, hit.width, thumb.height};
  if (thumb_hit.Contains(local_point)) {
    dragging_ = true;
    drag_start_pos_ = local_point.y;
    drag_start_scroll_ = scroll_;
    return true;
  }
  if (local_point.y < thumb.y) {
    scroll_changed = SetScroll(scroll_ - page);
  } else {
    scroll_changed = SetScroll(scroll_ + page);
  }
  return true;
}

bool ScrollbarController::OnMouseMove(Point local_point, bool& scroll_changed,
                                      bool& hover_changed) {
  scroll_changed = false;
  const bool new_hover = IsVisible() && HitRect().Contains(local_point);
  hover_changed = (new_hover != hovered_);
  hovered_ = new_hover;

  if (!dragging_) {
    return false;
  }

  const Rect thumb = ThumbRect();
  if (orientation_ == ScrollOrientation::kHorizontal) {
    const float scrollable_track =
        std::max(1.0f, track_rect_.width - thumb.width);
    const float delta_x = local_point.x - drag_start_pos_;
    scroll_changed = SetScroll(
        drag_start_scroll_ + (delta_x / scrollable_track) * MaxScroll());
    return true;
  }

  const float scrollable_track =
      std::max(1.0f, track_rect_.height - thumb.height);
  const float delta_y = local_point.y - drag_start_pos_;
  scroll_changed = SetScroll(
      drag_start_scroll_ + (delta_y / scrollable_track) * MaxScroll());
  return true;
}

bool ScrollbarController::OnMouseUp(bool& state_changed) {
  state_changed = dragging_;
  dragging_ = false;
  return state_changed;
}

bool ScrollbarController::OnMouseLeave() {
  if (!hovered_) {
    return false;
  }
  hovered_ = false;
  return true;
}

bool ScrollbarController::OnMouseWheel(float wheel_delta, float step) {
  if (!IsVisible()) {
    return false;
  }
  return SetScroll(scroll_ - wheel_delta * step);
}

void ScrollbarController::Paint(IRenderContext& ctx) const {
  if (!IsVisible()) {
    return;
  }
  const Theme& theme = ctx.CurrentTheme();
  if (hovered_ || dragging_) {
    Color track_bg = theme.bg_control;
    track_bg.a = 0.65f;
    if (orientation_ == ScrollOrientation::kHorizontal) {
      ctx.FillRoundedRect(
          {track_rect_.x, track_rect_.Bottom() - kVisualWidth,
           track_rect_.width, kVisualWidth},
          kVisualWidth * 0.5f, track_bg);
    } else {
      ctx.FillRoundedRect(
          {track_rect_.Right() - kVisualWidth, track_rect_.y, kVisualWidth,
           track_rect_.height},
          kVisualWidth * 0.5f, track_bg);
    }
  }

  const Rect thumb = ThumbRect();
  Color thumb_color = theme.border;
  if (dragging_) {
    thumb_color = theme.accent;
  } else if (hovered_) {
    thumb_color = theme.text_disabled;
  }
  ctx.FillRoundedRect(thumb, kVisualWidth * 0.5f, thumb_color);
}

}  // namespace cppaint
