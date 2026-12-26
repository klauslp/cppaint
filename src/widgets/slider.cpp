#include "cppaint/widgets/slider.hpp"

#include <algorithm>
#include <cmath>

namespace cppaint {

Slider::Slider() { SetFocusable(true); }

Slider::Slider(float min_value, float max_value, float initial_value)
    : min_value_(min_value), max_value_(std::max(min_value, max_value)) {
  SetFocusable(true);
  value_ = std::clamp(initial_value, min_value_, max_value_);
}

void Slider::SetRange(float min_value, float max_value) {
  min_value_ = min_value;
  max_value_ = std::max(min_value, max_value);
  SetValueInternal(value_, false);
}

void Slider::SetValue(float value) { SetValueInternal(value, false); }

void Slider::SetStep(float step) { step_ = std::max(0.0f, step); }

void Slider::SetValueInternal(float value, bool notify) {
  float clamped = std::clamp(value, min_value_, max_value_);
  if (step_ > 0.0f) {
    const float steps = std::round((clamped - min_value_) / step_);
    clamped = std::clamp(min_value_ + steps * step_, min_value_, max_value_);
  }
  if (clamped == value_) {
    return;
  }
  value_ = clamped;
  MarkPaintDirty();
  if (notify && on_changed) {
    on_changed(value_);
  }
}

void Slider::UpdateFromLocalX(float local_x) {
  const float half_thumb = kThumbSize * 0.5f;
  const float usable_w = std::max(1.0f, bounds_.width - kThumbSize);
  const float ratio = std::clamp((local_x - half_thumb) / usable_w, 0.0f, 1.0f);
  SetValueInternal(min_value_ + ratio * (max_value_ - min_value_), true);
}

EventResult Slider::OnMouseDown(const MouseEvent& event) {
  if (state_.disabled || event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  state_.pressed = true;
  UpdateFromLocalX(event.position.x);
  MarkPaintDirty();
  return EventResult::kHandled;
}

EventResult Slider::OnMouseMove(const MouseEvent& event) {
  if (!state_.pressed || state_.disabled) {
    return EventResult::kIgnored;
  }
  UpdateFromLocalX(event.position.x);
  return EventResult::kHandled;
}

EventResult Slider::OnMouseUp(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || !state_.pressed) {
    return EventResult::kIgnored;
  }
  state_.pressed = false;
  MarkPaintDirty();
  return EventResult::kHandled;
}

EventResult Slider::OnKeyDown(const KeyEvent& event) {
  if (state_.disabled) {
    return EventResult::kIgnored;
  }
  const float delta =
      step_ > 0.0f ? step_ : std::max(1.0f, (max_value_ - min_value_) * 0.05f);

  switch (event.key_code) {
    case key_code::kLeft:
    case key_code::kDown:
      SetValueInternal(value_ - delta, true);
      return EventResult::kHandled;
    case key_code::kRight:
    case key_code::kUp:
      SetValueInternal(value_ + delta, true);
      return EventResult::kHandled;
    case key_code::kHome:
      SetValueInternal(min_value_, true);
      return EventResult::kHandled;
    case key_code::kEnd:
      SetValueInternal(max_value_, true);
      return EventResult::kHandled;
    default:
      return EventResult::kIgnored;
  }
}

SizeMetrics Slider::MeasureCore(const MeasureContext& /*ctx*/,
                                Size /*available*/) {
  return {
      .min = {60.0f, kControlHeight},
      .preferred = {160.0f, kControlHeight},
      .max = {kUnbounded, kControlHeight},
  };
}

void Slider::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  const float half_thumb = kThumbSize * 0.5f;
  const float track_w = std::max(1.0f, local.width - kThumbSize);
  const float track_y = (local.height - kTrackHeight) * 0.5f;

  const float span = max_value_ - min_value_;
  const float ratio =
      span > 0.0f ? std::clamp((value_ - min_value_) / span, 0.0f, 1.0f) : 0.0f;
  const float fill_w = track_w * ratio;

  // Background track.
  const Rect track_rect{half_thumb, track_y, track_w, kTrackHeight};
  ctx.FillRoundedRect(track_rect, kTrackHeight * 0.5f, theme.border);

  // Active filled portion.
  if (fill_w > 0.0f) {
    const Rect active_rect{half_thumb, track_y, fill_w, kTrackHeight};
    SurfacePainter().PaintBarFill(ctx, active_rect, theme.accent,
                                  kTrackHeight * 0.5f);
  }

  // Thumb handle.
  const float thumb_x = fill_w;
  const float thumb_y = (local.height - kThumbSize) * 0.5f;
  const Rect thumb_rect{thumb_x, thumb_y, kThumbSize, kThumbSize};

  StyleOverride thumb_style = style_override_;
  thumb_style.corner_radius = half_thumb;
  if (!state_.disabled && state_.pressed) {
    thumb_style.background = theme.accent;
  }
  SurfacePainter().PaintControl(ctx, thumb_rect, state_, thumb_style,
                                ControlVariant::kDefault);
}

}  // namespace cppaint
