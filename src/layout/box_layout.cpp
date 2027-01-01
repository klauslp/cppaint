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

float MainAxis(Size s, bool horizontal) {
  return horizontal ? s.width : s.height;
}

float CrossAxis(Size s, bool horizontal) {
  return horizontal ? s.height : s.width;
}

float MainMargin(Insets m, bool horizontal) {
  return horizontal ? m.Horizontal() : m.Vertical();
}

float CrossMargin(Insets m, bool horizontal) {
  return horizontal ? m.Vertical() : m.Horizontal();
}

Size MakeAxisSize(float main, float cross, bool horizontal) {
  return horizontal ? Size{main, cross} : Size{cross, main};
}

void ResolveCrossSpan(Alignment align, float avail, float min_c, float pref_c,
                      float max_c, float& out_size, float& out_offset) {
  if (align == Alignment::kStretch) {
    out_size = ClampDimension(avail, min_c, max_c);
    return;
  }
  out_size = ClampDimension(pref_c, min_c, std::min(max_c, avail));
  if (align == Alignment::kCenter) {
    out_offset += (avail - out_size) * 0.5f;
  } else if (align == Alignment::kEnd) {
    out_offset += (avail - out_size);
  }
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

void BoxLayout::RunHeightForWidthPass(const MeasureContext& ctx,
                                      float /*inner_w*/, float inner_h,
                                      float remaining, float total_flex,
                                      float& max_min_cross,
                                      float& max_pref_cross) {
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
        horizontal && std::isfinite(inner_h)
            ? std::max(0.0f, inner_h - entry.item.margin.Vertical())
            : kUnbounded;
    entry.last_metrics = ApplyConstraints(
        entry.widget->Measure(ctx, {child_avail_w, child_avail_h}), entry.item);

    const float margin_main = MainMargin(entry.item.margin, horizontal);
    const float margin_cross = CrossMargin(entry.item.margin, horizontal);

    total_min_main +=
        MainAxis(entry.last_metrics.min, horizontal) + margin_main;
    const float c_pref_main =
        MainAxis(entry.last_metrics.preferred, horizontal) + margin_main;
    total_pref_main += c_pref_main;
    total_max_main = SafeAdd(
        total_max_main,
        SafeAdd(MainAxis(entry.last_metrics.max, horizontal), margin_main));

    if (entry.item.flex > 0.0f) {
      total_flex += entry.item.flex;
      flex_margins += margin_main;
    } else {
      fixed_main += c_pref_main;
    }

    max_min_cross = std::max(
        max_min_cross,
        CrossAxis(entry.last_metrics.min, horizontal) + margin_cross);
    max_pref_cross = std::max(
        max_pref_cross,
        CrossAxis(entry.last_metrics.preferred, horizontal) + margin_cross);
    max_max_cross = std::max(
        max_max_cross,
        SafeAdd(CrossAxis(entry.last_metrics.max, horizontal), margin_cross));
  }

  const float total_spacing =
      visible_count > 1 ? spacing_ * static_cast<float>(visible_count - 1) : 0.0f;

  if (horizontal && std::isfinite(inner_w) && total_flex > 0.0f) {
    const float remaining =
        std::max(0.0f, inner_w - fixed_main - total_spacing - flex_margins);
    RunHeightForWidthPass(ctx, inner_w, inner_h, remaining, total_flex,
                          max_min_cross, max_pref_cross);
  }

  const float pad_main = MainMargin(padding_, horizontal);
  const float pad_cross = CrossMargin(padding_, horizontal);
  return {
      .min = MakeAxisSize(total_min_main + total_spacing + pad_main,
                          max_min_cross + pad_cross, horizontal),
      .preferred = MakeAxisSize(total_pref_main + total_spacing + pad_main,
                                max_pref_cross + pad_cross, horizontal),
      .max = MakeAxisSize(SafeAdd(total_max_main + total_spacing, pad_main),
                          SafeAdd(max_max_cross, pad_cross), horizontal),
  };
}

Rect BoxLayout::ComputeChildRect(const Entry& entry, Rect inner,
                                 float remaining, float total_flex,
                                 float& cursor) const {
  const bool horizontal = (orientation_ == BoxOrientation::kHorizontal);
  const float inner_cross = horizontal ? inner.height : inner.width;

  const float min_main = MainAxis(entry.last_metrics.min, horizontal);
  const float pref_main = MainAxis(entry.last_metrics.preferred, horizontal);
  const float max_main = MainAxis(entry.last_metrics.max, horizontal);
  const float child_main =
      entry.item.flex > 0.0f
          ? ClampDimension(remaining * (entry.item.flex / total_flex), min_main,
                           max_main)
          : ClampDimension(pref_main, min_main, max_main);

  const float m_cross_start =
      horizontal ? entry.item.margin.top : entry.item.margin.left;
  const float avail_cross =
      std::max(0.0f, inner_cross - CrossMargin(entry.item.margin, horizontal));

  float child_cross = 0.0f;
  float cross_offset = (horizontal ? inner.y : inner.x) + m_cross_start;
  ResolveCrossSpan(entry.item.align, avail_cross,
                   CrossAxis(entry.last_metrics.min, horizontal),
                   CrossAxis(entry.last_metrics.preferred, horizontal),
                   CrossAxis(entry.last_metrics.max, horizontal), child_cross,
                   cross_offset);

  const float m_start =
      horizontal ? entry.item.margin.left : entry.item.margin.top;
  const float m_end =
      horizontal ? entry.item.margin.right : entry.item.margin.bottom;
  cursor += m_start;
  const Rect rect = horizontal
                        ? Rect{cursor, cross_offset, child_main, child_cross}
                        : Rect{cross_offset, cursor, child_cross, child_main};
  cursor += child_main + m_end + spacing_;
  return rect;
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
    const float margin_main = MainMargin(entry.item.margin, horizontal);
    if (entry.item.flex > 0.0f) {
      total_flex += entry.item.flex;
      flex_margins += margin_main;
    } else {
      fixed_main +=
          MainAxis(entry.last_metrics.preferred, horizontal) + margin_main;
    }
  }
  if (visible_count == 0) {
    return;
  }

  const float total_spacing = spacing_ * static_cast<float>(visible_count - 1);
  const float inner_main = horizontal ? inner.width : inner.height;
  const float remaining =
      std::max(0.0f, inner_main - fixed_main - total_spacing - flex_margins);

  float cursor = horizontal ? inner.x : inner.y;
  for (const Entry& entry : entries_) {
    if (entry.widget->IsVisible()) {
      entry.widget->Arrange(
          ComputeChildRect(entry, inner, remaining, total_flex, cursor));
    }
  }
}

}  // namespace cppaint
