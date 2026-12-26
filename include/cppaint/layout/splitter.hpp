#pragma once

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

enum class SplitOrientation {
  kHorizontal,  // Left | Right panes
  kVertical,    // Top / Bottom panes
};

class Splitter : public Widget {
 public:
  explicit Splitter(SplitOrientation orientation = SplitOrientation::kHorizontal);

  void SetPanes(Widget& first, Widget& second);
  void SetRatio(float ratio);
  float Ratio() const { return ratio_; }

  void SetMinPaneSize(float min_size);
  float MinPaneSize() const { return min_pane_size_; }

  void Arrange(Rect bounds) override;
  void Paint(IRenderContext& ctx) override;
  Widget* HitTest(Point local_point) override;
  CursorType CursorAt(Point local_point) const override;

  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  void OnMouseLeave() override;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;
  void OnChildRemoved(Widget* child) override;

 private:
  bool BothPanesVisible() const;
  Rect HandleRect() const;
  float ComputeFirstSize(float total_main) const;

  static constexpr float kHandleThickness = 6.0f;

  SplitOrientation orientation_;
  Widget* first_ = nullptr;
  Widget* second_ = nullptr;
  float ratio_ = 0.5f;
  float min_pane_size_ = 40.0f;
  bool dragging_ = false;
  bool handle_hovered_ = false;
};

}  // namespace cppaint
