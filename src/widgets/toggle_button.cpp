#include "cppaint/widgets/toggle_button.hpp"

#include <utility>

namespace cppaint {

ToggleButton::ToggleButton() { SetFocusable(true); }

ToggleButton::ToggleButton(std::string text, bool toggled)
    : text_(std::move(text)), toggled_(toggled) {
  SetFocusable(true);
}

void ToggleButton::SetText(std::string text) {
  if (text_ == text) {
    return;
  }
  text_ = std::move(text);
  MarkLayoutDirty();
  MarkPaintDirty();
}

void ToggleButton::SetToggled(bool toggled) {
  if (toggled_ == toggled) {
    return;
  }
  toggled_ = toggled;
  MarkPaintDirty();
}

void ToggleButton::ToggleFromUser() {
  toggled_ = !toggled_;
  MarkPaintDirty();
  if (on_toggled) {
    on_toggled(toggled_);
  }
}

EventResult ToggleButton::OnMouseDown(const MouseEvent& event) {
  if (state_.disabled || event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  state_.pressed = true;
  MarkPaintDirty();
  return EventResult::kHandled;
}

EventResult ToggleButton::OnMouseUp(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || !state_.pressed) {
    return EventResult::kIgnored;
  }
  state_.pressed = false;
  MarkPaintDirty();
  if (!state_.disabled && bounds_.LocalRect().Contains(event.position)) {
    ToggleFromUser();
  }
  return EventResult::kHandled;
}

EventResult ToggleButton::OnKeyDown(const KeyEvent& event) {
  if (state_.disabled) {
    return EventResult::kIgnored;
  }
  if (event.key_code == key_code::kSpace ||
      event.key_code == key_code::kEnter) {
    ToggleFromUser();
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

SizeMetrics ToggleButton::MeasureCore(const MeasureContext& ctx,
                                      Size /*available*/) {
  const Theme& theme = ctx.CurrentTheme();
  FontDesc font = theme.DefaultFont();
  if (style_override_.font_size.has_value()) {
    font.size = *style_override_.font_size;
  }
  const Size text_size =
      ctx.TextMeasurer().MeasureText(text_, font, kUnbounded);
  const Size padded{
      text_size.width + theme.padding_x * 2.0f,
      text_size.height + theme.padding_y * 2.0f,
  };
  return {
      .min = padded,
      .preferred = padded,
      .max = {kUnbounded, padded.height},
  };
}

void ToggleButton::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  StyleOverride eff_style = style_override_;
  WidgetState eff_state = state_;
  if (toggled_ && !state_.disabled) {
    if (!eff_style.background.has_value()) {
      Color fill = theme.accent;
      fill.a = state_.pressed ? 0.45f : (state_.hovered ? 0.35f : 0.25f);
      eff_style.background = fill;
    }
    if (!eff_style.border.has_value()) {
      eff_style.border = theme.accent;
    }
    eff_state.focused = true;
  }

  SurfacePainter().PaintControl(ctx, local, eff_state, eff_style,
                                ControlVariant::kDefault);

  FontDesc font = theme.DefaultFont();
  if (style_override_.font_size.has_value()) {
    font.size = *style_override_.font_size;
  }
  if (toggled_) {
    font.weight = FontWeight::kSemiBold;
  }
  const Color text_color =
      state_.disabled ? theme.text_disabled
                      : style_override_.foreground.value_or(theme.text_primary);
  ctx.DrawString(text_, local, font, text_color, TextAlignment::kCenter,
                 TextAlignment::kCenter, TextOverflow::kEllipsis);
}

}  // namespace cppaint
