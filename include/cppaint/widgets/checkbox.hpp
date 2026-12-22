#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class Checkbox : public Widget {
 public:
  Checkbox();
  explicit Checkbox(std::string text, bool checked = false);

  void SetText(std::string text);
  std::string_view Text() const { return text_; }

  void SetChecked(bool checked);
  bool IsChecked() const { return checked_; }

  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnKeyDown(const KeyEvent& event) override;

  std::function<void(bool)> on_changed;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  void Toggle();

  static constexpr float kBoxSize = 18.0f;
  static constexpr float kGap = 8.0f;

  std::string text_;
  bool checked_ = false;
};

}  // namespace cppaint
