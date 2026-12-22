#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class RadioButton : public Widget {
 public:
  RadioButton();
  explicit RadioButton(std::string text, int group_id = 0,
                       bool selected = false);

  void SetText(std::string text);
  std::string_view Text() const { return text_; }

  void SetGroupId(int group_id) { group_id_ = group_id; }
  int GroupId() const { return group_id_; }

  void SetSelected(bool selected);
  bool IsSelected() const { return selected_; }

  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnKeyDown(const KeyEvent& event) override;

  std::function<void()> on_selected;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  void SelectFromUser();
  void DeselectSiblings();

  static constexpr float kCircleSize = 18.0f;
  static constexpr float kGap = 8.0f;

  std::string text_;
  int group_id_ = 0;
  bool selected_ = false;
};

}  // namespace cppaint
