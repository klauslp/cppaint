#pragma once

#include <functional>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class Slider : public Widget {
 public:
  Slider();
  Slider(float min_value, float max_value, float initial_value = 0.0f);

  void SetRange(float min_value, float max_value);
  void SetValue(float value);
  void SetStep(float step);

  float MinValue() const { return min_value_; }
  float MaxValue() const { return max_value_; }
  float Value() const { return value_; }

  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnKeyDown(const KeyEvent& event) override;

  std::function<void(float)> on_changed;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  void UpdateFromLocalX(float local_x);
  void SetValueInternal(float value, bool notify);

  static constexpr float kTrackHeight = 4.0f;
  static constexpr float kThumbSize = 16.0f;
  static constexpr float kControlHeight = 24.0f;

  float min_value_ = 0.0f;
  float max_value_ = 100.0f;
  float value_ = 0.0f;
  float step_ = 0.0f;
};

}  // namespace cppaint
