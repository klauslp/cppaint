#pragma once

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class ProgressBar : public Widget {
 public:
  ProgressBar() = default;
  explicit ProgressBar(float initial_value);

  // Value in [0.0f, 1.0f].
  void SetValue(float value);
  float Value() const { return value_; }

  void SetIndeterminate(bool indeterminate);
  bool IsIndeterminate() const { return indeterminate_; }
  void SetIndeterminatePhase(float phase_0_to_1);

  void SetShowPercentage(bool show);

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  static constexpr float kHeight = 16.0f;

  float value_ = 0.0f;
  bool indeterminate_ = false;
  float phase_ = 0.0f;
  bool show_percentage_ = false;
};

}  // namespace cppaint
