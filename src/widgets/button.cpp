#include "cppaint/widgets/button.hpp"

#include <utility>

#include "cppaint/widgets/window.hpp"

namespace cppaint {

Button::Button() { SetFocusable(true); }

Button::Button(std::string text) : text_(std::move(text)) {
  SetFocusable(true);
}

void Button::SetText(std::string text) {
  if (text_ == text) {
    return;
  }
  text_ = std::move(text);
  MarkLayoutDirty();
  MarkPaintDirty();
}

EventResult Button::OnMouseDown(const MouseEvent& event) {
  if (state_.disabled || event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  state_.pressed = true;
  MarkPaintDirty();
  return EventResult::kHandled;
}

EventResult Button::OnMouseUp(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || !state_.pressed) {
    return EventResult::kIgnored;
  }
  state_.pressed = false;
  MarkPaintDirty();

  if (!state_.disabled && bounds_.LocalRect().Contains(event.position) &&
      on_click) {
    on_click();
  }
  return EventResult::kHandled;
}

EventResult Button::OnKeyDown(const KeyEvent& event) {
  if (state_.disabled) {
    return EventResult::kIgnored;
  }
  if (event.key_code == key_code::kSpace ||
      event.key_code == key_code::kEnter) {
    if (on_click) {
      on_click();
    }
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

void Button::OnMouseLeave() {
  if (state_.hovered) {
    state_.hovered = false;
    MarkPaintDirty();
  }
}

SizeMetrics Button::MeasureCore(const MeasureContext& ctx, Size /*available*/) {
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

void Button::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();
  SurfacePainter().PaintControl(ctx, local, state_, style_override_,
                                ControlVariant::kDefault);

  FontDesc font = theme.DefaultFont();
  if (style_override_.font_size.has_value()) {
    font.size = *style_override_.font_size;
  }
  const Color text_color =
      state_.disabled ? theme.text_disabled
                      : style_override_.foreground.value_or(theme.text_primary);
  ctx.DrawString(text_, local, font, text_color, TextAlignment::kCenter,
                 TextAlignment::kCenter, TextOverflow::kEllipsis);
}

}  // namespace cppaint
