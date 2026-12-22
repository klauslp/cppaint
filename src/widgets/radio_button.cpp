#include "cppaint/widgets/radio_button.hpp"

#include <algorithm>
#include <utility>

namespace cppaint {

RadioButton::RadioButton() { SetFocusable(true); }

RadioButton::RadioButton(std::string text, int group_id, bool selected)
    : text_(std::move(text)), group_id_(group_id), selected_(selected) {
  SetFocusable(true);
}

void RadioButton::SetText(std::string text) {
  if (text_ == text) {
    return;
  }
  text_ = std::move(text);
  MarkLayoutDirty();
  MarkPaintDirty();
}

void RadioButton::DeselectSiblings() {
  Widget* parent = Parent();
  if (parent == nullptr) {
    return;
  }
  for (Widget* child = parent->FirstChild(); child != nullptr;
       child = child->NextSibling()) {
    if (child == this) {
      continue;
    }
    if (auto* sibling = dynamic_cast<RadioButton*>(child)) {
      if (sibling->group_id_ == group_id_ && sibling->selected_) {
        sibling->selected_ = false;
        sibling->MarkPaintDirty();
      }
    }
  }
}

void RadioButton::SetSelected(bool selected) {
  if (selected_ == selected) {
    return;
  }
  selected_ = selected;
  if (selected_) {
    DeselectSiblings();
  }
  MarkPaintDirty();
}

void RadioButton::SelectFromUser() {
  if (selected_) {
    return;
  }
  selected_ = true;
  DeselectSiblings();
  MarkPaintDirty();
  if (on_selected) {
    on_selected();
  }
}

EventResult RadioButton::OnMouseDown(const MouseEvent& event) {
  if (state_.disabled || event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  state_.pressed = true;
  MarkPaintDirty();
  return EventResult::kHandled;
}

EventResult RadioButton::OnMouseUp(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || !state_.pressed) {
    return EventResult::kIgnored;
  }
  state_.pressed = false;
  MarkPaintDirty();
  if (!state_.disabled && bounds_.LocalRect().Contains(event.position)) {
    SelectFromUser();
  }
  return EventResult::kHandled;
}

EventResult RadioButton::OnKeyDown(const KeyEvent& event) {
  if (state_.disabled) {
    return EventResult::kIgnored;
  }
  if (event.key_code == key_code::kSpace ||
      event.key_code == key_code::kEnter) {
    SelectFromUser();
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

SizeMetrics RadioButton::MeasureCore(const MeasureContext& ctx,
                                     Size /*available*/) {
  const Theme& theme = ctx.CurrentTheme();
  const Size text_size =
      ctx.TextMeasurer().MeasureText(text_, theme.DefaultFont(), kUnbounded);
  const float height = std::max(kCircleSize, text_size.height) + 4.0f;
  const float width =
      kCircleSize + (text_.empty() ? 0.0f : kGap + text_size.width);
  return {
      .min = {width, height},
      .preferred = {width, height},
      .max = {kUnbounded, height},
  };
}

void RadioButton::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  const float r = kCircleSize * 0.5f;
  const Point center{r, local.height * 0.5f};

  Color fill = theme.bg_control;
  if (!state_.disabled) {
    if (state_.pressed) {
      fill = theme.bg_pressed;
    } else if (state_.hovered) {
      fill = theme.bg_hover;
    }
  }

  ctx.FillEllipse(center, r, r, fill);
  ctx.StrokeEllipse(center, r, r,
                    state_.focused || selected_ ? theme.accent : theme.border,
                    state_.focused ? 1.5f : 1.0f);

  if (selected_) {
    ctx.FillEllipse(center, r * 0.5f, r * 0.5f, theme.accent);
  }

  if (!text_.empty()) {
    const float text_x = kCircleSize + kGap;
    const Rect text_rect{text_x, 0.0f, std::max(0.0f, local.width - text_x),
                         local.height};
    const Color text_color =
        state_.disabled ? theme.text_disabled : theme.text_primary;
    ctx.DrawString(text_, text_rect, theme.DefaultFont(), text_color,
                   TextAlignment::kLeading, TextAlignment::kCenter,
                   TextOverflow::kEllipsis);
  }
}

}  // namespace cppaint
