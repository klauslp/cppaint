#include "cppaint/widgets/text_area.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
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

bool IsWordChar(char c) {
  const unsigned char uc = static_cast<unsigned char>(c);
  return std::isalnum(uc) != 0 || c == '_';
}

std::vector<std::string> SplitNormalizedLines(std::string_view text) {
  std::vector<std::string> result;
  std::string current;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '\r') {
      result.push_back(std::move(current));
      current.clear();
      if (i + 1 < text.size() && text[i + 1] == '\n') {
        ++i;
      }
    } else if (c == '\n') {
      result.push_back(std::move(current));
      current.clear();
    } else {
      current.push_back(c);
    }
  }
  result.push_back(std::move(current));
  return result;
}

Theme FallbackTheme() { return Theme::Dark(); }

}  // namespace

TextArea::TextArea() { SetFocusable(true); }

TextArea::TextArea(std::string_view text) {
  SetFocusable(true);
  SetText(text);
}

FontDesc TextArea::ActiveFont(const Theme& theme) const {
  FontDesc font = theme.DefaultFont();
  if (style_override_.font_size.has_value()) {
    font.size = *style_override_.font_size;
  }
  if (monospace_) {
    font.family = "Consolas";
  }
  return font;
}

float TextArea::LineHeight(const Theme& theme) const {
  const FontDesc font = ActiveFont(theme);
  if (Window* win = OwnerWindow()) {
    const Size s =
        win->PlatformWindow().TextMeasurer().MeasureText("Mg", font, kUnbounded);
    return std::max(14.0f, s.height + 2.0f);
  }
  return std::max(kFallbackLineHeight, font.size + 6.0f);
}

float TextArea::GutterWidth(const Theme& theme) const {
  if (!show_line_numbers_) {
    return 0.0f;
  }
  size_t digits = 1;
  size_t count = lines_.size();
  while (count >= 10) {
    count /= 10;
    ++digits;
  }
  digits = std::max<size_t>(digits, 3);
  const std::string sample(digits, '9');
  const float w = MeasureLineWidth(sample, ActiveFont(theme));
  return w + 16.0f;
}

Rect TextArea::TextViewportRect(const Theme& theme) const {
  const float gutter_w = GutterWidth(theme);
  const float sb_space =
      ScrollbarController::kVisualWidth + kScrollbarMargin * 2.0f;
  const float right_reserve = v_scrollbar_.IsVisible() ? sb_space : 0.0f;
  const float bottom_reserve = h_scrollbar_.IsVisible() ? sb_space : 0.0f;

  const float x = 1.0f + gutter_w;
  const float y = 1.0f;
  const float w = std::max(0.0f, bounds_.width - x - 1.0f - right_reserve);
  const float h = std::max(0.0f, bounds_.height - y - 1.0f - bottom_reserve);
  return {x, y, w, h};
}

float TextArea::MeasureLineWidth(std::string_view line,
                                 const FontDesc& font) const {
  if (line.empty()) {
    return 0.0f;
  }
  if (Window* win = OwnerWindow()) {
    return win->PlatformWindow()
        .TextMeasurer()
        .MeasureText(line, font, kUnbounded)
        .width;
  }
  return static_cast<float>(line.size()) * kFallbackCharWidth;
}

float TextArea::MeasurePrefixX(size_t line_index, size_t byte_col,
                               const FontDesc& font) const {
  if (line_index >= lines_.size() || byte_col == 0) {
    return 0.0f;
  }
  const std::string& line = lines_[line_index];
  const size_t clamped = std::min(byte_col, line.size());
  if (Window* win = OwnerWindow()) {
    return win->PlatformWindow().TextMeasurer().MeasureCaretX(line, font,
                                                              clamped);
  }
  return static_cast<float>(clamped) * kFallbackCharWidth;
}

void TextArea::RecomputeMaxLineWidth() {
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  const FontDesc font = ActiveFont(theme);
  float max_w = 0.0f;
  for (const auto& line : lines_) {
    max_w = std::max(max_w, static_cast<float>(line.size()));
  }
  // For large buffers avoid measuring every line via DirectWrite on edit;
  // use exact measurement for modest documents and upper-bound estimate when huge.
  if (lines_.size() <= 512) {
    max_line_width_ = 0.0f;
    for (const auto& line : lines_) {
      max_line_width_ = std::max(max_line_width_, MeasureLineWidth(line, font));
    }
  } else {
    max_line_width_ = max_w * kFallbackCharWidth;
  }
}

void TextArea::SyncScrollbarMetrics() {
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  const float gutter_w = GutterWidth(theme);
  const float line_h = LineHeight(theme);
  const float sb_space =
      ScrollbarController::kVisualWidth + kScrollbarMargin * 2.0f;

  const float full_w = std::max(0.0f, bounds_.width - 2.0f - gutter_w);
  const float full_h = std::max(0.0f, bounds_.height - 2.0f);
  const float content_h =
      static_cast<float>(lines_.size()) * line_h + kVerticalPadding * 2.0f;
  const float content_w = max_line_width_ + kHorizontalPadding * 2.0f;

  bool need_v = content_h > full_h;
  bool need_h = content_w > (need_v ? std::max(0.0f, full_w - sb_space) : full_w);
  if (need_h && !need_v) {
    need_v = content_h > std::max(0.0f, full_h - sb_space);
  }

  const float view_h = need_h ? std::max(0.0f, full_h - sb_space) : full_h;
  const float view_w = need_v ? std::max(0.0f, full_w - sb_space) : full_w;

  const Rect v_track{bounds_.width - ScrollbarController::kVisualWidth -
                         kScrollbarMargin,
                     3.0f, ScrollbarController::kVisualWidth,
                     std::max(0.0f, view_h - 4.0f)};
  v_scrollbar_.SetMetrics(v_track, content_h, view_h);

  const Rect h_track{1.0f + gutter_w + 2.0f,
                     bounds_.height - ScrollbarController::kVisualWidth -
                         kScrollbarMargin,
                     std::max(0.0f, view_w - 4.0f),
                     ScrollbarController::kVisualWidth};
  h_scrollbar_.SetMetrics(h_track, content_w, view_w);
}

void TextArea::EnsureCaretVisible() {
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  const FontDesc font = ActiveFont(theme);
  const float line_h = LineHeight(theme);
  const Rect view = TextViewportRect(theme);
  if (view.width <= 0.0f || view.height <= 0.0f) {
    return;
  }

  const float caret_top =
      kVerticalPadding + static_cast<float>(caret_.line) * line_h;
  const float caret_bottom = caret_top + line_h;
  if (caret_top < v_scrollbar_.Scroll()) {
    v_scrollbar_.SetScroll(caret_top - kVerticalPadding);
  } else if (caret_bottom > v_scrollbar_.Scroll() + view.height) {
    v_scrollbar_.SetScroll(caret_bottom - view.height + kVerticalPadding);
  }

  const float caret_x =
      kHorizontalPadding + MeasurePrefixX(caret_.line, caret_.col, font);
  const float inner_w = std::max(1.0f, view.width - kHorizontalPadding * 2.0f);
  if (caret_x < h_scrollbar_.Scroll() + kHorizontalPadding) {
    h_scrollbar_.SetScroll(caret_x - kHorizontalPadding);
  } else if (caret_x > h_scrollbar_.Scroll() + inner_w) {
    h_scrollbar_.SetScroll(caret_x - inner_w);
  }
}

void TextArea::SetText(std::string_view text) {
  lines_ = SplitNormalizedLines(text);
  if (lines_.empty()) {
    lines_.emplace_back();
  }
  caret_ = {};
  selection_anchor_ = {};
  preferred_caret_x_ = 0.0f;
  RecomputeMaxLineWidth();
  SyncScrollbarMetrics();
  v_scrollbar_.SetScroll(0.0f);
  h_scrollbar_.SetScroll(0.0f);
  MarkPaintDirty();
}

std::string TextArea::Text() const {
  std::string out;
  for (size_t i = 0; i < lines_.size(); ++i) {
    if (i > 0) {
      out.push_back('\n');
    }
    out.append(lines_[i]);
  }
  return out;
}

std::string_view TextArea::Line(size_t index) const {
  if (index >= lines_.size()) {
    return {};
  }
  return lines_[index];
}

void TextArea::AppendLine(std::string_view line) {
  auto split = SplitNormalizedLines(line);
  const bool was_single_empty = (lines_.size() == 1 && lines_[0].empty());
  if (was_single_empty) {
    lines_ = std::move(split);
  } else {
    for (auto& s : split) {
      lines_.push_back(std::move(s));
    }
  }
  if (lines_.empty()) {
    lines_.emplace_back();
  }
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  const FontDesc font = ActiveFont(theme);
  for (size_t i = lines_.size() - std::min(lines_.size(), size_t{8});
       i < lines_.size(); ++i) {
    max_line_width_ = std::max(max_line_width_, MeasureLineWidth(lines_[i], font));
  }
  SyncScrollbarMetrics();
  MarkPaintDirty();
}

void TextArea::Clear() {
  lines_.assign(1, "");
  caret_ = {};
  selection_anchor_ = {};
  preferred_caret_x_ = 0.0f;
  max_line_width_ = 0.0f;
  v_scrollbar_.SetScroll(0.0f);
  h_scrollbar_.SetScroll(0.0f);
  SyncScrollbarMetrics();
  MarkPaintDirty();
}

void TextArea::SetPlaceholder(std::string placeholder) {
  if (placeholder_ == placeholder) {
    return;
  }
  placeholder_ = std::move(placeholder);
  MarkPaintDirty();
}

void TextArea::SetReadOnly(bool read_only) {
  if (read_only_ == read_only) {
    return;
  }
  read_only_ = read_only;
  MarkPaintDirty();
}

void TextArea::SetShowLineNumbers(bool show) {
  if (show_line_numbers_ == show) {
    return;
  }
  show_line_numbers_ = show;
  SyncScrollbarMetrics();
  MarkPaintDirty();
}

void TextArea::SetMonospace(bool monospace) {
  if (monospace_ == monospace) {
    return;
  }
  monospace_ = monospace;
  RecomputeMaxLineWidth();
  SyncScrollbarMetrics();
  MarkPaintDirty();
}

void TextArea::SetTabWidth(int spaces) {
  tab_width_ = std::clamp(spaces, 1, 16);
}

void TextArea::SetAcceptTab(bool accept) { accept_tab_ = accept; }

void TextArea::SetSyntaxHighlighter(const ISyntaxHighlighter* highlighter) {
  if (highlighter_ == highlighter) {
    return;
  }
  highlighter_ = highlighter;
  MarkPaintDirty();
}

TextPos TextArea::ClampPos(TextPos pos) const {
  if (lines_.empty()) {
    return {};
  }
  pos.line = std::min(pos.line, lines_.size() - 1);
  pos.col = std::min(pos.col, lines_[pos.line].size());
  return pos;
}

void TextArea::SetCaretPos(TextPos pos, bool extend_selection) {
  caret_ = ClampPos(pos);
  if (!extend_selection) {
    selection_anchor_ = caret_;
  }
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  preferred_caret_x_ = MeasurePrefixX(caret_.line, caret_.col, ActiveFont(theme));
  EnsureCaretVisible();
  MarkPaintDirty();
}

TextPos TextArea::SelectionStart() const {
  return (caret_ <= selection_anchor_) ? caret_ : selection_anchor_;
}

TextPos TextArea::SelectionEnd() const {
  return (caret_ <= selection_anchor_) ? selection_anchor_ : caret_;
}

void TextArea::SelectAll() {
  selection_anchor_ = {0, 0};
  caret_ = {lines_.size() - 1, lines_.back().size()};
  EnsureCaretVisible();
  MarkPaintDirty();
}

std::string TextArea::SelectedText() const {
  if (!HasSelection()) {
    return {};
  }
  const TextPos start = SelectionStart();
  const TextPos end = SelectionEnd();
  if (start.line == end.line) {
    return lines_[start.line].substr(start.col, end.col - start.col);
  }
  std::string out = lines_[start.line].substr(start.col);
  for (size_t i = start.line + 1; i < end.line; ++i) {
    out.push_back('\n');
    out.append(lines_[i]);
  }
  out.push_back('\n');
  out.append(lines_[end.line].substr(0, end.col));
  return out;
}

void TextArea::SetScrollY(float scroll_y) {
  if (v_scrollbar_.SetScroll(scroll_y)) {
    MarkPaintDirty();
  }
}

void TextArea::SetScrollX(float scroll_x) {
  if (h_scrollbar_.SetScroll(scroll_x)) {
    MarkPaintDirty();
  }
}

void TextArea::ScrollToBottom() {
  SyncScrollbarMetrics();
  if (v_scrollbar_.SetScroll(v_scrollbar_.MaxScroll())) {
    MarkPaintDirty();
  } else {
    MarkPaintDirty();
  }
}

void TextArea::NotifyChanged() {
  RecomputeMaxLineWidth();
  SyncScrollbarMetrics();
  EnsureCaretVisible();
  MarkPaintDirty();
  if (on_text_changed) {
    on_text_changed();
  }
}

void TextArea::DeleteSelection() {
  if (!HasSelection()) {
    return;
  }
  const TextPos start = SelectionStart();
  const TextPos end = SelectionEnd();
  if (start.line == end.line) {
    lines_[start.line].erase(start.col, end.col - start.col);
  } else {
    std::string merged = lines_[start.line].substr(0, start.col) +
                         lines_[end.line].substr(end.col);
    lines_[start.line] = std::move(merged);
    lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(start.line + 1),
                 lines_.begin() + static_cast<std::ptrdiff_t>(end.line + 1));
  }
  caret_ = start;
  selection_anchor_ = start;
}

void TextArea::InsertText(std::string_view utf8) {
  if (read_only_) {
    return;
  }
  if (HasSelection()) {
    DeleteSelection();
  }
  const auto parts = SplitNormalizedLines(utf8);
  if (parts.size() == 1) {
    lines_[caret_.line].insert(caret_.col, parts[0]);
    caret_.col += parts[0].size();
  } else {
    std::string tail = lines_[caret_.line].substr(caret_.col);
    lines_[caret_.line].erase(caret_.col);
    lines_[caret_.line].append(parts.front());
    const size_t insert_at = caret_.line + 1;
    for (size_t i = 1; i + 1 < parts.size(); ++i) {
      lines_.insert(lines_.begin() + static_cast<std::ptrdiff_t>(insert_at + i - 1),
                    parts[i]);
    }
    std::string last_line = parts.back();
    const size_t new_col = last_line.size();
    last_line.append(tail);
    lines_.insert(
        lines_.begin() + static_cast<std::ptrdiff_t>(insert_at + parts.size() - 2),
        std::move(last_line));
    caret_.line = caret_.line + parts.size() - 1;
    caret_.col = new_col;
  }
  selection_anchor_ = caret_;
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  preferred_caret_x_ = MeasurePrefixX(caret_.line, caret_.col, ActiveFont(theme));
  NotifyChanged();
}

void TextArea::IndentSelection(bool unindent) {
  if (read_only_) {
    return;
  }
  const std::string spaces(static_cast<size_t>(tab_width_), ' ');
  if (!HasSelection()) {
    if (!unindent) {
      InsertText(spaces);
      return;
    }
    std::string& line = lines_[caret_.line];
    size_t remove_count = 0;
    while (remove_count < static_cast<size_t>(tab_width_) &&
           remove_count < line.size() && line[remove_count] == ' ') {
      ++remove_count;
    }
    if (remove_count > 0) {
      line.erase(0, remove_count);
      caret_.col = caret_.col > remove_count ? caret_.col - remove_count : 0;
      selection_anchor_ = caret_;
      NotifyChanged();
    }
    return;
  }

  const TextPos start = SelectionStart();
  const TextPos end = SelectionEnd();
  size_t last_line = end.line;
  if (end.col == 0 && last_line > start.line) {
    --last_line;
  }

  bool changed = false;
  for (size_t i = start.line; i <= last_line; ++i) {
    std::string& line = lines_[i];
    if (!unindent) {
      line.insert(0, spaces);
      changed = true;
    } else {
      size_t remove_count = 0;
      while (remove_count < static_cast<size_t>(tab_width_) &&
             remove_count < line.size() && line[remove_count] == ' ') {
        ++remove_count;
      }
      if (remove_count > 0) {
        line.erase(0, remove_count);
        changed = true;
      }
    }
  }
  if (changed) {
    selection_anchor_ = {start.line, 0};
    caret_ = {last_line, lines_[last_line].size()};
    NotifyChanged();
  }
}

void TextArea::SelectWordAt(TextPos pos) {
  pos = ClampPos(pos);
  const std::string& line = lines_[pos.line];
  if (line.empty()) {
    return;
  }
  const size_t probe = std::min(pos.col, line.size() - 1);
  if (!IsWordChar(line[probe])) {
    selection_anchor_ = {pos.line, probe};
    caret_ = {pos.line, probe + 1};
    MarkPaintDirty();
    return;
  }
  size_t left = probe;
  while (left > 0 && IsWordChar(line[left - 1])) {
    --left;
  }
  size_t right = probe + 1;
  while (right < line.size() && IsWordChar(line[right])) {
    ++right;
  }
  selection_anchor_ = {pos.line, left};
  caret_ = {pos.line, right};
  MarkPaintDirty();
}

size_t TextArea::PrevCharBoundary(size_t line_index, size_t col) const {
  if (line_index >= lines_.size() || col == 0) {
    return 0;
  }
  const std::string& line = lines_[line_index];
  size_t pos = std::min(col, line.size()) - 1;
  while (pos > 0 && IsUtf8Continuation(line[pos])) {
    --pos;
  }
  return pos;
}

size_t TextArea::NextCharBoundary(size_t line_index, size_t col) const {
  if (line_index >= lines_.size()) {
    return 0;
  }
  const std::string& line = lines_[line_index];
  if (col >= line.size()) {
    return line.size();
  }
  size_t pos = col + 1;
  while (pos < line.size() && IsUtf8Continuation(line[pos])) {
    ++pos;
  }
  return pos;
}

TextPos TextArea::HitTestText(Point local_point, const Theme& theme) const {
  const Rect view = TextViewportRect(theme);
  const FontDesc font = ActiveFont(theme);
  const float line_h = LineHeight(theme);

  const float rel_y =
      local_point.y - view.y - kVerticalPadding + v_scrollbar_.Scroll();
  size_t line_idx = 0;
  if (rel_y > 0.0f) {
    line_idx = static_cast<size_t>(rel_y / line_h);
  }
  line_idx = std::min(line_idx, lines_.size() - 1);

  const float rel_x =
      local_point.x - view.x - kHorizontalPadding + h_scrollbar_.Scroll();
  size_t col = 0;
  if (rel_x > 0.0f) {
    if (Window* win = OwnerWindow()) {
      col = win->PlatformWindow().TextMeasurer().HitTestTextX(lines_[line_idx],
                                                              font, rel_x);
    } else {
      col = std::min(lines_[line_idx].size(),
                     static_cast<size_t>(std::lround(rel_x / kFallbackCharWidth)));
    }
  }
  return {line_idx, col};
}

void TextArea::Arrange(Rect bounds) {
  bounds_ = bounds;
  SyncScrollbarMetrics();
}

CursorType TextArea::CursorAt(Point local_point) const {
  if (v_scrollbar_.IsHovered() || h_scrollbar_.IsHovered() ||
      (v_scrollbar_.IsVisible() && v_scrollbar_.HitRect().Contains(local_point)) ||
      (h_scrollbar_.IsVisible() && h_scrollbar_.HitRect().Contains(local_point))) {
    return CursorType::kArrow;
  }
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  if (TextViewportRect(theme).Contains(local_point)) {
    return CursorType::kIBeam;
  }
  return CursorType::kArrow;
}

EventResult TextArea::OnMouseDown(const MouseEvent& event) {
  if (state_.disabled || event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }

  bool scroll_changed = false;
  if (v_scrollbar_.OnMouseDown(event.position, scroll_changed)) {
    MarkPaintDirty();
    return EventResult::kHandled;
  }
  if (h_scrollbar_.OnMouseDown(event.position, scroll_changed)) {
    MarkPaintDirty();
    return EventResult::kHandled;
  }

  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  const TextPos pos = HitTestText(event.position, theme);
  if (event.click_count >= 2) {
    SelectWordAt(pos);
    return EventResult::kHandled;
  }

  SetCaretPos(pos, event.shift);
  dragging_selection_ = true;
  return EventResult::kHandled;
}

EventResult TextArea::OnMouseMove(const MouseEvent& event) {
  bool scroll_changed = false;
  bool hover_changed = false;
  if (v_scrollbar_.OnMouseMove(event.position, scroll_changed, hover_changed)) {
    MarkPaintDirty();
    return EventResult::kHandled;
  }
  bool h_scroll_changed = false;
  bool h_hover_changed = false;
  if (h_scrollbar_.OnMouseMove(event.position, h_scroll_changed,
                               h_hover_changed)) {
    MarkPaintDirty();
    return EventResult::kHandled;
  }
  if (hover_changed || h_hover_changed) {
    MarkPaintDirty();
  }

  if (dragging_selection_) {
    const Theme theme = OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme()
                                                 : FallbackTheme();
    const TextPos pos = HitTestText(event.position, theme);
    if (pos != caret_) {
      caret_ = pos;
      preferred_caret_x_ =
          MeasurePrefixX(caret_.line, caret_.col, ActiveFont(theme));
      EnsureCaretVisible();
      MarkPaintDirty();
    }
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

EventResult TextArea::OnMouseUp(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  bool changed = false;
  if (v_scrollbar_.OnMouseUp(changed) || h_scrollbar_.OnMouseUp(changed)) {
    MarkPaintDirty();
    return EventResult::kHandled;
  }
  if (dragging_selection_) {
    dragging_selection_ = false;
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

EventResult TextArea::OnMouseWheel(const MouseEvent& event) {
  if (event.shift && h_scrollbar_.IsVisible()) {
    if (h_scrollbar_.OnMouseWheel(event.wheel_delta, kWheelStep)) {
      MarkPaintDirty();
    }
    return EventResult::kHandled;
  }
  if (v_scrollbar_.IsVisible()) {
    if (v_scrollbar_.OnMouseWheel(event.wheel_delta, kWheelStep)) {
      MarkPaintDirty();
    }
    return EventResult::kHandled;
  }
  if (h_scrollbar_.IsVisible()) {
    if (h_scrollbar_.OnMouseWheel(event.wheel_delta, kWheelStep)) {
      MarkPaintDirty();
    }
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

void TextArea::OnMouseLeave() {
  Widget::OnMouseLeave();
  bool dirty = v_scrollbar_.OnMouseLeave();
  dirty = h_scrollbar_.OnMouseLeave() || dirty;
  if (dirty) {
    MarkPaintDirty();
  }
}

void TextArea::MoveToLineAtPreferredX(size_t target_line,
                                      bool extend_selection) {
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  const FontDesc font = ActiveFont(theme);
  target_line = std::min(target_line, lines_.size() - 1);

  size_t col = 0;
  if (Window* win = OwnerWindow()) {
    col = win->PlatformWindow().TextMeasurer().HitTestTextX(
        lines_[target_line], font, preferred_caret_x_);
  } else {
    col = std::min(
        lines_[target_line].size(),
        static_cast<size_t>(std::lround(preferred_caret_x_ / kFallbackCharWidth)));
  }
  caret_ = {target_line, col};
  if (!extend_selection) {
    selection_anchor_ = caret_;
  }
  EnsureCaretVisible();
  MarkPaintDirty();
}

EventResult TextArea::HandleShortcutKey(const KeyEvent& event) {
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
      if (!read_only_ && HasSelection() && OwnerWindow() != nullptr) {
        OwnerWindow()->PlatformWindow().SetClipboardText(SelectedText());
        DeleteSelection();
        NotifyChanged();
      }
      return EventResult::kHandled;
    case 'V':
      if (!read_only_ && OwnerWindow() != nullptr) {
        const std::string clip =
            OwnerWindow()->PlatformWindow().GetClipboardText();
        if (!clip.empty()) {
          InsertText(clip);
        }
      }
      return EventResult::kHandled;
    case key_code::kHome:
      SetCaretPos({0, 0}, event.shift);
      return EventResult::kHandled;
    case key_code::kEnd:
      SetCaretPos({lines_.size() - 1, lines_.back().size()}, event.shift);
      return EventResult::kHandled;
    default:
      return EventResult::kIgnored;
  }
}

void TextArea::MoveCaretLeft(bool extend_selection) {
  if (!extend_selection && HasSelection()) {
    SetCaretPos(SelectionStart(), false);
  } else if (caret_.col > 0) {
    SetCaretPos({caret_.line, PrevCharBoundary(caret_.line, caret_.col)},
                extend_selection);
  } else if (caret_.line > 0) {
    SetCaretPos({caret_.line - 1, lines_[caret_.line - 1].size()},
                extend_selection);
  }
}

void TextArea::MoveCaretRight(bool extend_selection) {
  if (!extend_selection && HasSelection()) {
    SetCaretPos(SelectionEnd(), false);
  } else if (caret_.col < lines_[caret_.line].size()) {
    SetCaretPos({caret_.line, NextCharBoundary(caret_.line, caret_.col)},
                extend_selection);
  } else if (caret_.line + 1 < lines_.size()) {
    SetCaretPos({caret_.line + 1, 0}, extend_selection);
  }
}

EventResult TextArea::HandleNavigationKey(const KeyEvent& event) {
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  const size_t page_lines = static_cast<size_t>(std::max(
      1.0f, std::floor(TextViewportRect(theme).height / LineHeight(theme))));

  switch (event.key_code) {
    case key_code::kLeft:
      MoveCaretLeft(event.shift);
      return EventResult::kHandled;
    case key_code::kRight:
      MoveCaretRight(event.shift);
      return EventResult::kHandled;
    case key_code::kUp:
      if (caret_.line > 0) MoveToLineAtPreferredX(caret_.line - 1, event.shift);
      return EventResult::kHandled;
    case key_code::kDown:
      if (caret_.line + 1 < lines_.size()) {
        MoveToLineAtPreferredX(caret_.line + 1, event.shift);
      }
      return EventResult::kHandled;
    case key_code::kPageUp:
      MoveToLineAtPreferredX(
          caret_.line > page_lines ? caret_.line - page_lines : 0, event.shift);
      return EventResult::kHandled;
    case key_code::kPageDown:
      MoveToLineAtPreferredX(
          std::min(lines_.size() - 1, caret_.line + page_lines), event.shift);
      return EventResult::kHandled;
    case key_code::kHome:
      SetCaretPos({caret_.line, 0}, event.shift);
      return EventResult::kHandled;
    case key_code::kEnd:
      SetCaretPos({caret_.line, lines_[caret_.line].size()}, event.shift);
      return EventResult::kHandled;
    default:
      return EventResult::kIgnored;
  }
}

void TextArea::HandleBackspace() {
  if (HasSelection()) {
    DeleteSelection();
    NotifyChanged();
    return;
  }
  const Theme theme =
      OwnerWindow() != nullptr ? OwnerWindow()->CurrentTheme() : FallbackTheme();
  const FontDesc font = ActiveFont(theme);
  if (caret_.col > 0) {
    const size_t prev = PrevCharBoundary(caret_.line, caret_.col);
    lines_[caret_.line].erase(prev, caret_.col - prev);
    caret_.col = prev;
  } else if (caret_.line > 0) {
    const size_t prev_len = lines_[caret_.line - 1].size();
    lines_[caret_.line - 1].append(lines_[caret_.line]);
    lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(caret_.line));
    caret_ = {caret_.line - 1, prev_len};
  } else {
    return;
  }
  selection_anchor_ = caret_;
  preferred_caret_x_ = MeasurePrefixX(caret_.line, caret_.col, font);
  NotifyChanged();
}

void TextArea::HandleDelete() {
  if (HasSelection()) {
    DeleteSelection();
    NotifyChanged();
    return;
  }
  if (caret_.col < lines_[caret_.line].size()) {
    const size_t next = NextCharBoundary(caret_.line, caret_.col);
    lines_[caret_.line].erase(caret_.col, next - caret_.col);
    NotifyChanged();
  } else if (caret_.line + 1 < lines_.size()) {
    lines_[caret_.line].append(lines_[caret_.line + 1]);
    lines_.erase(lines_.begin() +
                 static_cast<std::ptrdiff_t>(caret_.line + 1));
    NotifyChanged();
  }
}

EventResult TextArea::HandleEditKey(const KeyEvent& event) {
  if (read_only_) {
    return EventResult::kIgnored;
  }
  switch (event.key_code) {
    case key_code::kEnter:
      InsertText("\n");
      return EventResult::kHandled;
    case key_code::kTab:
      if (!accept_tab_) {
        return EventResult::kIgnored;
      }
      IndentSelection(event.shift);
      return EventResult::kHandled;
    case key_code::kBackspace:
      HandleBackspace();
      return EventResult::kHandled;
    case key_code::kDelete:
      HandleDelete();
      return EventResult::kHandled;
    default:
      return EventResult::kIgnored;
  }
}

EventResult TextArea::OnKeyDown(const KeyEvent& event) {
  if (state_.disabled) {
    return EventResult::kIgnored;
  }
  if (event.ctrl && HandleShortcutKey(event) == EventResult::kHandled) {
    return EventResult::kHandled;
  }
  if (HandleNavigationKey(event) == EventResult::kHandled) {
    return EventResult::kHandled;
  }
  return HandleEditKey(event);
}

EventResult TextArea::OnTextInput(const TextInputEvent& event) {
  if (state_.disabled || read_only_ || event.codepoint < 0x20 ||
      event.codepoint == 0x7F) {
    return EventResult::kIgnored;
  }
  InsertText(EncodeUtf8(event.codepoint));
  return EventResult::kHandled;
}

void TextArea::OnFocusLost() {
  Widget::OnFocusLost();
  dragging_selection_ = false;
  MarkPaintDirty();
}

SizeMetrics TextArea::MeasureCore(const MeasureContext& /*ctx*/,
                                  Size /*available*/) {
  return {
      .min = {120.0f, 80.0f},
      .preferred = {320.0f, 180.0f},
      .max = {kUnbounded, kUnbounded},
  };
}

void TextArea::PaintGutter(IRenderContext& ctx, Rect local, Rect view,
                           float gutter_w, const FontDesc& font, float line_h,
                           size_t first_line, size_t end_line) const {
  if (!show_line_numbers_ || gutter_w <= 0.0f) {
    return;
  }
  const Theme& theme = ctx.CurrentTheme();
  Color gutter_bg = theme.bg_window;
  gutter_bg.a = 0.65f;
  ctx.FillRect({1.0f, 1.0f, gutter_w, std::max(0.0f, local.height - 2.0f)},
               gutter_bg);
  ctx.DrawLine({1.0f + gutter_w, 1.0f}, {1.0f + gutter_w, local.height - 1.0f},
               theme.border, 1.0f);

  ctx.PushClip({1.0f, 1.0f, gutter_w, view.height});
  for (size_t i = first_line; i < end_line; ++i) {
    const float y = view.y + kVerticalPadding + static_cast<float>(i) * line_h -
                    v_scrollbar_.Scroll();
    const Rect num_rect{1.0f, y, std::max(0.0f, gutter_w - 8.0f), line_h};
    ctx.DrawString(std::to_string(i + 1), num_rect, font, theme.text_disabled,
                   TextAlignment::kTrailing, TextAlignment::kCenter,
                   TextOverflow::kClip);
  }
  ctx.PopClip();
}

void TextArea::PaintLineSelection(IRenderContext& ctx, size_t line_idx, float y,
                                  float line_h, float text_origin_x,
                                  const FontDesc& font, TextPos sel_start,
                                  TextPos sel_end) const {
  if (line_idx < sel_start.line || line_idx > sel_end.line) {
    return;
  }
  const std::string& line = lines_[line_idx];
  const size_t s_col = (line_idx == sel_start.line) ? sel_start.col : 0;
  const size_t e_col = (line_idx == sel_end.line) ? sel_end.col : line.size();
  const float sx = text_origin_x + MeasurePrefixX(line_idx, s_col, font);
  float ex = text_origin_x + MeasurePrefixX(line_idx, e_col, font);
  if (line_idx < sel_end.line && e_col == line.size()) {
    ex += 6.0f;
  }
  if (ex <= sx) {
    return;
  }
  Color sel_color = ctx.CurrentTheme().accent;
  sel_color.a = 0.35f;
  ctx.FillRect({sx, y + 1.0f, ex - sx, std::max(1.0f, line_h - 2.0f)},
               sel_color);
}

void TextArea::PaintHighlightedLine(IRenderContext& ctx, size_t line_idx,
                                    float y, float line_h, float text_origin_x,
                                    const FontDesc& font, Color base_color,
                                    std::vector<TextSpan>& spans) const {
  const std::string& line = lines_[line_idx];
  const Theme& theme = ctx.CurrentTheme();
  spans.clear();
  highlighter_->HighlightLine(line_idx, line, theme, spans);
  std::sort(spans.begin(), spans.end(),
            [](const TextSpan& a, const TextSpan& b) {
              return a.start < b.start;
            });

  auto draw_segment = [&](size_t start, size_t length, Color color) {
    const float seg_x = text_origin_x + MeasurePrefixX(line_idx, start, font);
    ctx.DrawString(std::string_view(line).substr(start, length),
                   {seg_x, y, 100000.0f, line_h}, font, color,
                   TextAlignment::kLeading, TextAlignment::kCenter,
                   TextOverflow::kClip);
  };

  size_t cursor = 0;
  for (const TextSpan& sp : spans) {
    if (sp.start >= line.size() || sp.length == 0) {
      continue;
    }
    const size_t clamped_start = std::max(cursor, sp.start);
    const size_t clamped_end = std::min(line.size(), sp.start + sp.length);
    if (clamped_start >= clamped_end) {
      continue;
    }
    if (clamped_start > cursor) {
      draw_segment(cursor, clamped_start - cursor, base_color);
    }
    draw_segment(clamped_start, clamped_end - clamped_start, sp.color);
    cursor = clamped_end;
  }
  if (cursor < line.size()) {
    draw_segment(cursor, line.size() - cursor, base_color);
  }
}

void TextArea::PaintVisibleLines(IRenderContext& ctx, Rect view,
                                 const FontDesc& font, float line_h,
                                 size_t first_line, size_t end_line) const {
  const Theme& theme = ctx.CurrentTheme();
  const bool show_sel = HasSelection() && (state_.focused || read_only_);
  const TextPos sel_start = SelectionStart();
  const TextPos sel_end = SelectionEnd();
  const Color base_color =
      state_.disabled ? theme.text_disabled
                      : style_override_.foreground.value_or(theme.text_primary);
  const float text_origin_x =
      view.x + kHorizontalPadding - h_scrollbar_.Scroll();

  std::vector<TextSpan> spans;
  for (size_t i = first_line; i < end_line; ++i) {
    const float y = view.y + kVerticalPadding + static_cast<float>(i) * line_h -
                    v_scrollbar_.Scroll();
    if (show_sel) {
      PaintLineSelection(ctx, i, y, line_h, text_origin_x, font, sel_start,
                         sel_end);
    }
    if (!lines_[i].empty()) {
      if (highlighter_ != nullptr && !state_.disabled) {
        PaintHighlightedLine(ctx, i, y, line_h, text_origin_x, font, base_color,
                             spans);
      } else {
        ctx.DrawString(lines_[i], {text_origin_x, y, 100000.0f, line_h}, font,
                       base_color, TextAlignment::kLeading,
                       TextAlignment::kCenter, TextOverflow::kClip);
      }
    }
    if (state_.focused && !state_.disabled && !read_only_ && i == caret_.line) {
      const float caret_x =
          text_origin_x + MeasurePrefixX(caret_.line, caret_.col, font);
      ctx.DrawLine({caret_x, y + 2.0f}, {caret_x, y + line_h - 2.0f},
                   theme.text_primary, 1.5f);
    }
  }
}

void TextArea::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();
  SurfacePainter().PaintControl(ctx, local, state_, style_override_,
                                ControlVariant::kInput);

  const FontDesc font = ActiveFont(theme);
  const float line_h = LineHeight(theme);
  const float gutter_w = GutterWidth(theme);
  const Rect view = TextViewportRect(theme);

  const float first_y =
      std::max(0.0f, v_scrollbar_.Scroll() - kVerticalPadding);
  const size_t first_line =
      static_cast<size_t>(std::floor(first_y / std::max(1.0f, line_h)));
  const size_t visible_count =
      static_cast<size_t>(std::ceil(view.height / std::max(1.0f, line_h))) + 2;
  const size_t end_line = std::min(lines_.size(), first_line + visible_count);

  ctx.PushClip(local.Deflate({1.0f, 1.0f, 1.0f, 1.0f}));
  PaintGutter(ctx, local, view, gutter_w, font, line_h, first_line, end_line);

  ctx.PushClip(view);
  const bool empty_doc = (lines_.size() == 1 && lines_[0].empty());
  if (empty_doc && !placeholder_.empty() && !state_.focused) {
    ctx.DrawString(placeholder_,
                   {view.x + kHorizontalPadding, view.y + kVerticalPadding,
                    std::max(0.0f, view.width - kHorizontalPadding * 2.0f),
                    line_h},
                   font, theme.text_disabled, TextAlignment::kLeading,
                   TextAlignment::kCenter, TextOverflow::kEllipsis);
  }
  PaintVisibleLines(ctx, view, font, line_h, first_line, end_line);
  ctx.PopClip();

  v_scrollbar_.Paint(ctx);
  h_scrollbar_.Paint(ctx);
  ctx.PopClip();
}

}  // namespace cppaint
