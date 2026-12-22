#pragma once

#include <vector>

#include "cppaint/core/geometry.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

struct TrackSize {
  enum class Kind {
    kFixed,
    kAuto,
    kStar,
  };

  Kind kind = Kind::kStar;
  float value = 1.0f;

  static constexpr TrackSize Fixed(float dips) { return {Kind::kFixed, dips}; }
  static constexpr TrackSize Auto() { return {Kind::kAuto, 0.0f}; }
  static constexpr TrackSize Star(float weight = 1.0f) {
    return {Kind::kStar, weight};
  }
};

struct GridItem {
  size_t row = 0;
  size_t col = 0;
  size_t row_span = 1;
  size_t col_span = 1;
  Alignment h_align = Alignment::kStretch;
  Alignment v_align = Alignment::kStretch;
  Insets margin{};
};

class Grid : public Widget {
 public:
  Grid() = default;

  void SetColumns(std::vector<TrackSize> columns);
  void SetRows(std::vector<TrackSize> rows);
  void SetSpacing(float col_spacing, float row_spacing);
  void SetPadding(Insets padding);

  void Add(Widget& child, GridItem item = {});

  void Arrange(Rect bounds) override;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void OnChildRemoved(Widget* child) override;

 private:
  struct Entry {
    Widget* widget = nullptr;
    GridItem item{};
    SizeMetrics last_metrics{};
  };

  std::vector<float> ResolveTracks(const std::vector<TrackSize>& defs,
                                   const std::vector<float>& auto_sizes,
                                   float total_available, float spacing) const;

  std::vector<TrackSize> columns_;
  std::vector<TrackSize> rows_;
  float col_spacing_ = 0.0f;
  float row_spacing_ = 0.0f;
  Insets padding_{};

  std::vector<Entry> entries_;
  std::vector<float> auto_col_widths_;
  std::vector<float> auto_row_heights_;
};

}  // namespace cppaint
