#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class ToggleButton : public Widget {
 public:
  ToggleButton();
  explicit ToggleButton(std::string text, bool toggled = false);

  void SetText(std::string text);
  std::string_view Text() const { return text_; }

  void SetToggled(bool toggled);
  bool IsToggled() const { return toggled_; }

  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnKeyDown(const KeyEvent& event) override;

  std::function<void(bool)> on_toggled;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  void ToggleFromUser();

  std::string text_;
  bool toggled_ = false;
};

}  // namespace cppaint
