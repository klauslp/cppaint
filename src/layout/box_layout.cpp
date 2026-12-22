#include "cppaint/layout/box_layout.hpp"

#include <algorithm>
#include <cmath>

namespace cppaint {

namespace {

float ClampDimension(float value, float min_val, float max_val) {
  if (value < min_val) {
    return min_val;
  }
  if (std::isfinite(max_val) && value > max_val) {
    return max_val;
  }
  return value;
}

float SafeAdd(float a, float b) {
  if (!std::isfinite(a) || !std::isfinite(b)) {
    return kUnbounded;
  }
  return a + b;
}

}  // namespace

BoxLayout::BoxLayout(BoxOrientation orientation) : orientation_(orientation) {}

void BoxLayout::Add(Widget& child, FlexItem item) {
  // Update existing entry if child is already present.
  for (Entry& entry : entries_) {
    if (entry.widget == &child) {
      entry.item = item;
      MarkLayoutDirty();
      return;
    }
  }
  entries_.push_back(Entry{&child, item, {}});
  AddChild(child);
}

void BoxLayout::SetSpacing(float spacing) {
  if (spacing_ == spacing) {
    return;
  }
  spacing_ = std::max(0.0f, spacing);
  MarkLayoutDirty();
}

void BoxLayout::SetPadding(Insets padding) {
  if (padding_ == padding) {
    return;
  }
  padding_ = padding;
  MarkLayoutDirty();
}

void BoxLayout::OnChildRemoved(Widget* child) {
  std::erase_if(entries_,
                [child](const Entry& entry) { return entry.widget == child; });
}

SizeMetrics BoxLayout::ApplyConstraints(SizeMetrics metrics,
                                        const FlexItem& item) {
  if (item.min_width.has_value()) {
    metrics.min.width = std::max(metrics.min.width, *item.min_width);
  }
  if (item.max_width.has_value()) {
    metrics.max.width = std::min(metrics.max.width, *item.max_width);
    metrics.min.width = std::min(metrics.min.width, metrics.max.width);
  }
  metrics.preferred.width =
      ClampDimension(metrics.preferred.width, metrics.min.width,
                     metrics.max.width);

  if (item.min_height.has_value()) {
    metrics.min.height = std::max(metrics.min.height, *item.min_height);
  }
  if (item.max_height.has_value()) {
    metrics.max.height = std::min(metrics.max.height, *item.max_height);
    metrics.min.height = std::min(metrics.min.height, metrics.max.height);
  }
  metrics.preferred.height =
      ClampDimension(metrics.preferred.height, metrics.min.height,
                     metrics.max.height);
  return metrics;
}

SizeMetrics BoxLayout::MeasureCore(const MeasureContext& ctx, Size available) {
  const bool horizontal = (orientation_ == BoxOrientation::kHorizontal);

  const float inner_w = std::isfinite(available.width)
                            ? std::max(0.0f, available.width - padding_.Horizontal())
                            : kUnbounded;
  const float inner_h = std::isfinite(available.height)
                            ? std::max(0.0f, available.height - padding_.Vertical())
                            : kUnbounded;

  int visible_count = 0;
  float total_min_main = 0.0f;
  float total_pref_main = 0.0f;
  float total_max_main = 0.0f;
  float max_min_cross = 0.0f;
  float max_pref_cross = 0.0f;
  float max_max_cross = 0.0f;
  float total_flex = 0.0f;
  float fixed_main = 0.0f;
  float flex_margins = 0.0f;

  // First pass: measure all visible children.
  for (Entry& entry : entries_) {
    if (!entry.widget->IsVisible()) {
      continue;
    }
    ++visible_count;

    const float child_avail_w =
        std::isfinite(inner_w)
            ? std::max(0.0f, inner_w - entry.item.margin.Horizontal())
            : kUnbounded;
    const float child_avail_h =
        std::isfinite(inner_h)
            ? std::max(0.0f, inner_h - entry.item.margin.Vertical())
            : kUnbounded;

    const Size child_avail = horizontal ? Size{child_avail_w, child_avail_h}
                                        : Size{child_avail_w, kUnbounded};

    entry.last_metrics =
        ApplyConstraints(entry.widget->Measure(ctx, child_avail), entry.item);

    const float margin_main = horizontal ? entry.item.margin.Horizontal()
                                         : entry.item.margin.Vertical();
    const float margin_cross = horizontal ? entry.item.margin.Vertical()
                                          : entry.item.margin.Horizontal();

    const float c_min_main =
        (horizontal ? entry.last_metrics.min.width : entry.last_metrics.min.height) +
        margin_main;
    const float c_pref_main =
        (horizontal ? entry.last_metrics.preferred.width
                    : entry.last_metrics.preferred.height) +
        margin_main;
    const float c_max_main = SafeAdd(
        horizontal ? entry.last_metrics.max.width : entry.last_metrics.max.height,
        margin_main);

    total_min_main += c_min_main;
    total_pref_main += c_pref_main;
    total_max_main = SafeAdd(total_max_main, c_max_main);

    if (entry.item.flex > 0.0f) {
      total_flex += entry.item.flex;
      flex_margins += margin_main;
    } else {
      fixed_main += c_pref_main;
    }

    const float c_min_cross =
        (horizontal ? entry.last_metrics.min.height : entry.last_metrics.min.width) +
        margin_cross;
    const float c_pref_cross =
        (horizontal ? entry.last_metrics.preferred.height
                    : entry.last_metrics.preferred.width) +
        margin_cross;
    const float c_max_cross = SafeAdd(
        horizontal ? entry.last_metrics.max.height : entry.last_metrics.max.width,
        margin_cross);

    max_min_cross = std::max(max_min_cross, c_min_cross);
    max_pref_cross = std::max(max_pref_cross, c_pref_cross);
    max_max_cross = std::max(max_max_cross, c_max_cross);
  }

  const float total_spacing =
      visible_count > 1 ? spacing_ * static_cast<float>(visible_count - 1) : 0.0f;

  // Height-for-width second pass for HBox when final width is known.
  if (horizontal && std::isfinite(inner_w) && total_flex > 0.0f) {
    const float remaining =
        std::max(0.0f, inner_w - fixed_main - total_spacing - flex_margins);
    max_min_cross = 0.0f;
    max_pref_cross = 0.0f;
    for (Entry& entry : entries_) {
      if (!entry.widget->IsVisible()) {
        continue;
      }
      if (entry.item.flex > 0.0f && entry.widget->IsHeightForWidth()) {
        const float assigned_w = ClampDimension(
            remaining * (entry.item.flex / total_flex),
            entry.last_metrics.min.width, entry.last_metrics.max.width);
        entry.last_metrics = ApplyConstraints(
            entry.widget->Measure(ctx, {assigned_w, inner_h}), entry.item);
      }
      const float margin_cross = entry.item.margin.Vertical();
      max_min_cross =
          std::max(max_min_cross, entry.last_metrics.min.height + margin_cross);
      max_pref_cross = std::max(
          max_pref_cross, entry.last_metrics.preferred.height + margin_cross);
    }
  }

  SizeMetrics result{};
  if (horizontal) {
    result.min = {total_min_main + total_spacing + padding_.Horizontal(),
                  max_min_cross + padding_.Vertical()};
    result.preferred = {total_pref_main + total_spacing + padding_.Horizontal(),
                        max_pref_cross + padding_.Vertical()};
    result.max = {
        SafeAdd(total_max_main + total_spacing, padding_.Horizontal()),
        SafeAdd(max_max_cross, padding_.Vertical())};
  } else {
    result.min = {max_min_cross + padding_.Horizontal(),
                  total_min_main + total_spacing + padding_.Vertical()};
    result.preferred = {max_pref_cross + padding_.Horizontal(),
                        total_pref_main + total_spacing + padding_.Vertical()};
    result.max = {
        SafeAdd(max_max_cross, padding_.Horizontal()),
        SafeAdd(total_max_main + total_spacing, padding_.Vertical())};
  }
  return result;
}

void BoxLayout::Arrange(Rect bounds) {
  bounds_ = bounds;
  const Rect inner = bounds.LocalRect().Deflate(padding_);
  const bool horizontal = (orientation_ == BoxOrientation::kHorizontal);

  int visible_count = 0;
  float fixed_main = 0.0f;
  float total_flex = 0.0f;
  float flex_margins = 0.0f;

  for (const Entry& entry : entries_) {
    if (!entry.widget->IsVisible()) {
      continue;
    }
    ++visible_count;
    const float margin_main = horizontal ? entry.item.margin.Horizontal()
                                         : entry.item.margin.Vertical();
    if (entry.item.flex > 0.0f) {
      total_flex += entry.item.flex;
      flex_margins += margin_main;
    } else {
      const float pref = horizontal ? entry.last_metrics.preferred.width
                                    : entry.last_metrics.preferred.height;
      fixed_main += pref + margin_main;
    }
  }

  if (visible_count == 0) {
    return;
  }

  const float total_spacing = spacing_ * static_cast<float>(visible_count - 1);
  const float inner_main = horizontal ? inner.width : inner.height;
  const float inner_cross = horizontal ? inner.height : inner.width;
  const float remaining =
      std::max(0.0f, inner_main - fixed_main - total_spacing - flex_margins);

  float cursor = horizontal ? inner.x : inner.y;

  for (const Entry& entry : entries_) {
    if (!entry.widget->IsVisible()) {
      continue;
    }

    const float min_main = horizontal ? entry.last_metrics.min.width
                                      : entry.last_metrics.min.height;
    const float pref_main = horizontal ? entry.last_metrics.preferred.width
                                       : entry.last_metrics.preferred.height;
    const float max_main = horizontal ? entry.last_metrics.max.width
                                      : entry.last_metrics.max.height;

    const float min_cross = horizontal ? entry.last_metrics.min.height
                                       : entry.last_metrics.min.width;
    const float pref_cross = horizontal ? entry.last_metrics.preferred.height
                                        : entry.last_metrics.preferred.width;
    const float max_cross = horizontal ? entry.last_metrics.max.height
                                       : entry.last_metrics.max.width;

    const float child_main =
        entry.item.flex > 0.0f
            ? ClampDimension(remaining * (entry.item.flex / total_flex),
                             min_main, max_main)
            : ClampDimension(pref_main, min_main, max_main);

    const float margin_cross_start =
        horizontal ? entry.item.margin.top : entry.item.margin.left;
    const float margin_cross_end =
        horizontal ? entry.item.margin.bottom : entry.item.margin.right;
    const float avail_cross =
        std::max(0.0f, inner_cross - margin_cross_start - margin_cross_end);

    float child_cross = 0.0f;
    float cross_offset = (horizontal ? inner.y : inner.x) + margin_cross_start;

    switch (entry.item.align) {
      case Alignment::kStretch:
        child_cross = ClampDimension(avail_cross, min_cross, max_cross);
        break;
      case Alignment::kStart:
        child_cross = ClampDimension(pref_cross, min_cross,
                                     std::min(max_cross, avail_cross));
        break;
      case Alignment::kCenter:
        child_cross = ClampDimension(pref_cross, min_cross,
                                     std::min(max_cross, avail_cross));
        cross_offset += (avail_cross - child_cross) * 0.5f;
        break;
      case Alignment::kEnd:
        child_cross = ClampDimension(pref_cross, min_cross,
                                     std::min(max_cross, avail_cross));
        cross_offset += (avail_cross - child_cross);
        break;
    }

    Rect child_rect{};
    if (horizontal) {
      cursor += entry.item.margin.left;
      child_rect = {cursor, cross_offset, child_main, child_cross};
      cursor += child_main + entry.item.margin.right + spacing_;
    } else {
      cursor += entry.item.margin.top;
      child_rect = {cross_offset, cursor, child_cross, child_main};
      cursor += child_main + entry.item.margin.bottom + spacing_;
    }

    entry.widget->Arrange(child_rect);
  }
}

}  // namespace cppaint
