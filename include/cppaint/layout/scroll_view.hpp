#pragma once

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class ScrollView : public Widget {
 public:
  ScrollView() = default;

  void SetContent(Widget& content);
  Widget* Content() const { return content_; }

  void SetScrollY(float scroll_y);
  float ScrollY() const { return scroll_y_; }
  float MaxScrollY() const;

  void Arrange(Rect bounds) override;
  void Paint(IRenderContext& ctx) override;

  EventResult OnMouseWheel(const MouseEvent& event) override;
  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void OnChildRemoved(Widget* child) override;

 private:
  void ArrangeContent();
  Rect ScrollbarThumbRect() const;

  static constexpr float kScrollbarWidth = 8.0f;
  static constexpr float kScrollbarMargin = 2.0f;
  static constexpr float kWheelStep = 36.0f;

  Widget* content_ = nullptr;
  float content_height_ = 0.0f;
  float scroll_y_ = 0.0f;
  bool dragging_thumb_ = false;
  float drag_start_y_ = 0.0f;
  float drag_start_scroll_y_ = 0.0f;
};

}  // namespace cppaint
