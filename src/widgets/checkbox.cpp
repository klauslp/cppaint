#include "cppaint/widgets/checkbox.hpp"

#include <algorithm>
#include <utility>

namespace cppaint {

Checkbox::Checkbox() { SetFocusable(true); }

Checkbox::Checkbox(std::string text, bool checked)
    : text_(std::move(text)), checked_(checked) {
  SetFocusable(true);
}

void Checkbox::SetText(std::string text) {
  if (text_ == text) {
    return;
  }
  text_ = std::move(text);
  MarkLayoutDirty();
  MarkPaintDirty();
}

void Checkbox::SetChecked(bool checked) {
  if (checked_ == checked) {
    return;
  }
  checked_ = checked;
  MarkPaintDirty();
}

void Checkbox::Toggle() {
  checked_ = !checked_;
  MarkPaintDirty();
  if (on_changed) {
    on_changed(checked_);
  }
}

EventResult Checkbox::OnMouseDown(const MouseEvent& event) {
  if (state_.disabled || event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  state_.pressed = true;
  MarkPaintDirty();
  return EventResult::kHandled;
}

EventResult Checkbox::OnMouseUp(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || !state_.pressed) {
    return EventResult::kIgnored;
  }
  state_.pressed = false;
  MarkPaintDirty();

  if (!state_.disabled && bounds_.LocalRect().Contains(event.position)) {
    Toggle();
  }
  return EventResult::kHandled;
}

EventResult Checkbox::OnKeyDown(const KeyEvent& event) {
  if (state_.disabled) {
    return EventResult::kIgnored;
  }
  if (event.key_code == key_code::kSpace ||
      event.key_code == key_code::kEnter) {
    Toggle();
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

SizeMetrics Checkbox::MeasureCore(const MeasureContext& ctx,
                                  Size /*available*/) {
  const Theme& theme = ctx.CurrentTheme();
  const Size text_size =
      ctx.TextMeasurer().MeasureText(text_, theme.DefaultFont(), kUnbounded);
  const float height = std::max(kBoxSize, text_size.height) + 4.0f;
  const float width =
      kBoxSize + (text_.empty() ? 0.0f : kGap + text_size.width);
  return {
      .min = {width, height},
      .preferred = {width, height},
      .max = {kUnbounded, height},
  };
}

void Checkbox::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  const float box_y = (local.height - kBoxSize) * 0.5f;
  const Rect box_rect{0.0f, box_y, kBoxSize, kBoxSize};

  Color box_fill = theme.bg_control;
  if (checked_) {
    box_fill = theme.accent;
  } else if (!state_.disabled) {
    if (state_.pressed) {
      box_fill = theme.bg_pressed;
    } else if (state_.hovered) {
      box_fill = theme.bg_hover;
    }
  }

  const float radius = std::min(theme.corner_radius, 4.0f);
  ctx.FillRoundedRect(box_rect, radius, box_fill);
  ctx.StrokeRoundedRect(box_rect, radius,
                        state_.focused || checked_ ? theme.accent : theme.border,
                        state_.focused ? 1.5f : 1.0f);

  if (checked_) {
    const Color check_color = Color::FromRgba8(255, 255, 255);
    const Point p1{box_rect.x + 4.0f, box_rect.y + 9.5f};
    const Point p2{box_rect.x + 7.5f, box_rect.y + 13.0f};
    const Point p3{box_rect.x + 14.0f, box_rect.y + 5.0f};
    ctx.DrawLine(p1, p2, check_color, 2.0f);
    ctx.DrawLine(p2, p3, check_color, 2.0f);
  }

  if (!text_.empty()) {
    const float text_x = kBoxSize + kGap;
    const Rect text_rect{text_x, 0.0f, std::max(0.0f, local.width - text_x),
                         local.height};
    const Color text_color =
        state_.disabled ? theme.text_disabled : theme.text_primary;
    ctx.DrawString(text_, text_rect, theme.DefaultFont(), text_color,
                   TextAlignment::kLeading, TextAlignment::kCenter);
  }
}

}  // namespace cppaint
