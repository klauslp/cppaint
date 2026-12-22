#pragma once

#include <functional>
#include <string>
#include <string_view>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class Button : public Widget {
 public:
  Button();
  explicit Button(std::string text);

  void SetText(std::string text);
  std::string_view Text() const { return text_; }

  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnKeyDown(const KeyEvent& event) override;
  void OnMouseLeave() override;

  std::function<void()> on_click;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  std::string text_;
};

}  // namespace cppaint
