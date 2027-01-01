#pragma once

#include <optional>
#include <vector>

#include "cppaint/core/geometry.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

struct FlexItem {
  float flex = 0.0f;
  Alignment align = Alignment::kStretch;
  std::optional<float> min_width;
  std::optional<float> max_width;
  std::optional<float> min_height;
  std::optional<float> max_height;
  Insets margin{};
};

enum class BoxOrientation {
  kHorizontal,
  kVertical,
};

class BoxLayout : public Widget {
 public:
  explicit BoxLayout(BoxOrientation orientation);

  void Add(Widget& child, FlexItem item = {});
  void SetSpacing(float spacing);
  void SetPadding(Insets padding);

  float Spacing() const { return spacing_; }
  Insets Padding() const { return padding_; }

  void Arrange(Rect bounds) override;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void OnChildRemoved(Widget* child) override;

 private:
  struct Entry {
    Widget* widget = nullptr;
    FlexItem item{};
    SizeMetrics last_metrics{};
  };

  static SizeMetrics ApplyConstraints(SizeMetrics metrics,
                                      const FlexItem& item);
  void RunHeightForWidthPass(const MeasureContext& ctx, float inner_w,
                             float inner_h, float remaining, float total_flex,
                             float& max_min_cross, float& max_pref_cross);
  Rect ComputeChildRect(const Entry& entry, Rect inner, float remaining,
                        float total_flex, float& cursor) const;

  BoxOrientation orientation_;
  float spacing_ = 0.0f;
  Insets padding_{};
  std::vector<Entry> entries_;
};

class HBox : public BoxLayout {
 public:
  HBox() : BoxLayout(BoxOrientation::kHorizontal) {}
};

class VBox : public BoxLayout {
 public:
  VBox() : BoxLayout(BoxOrientation::kVertical) {}
};

}  // namespace cppaint
