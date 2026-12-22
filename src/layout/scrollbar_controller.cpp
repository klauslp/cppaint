#include "cppaint/layout/scrollbar_controller.hpp"

#include <algorithm>

namespace cppaint {

void ScrollbarController::SetMetrics(Rect track_rect, float content_height,
                                     float viewport_height) {
  track_rect_ = track_rect;
  content_height_ = std::max(0.0f, content_height);
  viewport_height_ = std::max(0.0f, viewport_height);
  scroll_y_ = std::clamp(scroll_y_, 0.0f, MaxScrollY());
}

float ScrollbarController::MaxScrollY() const {
  return std::max(0.0f, content_height_ - viewport_height_);
}

bool ScrollbarController::SetScrollY(float scroll_y) {
  const float clamped = std::clamp(scroll_y, 0.0f, MaxScrollY());
  if (clamped == scroll_y_) {
    return false;
  }
  scroll_y_ = clamped;
  return true;
}

Rect ScrollbarController::HitRect() const {
  if (!IsVisible()) {
    return {};
  }
  const float right = track_rect_.Right();
  return {right - kHitWidth, track_rect_.y, kHitWidth, track_rect_.height};
}

Rect ScrollbarController::ThumbRect() const {
  const float max_scroll = MaxScrollY();
  if (max_scroll <= 0.0f || track_rect_.height <= 0.0f ||
      content_height_ <= 0.0f) {
    return {};
  }
  const float thumb_h = std::max(
      kMinThumbHeight, track_rect_.height * (viewport_height_ / content_height_));
  const float clamped_thumb_h = std::min(thumb_h, track_rect_.height);
  const float scrollable_track =
      std::max(1.0f, track_rect_.height - clamped_thumb_h);
  const float thumb_y =
      track_rect_.y + (scroll_y_ / max_scroll) * scrollable_track;
  return {track_rect_.Right() - kVisualWidth, thumb_y, kVisualWidth,
          clamped_thumb_h};
}

bool ScrollbarController::OnMouseDown(Point local_point, bool& scroll_changed) {
  scroll_changed = false;
  if (!IsVisible() || !HitRect().Contains(local_point)) {
    return false;
  }

  const Rect thumb = ThumbRect();
  const Rect thumb_hit{HitRect().x, thumb.y, HitRect().width, thumb.height};
  if (thumb_hit.Contains(local_point)) {
    dragging_ = true;
    drag_start_y_ = local_point.y;
    drag_start_scroll_y_ = scroll_y_;
    return true;
  }

  // Click on track above or below thumb -> page scroll.
  const float page = std::max(1.0f, viewport_height_);
  if (local_point.y < thumb.y) {
    scroll_changed = SetScrollY(scroll_y_ - page);
  } else {
    scroll_changed = SetScrollY(scroll_y_ + page);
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
  const float scrollable_track =
      std::max(1.0f, track_rect_.height - thumb.height);
  const float delta_y = local_point.y - drag_start_y_;
  scroll_changed =
      SetScrollY(drag_start_scroll_y_ + (delta_y / scrollable_track) * MaxScrollY());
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
  return SetScrollY(scroll_y_ - wheel_delta * step);
}

void ScrollbarController::Paint(IRenderContext& ctx) const {
  if (!IsVisible()) {
    return;
  }
  const Theme& theme = ctx.CurrentTheme();
  if (hovered_ || dragging_) {
    Color track_bg = theme.bg_control;
    track_bg.a = 0.65f;
    ctx.FillRoundedRect(
        {track_rect_.Right() - kVisualWidth, track_rect_.y, kVisualWidth,
         track_rect_.height},
        kVisualWidth * 0.5f, track_bg);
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
