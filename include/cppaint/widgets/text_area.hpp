#pragma once

#include <compare>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "cppaint/layout/scrollbar_controller.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

struct TextPos {
  size_t line = 0;
  size_t col = 0;  // UTF-8 byte offset within `line`

  auto operator<=>(const TextPos&) const = default;
  bool operator==(const TextPos&) const = default;
};

struct TextSpan {
  size_t start = 0;   // UTF-8 byte offset within the line
  size_t length = 0;  // Byte length
  Color color{};

  bool operator==(const TextSpan&) const = default;
};

// Pluggable line-based syntax highlighter interface (OCP / DIP).
// Language-specific rules (e.g. Python, SQL, JSON) live in application code.
class ISyntaxHighlighter {
 public:
  virtual ~ISyntaxHighlighter() = default;

  virtual void HighlightLine(size_t line_index, std::string_view line_text,
                             const Theme& theme,
                             std::vector<TextSpan>& out_spans) const = 0;
};

// Virtualized multi-line text editor / read-only log viewer.
class TextArea : public Widget {
 public:
  TextArea();
  explicit TextArea(std::string_view text);

  void SetText(std::string_view text);
  std::string Text() const;
  size_t LineCount() const { return lines_.size(); }
  std::string_view Line(size_t index) const;
  void AppendLine(std::string_view line);
  void Clear();

  void SetPlaceholder(std::string placeholder);
  std::string_view Placeholder() const { return placeholder_; }

  void SetReadOnly(bool read_only);
  bool IsReadOnly() const { return read_only_; }

  void SetShowLineNumbers(bool show);
  bool ShowLineNumbers() const { return show_line_numbers_; }

  void SetMonospace(bool monospace);
  bool IsMonospace() const { return monospace_; }

  void SetTabWidth(int spaces);
  int TabWidth() const { return tab_width_; }

  void SetAcceptTab(bool accept);
  bool AcceptTab() const { return accept_tab_; }

  void SetSyntaxHighlighter(const ISyntaxHighlighter* highlighter);
  const ISyntaxHighlighter* SyntaxHighlighter() const { return highlighter_; }

  TextPos CaretPos() const { return caret_; }
  void SetCaretPos(TextPos pos, bool extend_selection = false);

  bool HasSelection() const { return caret_ != selection_anchor_; }
  void SelectAll();
  std::string SelectedText() const;

  void SetScrollY(float scroll_y);
  float ScrollY() const { return v_scrollbar_.Scroll(); }
  float MaxScrollY() const { return v_scrollbar_.MaxScroll(); }

  void SetScrollX(float scroll_x);
  float ScrollX() const { return h_scrollbar_.Scroll(); }
  float MaxScrollX() const { return h_scrollbar_.MaxScroll(); }

  void ScrollToBottom();

  bool WantsTextInput() const override { return !read_only_; }
  bool WantsTabInput() const override { return !read_only_ && accept_tab_; }

  void Arrange(Rect bounds) override;
  CursorType CursorAt(Point local_point) const override;
  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnMouseWheel(const MouseEvent& event) override;
  void OnMouseLeave() override;
  EventResult OnKeyDown(const KeyEvent& event) override;
  EventResult OnTextInput(const TextInputEvent& event) override;
  void OnFocusLost() override;

  std::function<void()> on_text_changed;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  FontDesc ActiveFont(const Theme& theme) const;
  float LineHeight(const Theme& theme) const;
  float GutterWidth(const Theme& theme) const;
  Rect TextViewportRect(const Theme& theme) const;

  float MeasureLineWidth(std::string_view line, const FontDesc& font) const;
  float MeasurePrefixX(size_t line_index, size_t byte_col,
                       const FontDesc& font) const;
  TextPos HitTestText(Point local_point, const Theme& theme) const;

  void RecomputeMaxLineWidth();
  void SyncScrollbarMetrics();
  void EnsureCaretVisible();
  void NotifyChanged();

  TextPos ClampPos(TextPos pos) const;
  TextPos SelectionStart() const;
  TextPos SelectionEnd() const;
  void DeleteSelection();
  void InsertText(std::string_view utf8);
  void IndentSelection(bool unindent);
  void SelectWordAt(TextPos pos);

  size_t PrevCharBoundary(size_t line_index, size_t col) const;
  size_t NextCharBoundary(size_t line_index, size_t col) const;

  EventResult HandleShortcutKey(const KeyEvent& event);
  EventResult HandleNavigationKey(const KeyEvent& event);
  EventResult HandleEditKey(const KeyEvent& event);
  void MoveToLineAtPreferredX(size_t target_line, bool extend_selection);
  void MoveCaretLeft(bool extend_selection);
  void MoveCaretRight(bool extend_selection);
  void HandleBackspace();
  void HandleDelete();

  void PaintGutter(IRenderContext& ctx, Rect local, Rect view, float gutter_w,
                   const FontDesc& font, float line_h, size_t first_line,
                   size_t end_line) const;
  void PaintLineSelection(IRenderContext& ctx, size_t line_idx, float y,
                          float line_h, float text_origin_x,
                          const FontDesc& font, TextPos sel_start,
                          TextPos sel_end) const;
  void PaintHighlightedLine(IRenderContext& ctx, size_t line_idx, float y,
                            float line_h, float text_origin_x,
                            const FontDesc& font, Color base_color,
                            std::vector<TextSpan>& spans) const;
  void PaintVisibleLines(IRenderContext& ctx, Rect view, const FontDesc& font,
                         float line_h, size_t first_line,
                         size_t end_line) const;

  static constexpr float kHorizontalPadding = 8.0f;
  static constexpr float kVerticalPadding = 6.0f;
  static constexpr float kScrollbarMargin = 3.0f;
  static constexpr float kWheelStep = 40.0f;
  static constexpr float kFallbackCharWidth = 8.0f;
  static constexpr float kFallbackLineHeight = 20.0f;

  std::vector<std::string> lines_{""};
  std::string placeholder_;
  const ISyntaxHighlighter* highlighter_ = nullptr;

  TextPos caret_{};
  TextPos selection_anchor_{};
  float preferred_caret_x_ = 0.0f;
  bool dragging_selection_ = false;

  bool read_only_ = false;
  bool show_line_numbers_ = false;
  bool monospace_ = true;
  bool accept_tab_ = true;
  int tab_width_ = 4;

  float max_line_width_ = 0.0f;
  ScrollbarController v_scrollbar_{ScrollOrientation::kVertical};
  ScrollbarController h_scrollbar_{ScrollOrientation::kHorizontal};
};

}  // namespace cppaint
