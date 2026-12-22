#include "cppaint/widgets/progress_bar.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace cppaint {

ProgressBar::ProgressBar(float initial_value)
    : value_(std::clamp(initial_value, 0.0f, 1.0f)) {}

void ProgressBar::SetValue(float value) {
  const float clamped = std::clamp(value, 0.0f, 1.0f);
  if (clamped == value_) {
    return;
  }
  value_ = clamped;
  MarkPaintDirty();
}

void ProgressBar::SetIndeterminate(bool indeterminate) {
  if (indeterminate_ == indeterminate) {
    return;
  }
  indeterminate_ = indeterminate;
  MarkPaintDirty();
}

void ProgressBar::SetIndeterminatePhase(float phase_0_to_1) {
  const float wrapped = phase_0_to_1 - std::floor(phase_0_to_1);
  if (wrapped == phase_) {
    return;
  }
  phase_ = wrapped;
  if (indeterminate_) {
    MarkPaintDirty();
  }
}

void ProgressBar::SetShowPercentage(bool show) {
  if (show_percentage_ == show) {
    return;
  }
  show_percentage_ = show;
  MarkPaintDirty();
}

SizeMetrics ProgressBar::MeasureCore(const MeasureContext& /*ctx*/,
                                     Size /*available*/) {
  const float h = show_percentage_ ? 22.0f : kHeight;
  return {
      .min = {80.0f, h},
      .preferred = {200.0f, h},
      .max = {kUnbounded, h},
  };
}

void ProgressBar::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();
  const float radius = std::min(theme.corner_radius, local.height * 0.5f);

  ctx.FillRoundedRect(local, radius, theme.bg_control);
  ctx.StrokeRoundedRect(local, radius, theme.border, 1.0f);

  const Rect inner = local.Deflate({1.0f, 1.0f, 1.0f, 1.0f});
  ctx.PushClip(inner);

  if (indeterminate_) {
    const float bar_w = std::max(24.0f, inner.width * 0.30f);
    const float x = inner.x - bar_w + phase_ * (inner.width + bar_w);
    ctx.FillRoundedRect({x, inner.y, bar_w, inner.height}, radius,
                        theme.accent);
  } else if (value_ > 0.0f) {
    const float fill_w = inner.width * value_;
    ctx.FillRoundedRect({inner.x, inner.y, fill_w, inner.height}, radius,
                        theme.accent);
  }

  ctx.PopClip();

  if (show_percentage_ && !indeterminate_) {
    const int pct = static_cast<int>(std::lround(value_ * 100.0f));
    FontDesc font = theme.DefaultFont();
    font.size = 11.5f;
    ctx.DrawString(std::to_string(pct) + "%", local, font, theme.text_primary,
                   TextAlignment::kCenter, TextAlignment::kCenter,
                   TextOverflow::kClip);
  }
}

}  // namespace cppaint
