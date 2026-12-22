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
  const Size text_size =
      ctx.TextMeasurer().MeasureText(text_, theme.DefaultFont(), kUnbounded);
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
  static const DefaultStylePainter kFallbackPainter;
  const IStylePainter& painter =
      OwnerWindow() != nullptr ? OwnerWindow()->StylePainter()
                               : static_cast<const IStylePainter&>(kFallbackPainter);
  painter.PaintButton(ctx, bounds_.LocalRect(), text_, state_, style_override_);
}

}  // namespace cppaint
