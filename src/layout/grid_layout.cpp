#include "cppaint/layout/grid_layout.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cppaint {

namespace {

float AlignOffset(Alignment align, float avail, float size) {
  switch (align) {
    case Alignment::kCenter:
      return std::max(0.0f, (avail - size) * 0.5f);
    case Alignment::kEnd:
      return std::max(0.0f, avail - size);
    case Alignment::kStart:
    case Alignment::kStretch:
      return 0.0f;
  }
  return 0.0f;
}

}  // namespace

void Grid::SetColumns(std::vector<TrackSize> columns) {
  columns_ = std::move(columns);
  MarkLayoutDirty();
}

void Grid::SetRows(std::vector<TrackSize> rows) {
  rows_ = std::move(rows);
  MarkLayoutDirty();
}

void Grid::SetSpacing(float col_spacing, float row_spacing) {
  col_spacing_ = std::max(0.0f, col_spacing);
  row_spacing_ = std::max(0.0f, row_spacing);
  MarkLayoutDirty();
}

void Grid::SetPadding(Insets padding) {
  padding_ = padding;
  MarkLayoutDirty();
}

void Grid::Add(Widget& child, GridItem item) {
  item.row_span = std::max<size_t>(1, item.row_span);
  item.col_span = std::max<size_t>(1, item.col_span);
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

void Grid::OnChildRemoved(Widget* child) {
  std::erase_if(entries_,
                [child](const Entry& entry) { return entry.widget == child; });
}

std::vector<float> Grid::ResolveTracks(const std::vector<TrackSize>& defs,
                                       const std::vector<float>& auto_sizes,
                                       float total_available,
                                       float spacing) const {
  const size_t n = defs.size();
  std::vector<float> resolved(n, 0.0f);
  if (n == 0) {
    return resolved;
  }

  float fixed_sum = 0.0f;
  float star_weight_sum = 0.0f;
  for (size_t i = 0; i < n; ++i) {
    switch (defs[i].kind) {
      case TrackSize::Kind::kFixed:
        resolved[i] = std::max(0.0f, defs[i].value);
        fixed_sum += resolved[i];
        break;
      case TrackSize::Kind::kAuto:
        resolved[i] = i < auto_sizes.size() ? auto_sizes[i] : 0.0f;
        fixed_sum += resolved[i];
        break;
      case TrackSize::Kind::kStar:
        star_weight_sum += std::max(0.0f, defs[i].value);
        break;
    }
  }

  const float total_spacing = spacing * static_cast<float>(n - 1);
  if (star_weight_sum > 0.0f) {
    const float remaining =
        std::isfinite(total_available)
            ? std::max(0.0f, total_available - fixed_sum - total_spacing)
            : 0.0f;
    for (size_t i = 0; i < n; ++i) {
      if (defs[i].kind == TrackSize::Kind::kStar) {
        const float star_share =
            remaining * (std::max(0.0f, defs[i].value) / star_weight_sum);
        resolved[i] = std::isfinite(total_available)
                          ? star_share
                          : (i < auto_sizes.size() ? auto_sizes[i] : 0.0f);
      }
    }
  }
  return resolved;
}

SizeMetrics Grid::MeasureCore(const MeasureContext& ctx, Size available) {
  const size_t col_count = std::max<size_t>(1, columns_.size());
  const size_t row_count = std::max<size_t>(1, rows_.size());
  const std::vector<TrackSize> col_defs =
      columns_.empty() ? std::vector<TrackSize>{TrackSize::Star()} : columns_;
  const std::vector<TrackSize> row_defs =
      rows_.empty() ? std::vector<TrackSize>{TrackSize::Auto()} : rows_;

  auto_col_widths_.assign(col_count, 0.0f);
  auto_row_heights_.assign(row_count, 0.0f);

  for (Entry& entry : entries_) {
    if (!entry.widget->IsVisible()) {
      continue;
    }
    entry.last_metrics = entry.widget->Measure(ctx, {kUnbounded, kUnbounded});
    const float child_w =
        entry.last_metrics.preferred.width + entry.item.margin.Horizontal();
    const float child_h =
        entry.last_metrics.preferred.height + entry.item.margin.Vertical();

    if (entry.item.col < col_count && entry.item.col_span == 1) {
      auto_col_widths_[entry.item.col] =
          std::max(auto_col_widths_[entry.item.col], child_w);
    }
    if (entry.item.row < row_count && entry.item.row_span == 1) {
      auto_row_heights_[entry.item.row] =
          std::max(auto_row_heights_[entry.item.row], child_h);
    }
  }

  const float inner_w =
      std::isfinite(available.width)
          ? std::max(0.0f, available.width - padding_.Horizontal())
          : kUnbounded;
  const float inner_h =
      std::isfinite(available.height)
          ? std::max(0.0f, available.height - padding_.Vertical())
          : kUnbounded;

  const auto resolved_cols =
      ResolveTracks(col_defs, auto_col_widths_, inner_w, col_spacing_);
  const auto resolved_rows =
      ResolveTracks(row_defs, auto_row_heights_, inner_h, row_spacing_);

  float pref_w = padding_.Horizontal() +
                 col_spacing_ * static_cast<float>(col_count - 1);
  for (float w : resolved_cols) {
    pref_w += w;
  }
  float pref_h = padding_.Vertical() +
                 row_spacing_ * static_cast<float>(row_count - 1);
  for (float h : resolved_rows) {
    pref_h += h;
  }

  return {
      .min = {padding_.Horizontal(), padding_.Vertical()},
      .preferred = {pref_w, pref_h},
      .max = {kUnbounded, kUnbounded},
  };
}

void Grid::Arrange(Rect bounds) {
  bounds_ = bounds;
  const Rect inner = bounds.LocalRect().Deflate(padding_);

  const std::vector<TrackSize> col_defs =
      columns_.empty() ? std::vector<TrackSize>{TrackSize::Star()} : columns_;
  const std::vector<TrackSize> row_defs =
      rows_.empty() ? std::vector<TrackSize>{TrackSize::Auto()} : rows_;

  const auto col_w =
      ResolveTracks(col_defs, auto_col_widths_, inner.width, col_spacing_);
  const auto row_h =
      ResolveTracks(row_defs, auto_row_heights_, inner.height, row_spacing_);

  std::vector<float> col_x(col_w.size(), inner.x);
  for (size_t c = 1; c < col_w.size(); ++c) {
    col_x[c] = col_x[c - 1] + col_w[c - 1] + col_spacing_;
  }
  std::vector<float> row_y(row_h.size(), inner.y);
  for (size_t r = 1; r < row_h.size(); ++r) {
    row_y[r] = row_y[r - 1] + row_h[r - 1] + row_spacing_;
  }

  for (const Entry& entry : entries_) {
    if (!entry.widget->IsVisible()) {
      continue;
    }
    if (entry.item.col >= col_w.size() || entry.item.row >= row_h.size()) {
      continue;
    }

    const size_t c_end =
        std::min(col_w.size(), entry.item.col + entry.item.col_span);
    const size_t r_end =
        std::min(row_h.size(), entry.item.row + entry.item.row_span);

    float span_w = 0.0f;
    for (size_t c = entry.item.col; c < c_end; ++c) {
      span_w += col_w[c];
      if (c + 1 < c_end) {
        span_w += col_spacing_;
      }
    }
    float span_h = 0.0f;
    for (size_t r = entry.item.row; r < r_end; ++r) {
      span_h += row_h[r];
      if (r + 1 < r_end) {
        span_h += row_spacing_;
      }
    }

    const float avail_w = std::max(0.0f, span_w - entry.item.margin.Horizontal());
    const float avail_h = std::max(0.0f, span_h - entry.item.margin.Vertical());

    const float child_w =
        entry.item.h_align == Alignment::kStretch
            ? avail_w
            : std::min(avail_w, entry.last_metrics.preferred.width);
    const float child_h =
        entry.item.v_align == Alignment::kStretch
            ? avail_h
            : std::min(avail_h, entry.last_metrics.preferred.height);

    const float x = col_x[entry.item.col] + entry.item.margin.left +
                    AlignOffset(entry.item.h_align, avail_w, child_w);
    const float y = row_y[entry.item.row] + entry.item.margin.top +
                    AlignOffset(entry.item.v_align, avail_h, child_h);

    entry.widget->Arrange({x, y, child_w, child_h});
  }
}

}  // namespace cppaint
