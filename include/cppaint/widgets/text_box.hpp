#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class TextBox : public Widget {
 public:
  TextBox();
  explicit TextBox(std::string text);

  void SetText(std::string text);
  std::string_view Text() const { return text_; }

  void SetPlaceholder(std::string placeholder);
  std::string_view Placeholder() const { return placeholder_; }

  void SelectAll();
  std::string_view SelectedText() const;
  size_t CaretIndex() const { return caret_; }

  CursorType CursorAt(Point local_point) const override;
  bool WantsTextInput() const override { return true; }
  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnKeyDown(const KeyEvent& event) override;
  EventResult OnTextInput(const TextInputEvent& event) override;
  void OnFocusLost() override;

  std::function<void(std::string_view)> on_text_changed;
  std::function<void(std::string_view)> on_submit;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  bool HasSelection() const { return caret_ != selection_anchor_; }
  size_t SelectionStart() const;
  size_t SelectionEnd() const;
  void DeleteSelection();
  void InsertUtf8(std::string_view utf8);
  void NotifyChanged();
  size_t PrevCharBoundary(size_t index) const;
  size_t NextCharBoundary(size_t index) const;
  void EnsureCaretVisible();
  size_t HitTestLocalX(float local_x) const;
  EventResult HandleShortcutKey(const KeyEvent& event);
  EventResult HandleNavigationKey(const KeyEvent& event);
  EventResult HandleEditKey(const KeyEvent& event);

  static constexpr float kHorizontalPadding = 8.0f;

  std::string text_;
  std::string placeholder_;
  size_t caret_ = 0;
  size_t selection_anchor_ = 0;
  float scroll_x_ = 0.0f;
};

}  // namespace cppaint
