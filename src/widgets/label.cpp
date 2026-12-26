#include "cppaint/widgets/label.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "cppaint/widgets/window.hpp"

namespace cppaint {

Label::Label(std::string text) : text_(std::move(text)) {}

void Label::SetText(std::string text) {
  if (text_ == text) {
    return;
  }
  text_ = std::move(text);
  MarkLayoutDirty();
  MarkPaintDirty();
}

void Label::SetTextAlignment(TextAlignment align) {
  if (text_align_ == align) {
    return;
  }
  text_align_ = align;
  MarkPaintDirty();
}

void Label::SetWordWrap(bool wrap) {
  if (word_wrap_ == wrap) {
    return;
  }
  word_wrap_ = wrap;
  MarkLayoutDirty();
}

SizeMetrics Label::MeasureCore(const MeasureContext& ctx, Size available) {
  const Theme& theme = ctx.CurrentTheme();
  FontDesc font = theme.DefaultFont();
  if (style_override_.font_size.has_value()) {
    font.size = *style_override_.font_size;
  }

  const bool is_card = style_override_.background.has_value();
  const float pad_x = is_card ? 12.0f : 0.0f;
  const float pad_y = is_card ? theme.padding_y * 2.0f : 0.0f;
  const float max_width =
      word_wrap_
          ? (std::isfinite(available.width)
                 ? std::max(0.0f, available.width - pad_x)
                 : kUnbounded)
          : kUnbounded;
  const Size text_size = ctx.TextMeasurer().MeasureText(text_, font, max_width);
  return {
      .min = {0.0f, text_size.height + pad_y},
      .preferred = {text_size.width + pad_x, text_size.height + pad_y},
      .max = {kUnbounded, kUnbounded},
  };
}

void Label::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();
  Rect text_rect = local;
  if (style_override_.background.has_value()) {
    SurfacePainter().PaintCard(ctx, local, style_override_);
    if (local.width > 16.0f) {
      text_rect = local.Deflate({6.0f, 0.0f, 6.0f, 0.0f});
    }
  }

  FontDesc font = theme.DefaultFont();
  if (style_override_.font_size.has_value()) {
    font.size = *style_override_.font_size;
  }
  const Color color =
      state_.disabled ? theme.text_disabled
                      : style_override_.foreground.value_or(theme.text_primary);
  ctx.DrawString(text_, text_rect, font, color, text_align_,
                 TextAlignment::kCenter);
}

}  // namespace cppaint
