#include "cppaint/widgets/text_box.hpp"

#include <algorithm>
#include <utility>

#include "cppaint/widgets/window.hpp"

namespace cppaint {

namespace {

std::string EncodeUtf8(uint32_t cp) {
  std::string out;
  if (cp <= 0x7F) {
    out.push_back(static_cast<char>(cp));
  } else if (cp <= 0x7FF) {
    out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp <= 0xFFFF) {
    out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp <= 0x10FFFF) {
    out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
  return out;
}

bool IsUtf8Continuation(char c) {
  return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
}

}  // namespace

TextBox::TextBox() { SetFocusable(true); }

TextBox::TextBox(std::string text) : text_(std::move(text)) {
  SetFocusable(true);
  caret_ = text_.size();
  selection_anchor_ = caret_;
}

void TextBox::SetText(std::string text) {
  if (text_ == text) {
    return;
  }
  text_ = std::move(text);
  caret_ = text_.size();
  selection_anchor_ = caret_;
  EnsureCaretVisible();
  MarkPaintDirty();
}

void TextBox::SetPlaceholder(std::string placeholder) {
  if (placeholder_ == placeholder) {
    return;
  }
  placeholder_ = std::move(placeholder);
  MarkPaintDirty();
}

void TextBox::SelectAll() {
  selection_anchor_ = 0;
  caret_ = text_.size();
  EnsureCaretVisible();
  MarkPaintDirty();
}

size_t TextBox::SelectionStart() const {
  return std::min(caret_, selection_anchor_);
}

size_t TextBox::SelectionEnd() const {
  return std::max(caret_, selection_anchor_);
}

std::string_view TextBox::SelectedText() const {
  if (!HasSelection()) {
    return {};
  }
  const size_t start = SelectionStart();
  return std::string_view(text_).substr(start, SelectionEnd() - start);
}

void TextBox::DeleteSelection() {
  if (!HasSelection()) {
    return;
  }
  const size_t start = SelectionStart();
  text_.erase(start, SelectionEnd() - start);
  caret_ = start;
  selection_anchor_ = start;
}

void TextBox::InsertUtf8(std::string_view utf8) {
  if (HasSelection()) {
    DeleteSelection();
  }
  text_.insert(caret_, utf8);
  caret_ += utf8.size();
  selection_anchor_ = caret_;
  EnsureCaretVisible();
  NotifyChanged();
}

void TextBox::NotifyChanged() {
  MarkPaintDirty();
  if (on_text_changed) {
    on_text_changed(text_);
  }
}

size_t TextBox::PrevCharBoundary(size_t index) const {
  if (index == 0) {
    return 0;
  }
  size_t pos = index - 1;
  while (pos > 0 && IsUtf8Continuation(text_[pos])) {
    --pos;
  }
  return pos;
}

size_t TextBox::NextCharBoundary(size_t index) const {
  if (index >= text_.size()) {
    return text_.size();
  }
  size_t pos = index + 1;
  while (pos < text_.size() && IsUtf8Continuation(text_[pos])) {
    ++pos;
  }
  return pos;
}

void TextBox::EnsureCaretVisible() {
  Window* win = OwnerWindow();
  if (win == nullptr) {
    scroll_x_ = 0.0f;
    return;
  }
  const float inner_w = std::max(1.0f, bounds_.width - kHorizontalPadding * 2.0f);
  const float caret_x = win->PlatformWindow().TextMeasurer().MeasureCaretX(
      text_, win->CurrentTheme().DefaultFont(), caret_);

  if (caret_x < scroll_x_) {
    scroll_x_ = caret_x;
  } else if (caret_x > scroll_x_ + inner_w) {
    scroll_x_ = caret_x - inner_w;
  }
  if (scroll_x_ < 0.0f) {
    scroll_x_ = 0.0f;
  }
}

size_t TextBox::HitTestLocalX(float local_x) const {
  Window* win = OwnerWindow();
  if (win == nullptr) {
    return text_.size();
  }
  const float text_x = local_x - kHorizontalPadding + scroll_x_;
  return win->PlatformWindow().TextMeasurer().HitTestTextX(
      text_, win->CurrentTheme().DefaultFont(), text_x);
}

CursorType TextBox::CursorAt(Point /*local_point*/) const {
  return state_.disabled ? CursorType::kArrow : CursorType::kIBeam;
}

EventResult TextBox::OnMouseDown(const MouseEvent& event) {
  if (state_.disabled || event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  state_.pressed = true;
  caret_ = HitTestLocalX(event.position.x);
  if (!event.shift) {
    selection_anchor_ = caret_;
  }
  EnsureCaretVisible();
  MarkPaintDirty();
  return EventResult::kHandled;
}

EventResult TextBox::OnMouseMove(const MouseEvent& event) {
  if (!state_.pressed || state_.disabled) {
    return EventResult::kIgnored;
  }
  caret_ = HitTestLocalX(event.position.x);
  EnsureCaretVisible();
  MarkPaintDirty();
  return EventResult::kHandled;
}

EventResult TextBox::OnMouseUp(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || !state_.pressed) {
    return EventResult::kIgnored;
  }
  state_.pressed = false;
  return EventResult::kHandled;
}

EventResult TextBox::OnKeyDown(const KeyEvent& event) {
  if (state_.disabled) {
    return EventResult::kIgnored;
  }

  // Ctrl shortcuts: A (select all), C (copy), X (cut), V (paste).
  if (event.ctrl) {
    switch (event.key_code) {
      case 'A':
        SelectAll();
        return EventResult::kHandled;
      case 'C':
        if (HasSelection() && OwnerWindow() != nullptr) {
          OwnerWindow()->PlatformWindow().SetClipboardText(SelectedText());
        }
        return EventResult::kHandled;
      case 'X':
        if (HasSelection() && OwnerWindow() != nullptr) {
          OwnerWindow()->PlatformWindow().SetClipboardText(SelectedText());
          DeleteSelection();
          EnsureCaretVisible();
          NotifyChanged();
        }
        return EventResult::kHandled;
      case 'V':
        if (OwnerWindow() != nullptr) {
          std::string clip = OwnerWindow()->PlatformWindow().GetClipboardText();
          // Strip CR/LF for single-line TextBox.
          std::erase_if(clip, [](char c) { return c == '\r' || c == '\n'; });
          if (!clip.empty()) {
            InsertUtf8(clip);
          }
        }
        return EventResult::kHandled;
      default:
        break;
    }
  }

  switch (event.key_code) {
    case key_code::kLeft:
      if (!event.shift && HasSelection()) {
        caret_ = SelectionStart();
        selection_anchor_ = caret_;
      } else {
        caret_ = PrevCharBoundary(caret_);
        if (!event.shift) {
          selection_anchor_ = caret_;
        }
      }
      EnsureCaretVisible();
      MarkPaintDirty();
      return EventResult::kHandled;

    case key_code::kRight:
      if (!event.shift && HasSelection()) {
        caret_ = SelectionEnd();
        selection_anchor_ = caret_;
      } else {
        caret_ = NextCharBoundary(caret_);
        if (!event.shift) {
          selection_anchor_ = caret_;
        }
      }
      EnsureCaretVisible();
      MarkPaintDirty();
      return EventResult::kHandled;

    case key_code::kHome:
      caret_ = 0;
      if (!event.shift) {
        selection_anchor_ = caret_;
      }
      EnsureCaretVisible();
      MarkPaintDirty();
      return EventResult::kHandled;

    case key_code::kEnd:
      caret_ = text_.size();
      if (!event.shift) {
        selection_anchor_ = caret_;
      }
      EnsureCaretVisible();
      MarkPaintDirty();
      return EventResult::kHandled;

    case key_code::kBackspace:
      if (HasSelection()) {
        DeleteSelection();
        EnsureCaretVisible();
        NotifyChanged();
      } else if (caret_ > 0) {
        const size_t prev = PrevCharBoundary(caret_);
        text_.erase(prev, caret_ - prev);
        caret_ = prev;
        selection_anchor_ = caret_;
        EnsureCaretVisible();
        NotifyChanged();
      }
      return EventResult::kHandled;

    case key_code::kDelete:
      if (HasSelection()) {
        DeleteSelection();
        EnsureCaretVisible();
        NotifyChanged();
      } else if (caret_ < text_.size()) {
        const size_t next = NextCharBoundary(caret_);
        text_.erase(caret_, next - caret_);
        EnsureCaretVisible();
        NotifyChanged();
      }
      return EventResult::kHandled;

    case key_code::kEnter:
      if (on_submit) {
        on_submit(text_);
      }
      return EventResult::kHandled;

    default:
      return EventResult::kIgnored;
  }
}

EventResult TextBox::OnTextInput(const TextInputEvent& event) {
  if (state_.disabled || event.codepoint < 0x20 || event.codepoint == 0x7F) {
    return EventResult::kIgnored;
  }
  InsertUtf8(EncodeUtf8(event.codepoint));
  return EventResult::kHandled;
}

void TextBox::OnFocusLost() {
  Widget::OnFocusLost();
  selection_anchor_ = caret_;
}

SizeMetrics TextBox::MeasureCore(const MeasureContext& ctx, Size /*available*/) {
  const Theme& theme = ctx.CurrentTheme();
  const Size line =
      ctx.TextMeasurer().MeasureText("Mg", theme.DefaultFont(), kUnbounded);
  const float height = line.height + theme.padding_y * 2.0f;
  return {
      .min = {80.0f, height},
      .preferred = {200.0f, height},
      .max = {kUnbounded, height},
  };
}

void TextBox::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  ctx.FillRoundedRect(local, theme.corner_radius, theme.bg_control);
  ctx.StrokeRoundedRect(local, theme.corner_radius,
                        state_.focused ? theme.accent : theme.border,
                        state_.focused ? 1.5f : 1.0f);

  const Rect inner = local.Deflate({kHorizontalPadding, 2.0f,
                                    kHorizontalPadding, 2.0f});
  ctx.PushClip(inner);

  const FontDesc font = theme.DefaultFont();
  Window* win = OwnerWindow();

  // Selection highlight.
  if (state_.focused && HasSelection() && win != nullptr) {
    auto& measurer = win->PlatformWindow().TextMeasurer();
    const float sel_start_x =
        inner.x - scroll_x_ + measurer.MeasureCaretX(text_, font, SelectionStart());
    const float sel_end_x =
        inner.x - scroll_x_ + measurer.MeasureCaretX(text_, font, SelectionEnd());
    Color sel_color = theme.accent;
    sel_color.a = 0.35f;
    ctx.FillRect({sel_start_x, inner.y + 2.0f,
                  std::max(0.0f, sel_end_x - sel_start_x),
                  std::max(0.0f, inner.height - 4.0f)},
                 sel_color);
  }

  // Text or placeholder (always single-line; never word-wrap).
  const Rect text_rect{inner.x - scroll_x_, inner.y, 100000.0f, inner.height};
  if (text_.empty() && !placeholder_.empty()) {
    ctx.DrawString(placeholder_, inner, font, theme.text_disabled,
                   TextAlignment::kLeading, TextAlignment::kCenter,
                   TextOverflow::kEllipsis);
  } else if (!text_.empty()) {
    const Color color =
        state_.disabled ? theme.text_disabled : theme.text_primary;
    ctx.DrawString(text_, text_rect, font, color, TextAlignment::kLeading,
                   TextAlignment::kCenter, TextOverflow::kClip);
  }

  // Caret line.
  if (state_.focused && !state_.disabled && win != nullptr) {
    const float caret_x =
        inner.x - scroll_x_ +
        win->PlatformWindow().TextMeasurer().MeasureCaretX(text_, font, caret_);
    ctx.DrawLine({caret_x, inner.y + 3.0f},
                 {caret_x, inner.Bottom() - 3.0f}, theme.text_primary, 1.5f);
  }

  ctx.PopClip();
}

}  // namespace cppaint
