#include "cppaint/widgets/label.hpp"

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
  const float max_width = word_wrap_ ? available.width : kUnbounded;
  const Size text_size = ctx.TextMeasurer().MeasureText(
      text_, ctx.CurrentTheme().DefaultFont(), max_width);
  return {
      .min = {0.0f, text_size.height},
      .preferred = text_size,
      .max = {kUnbounded, kUnbounded},
  };
}

void Label::PaintSelf(IRenderContext& ctx) {
  static const DefaultStylePainter kFallbackPainter;
  const IStylePainter& painter =
      OwnerWindow() != nullptr ? OwnerWindow()->StylePainter()
                               : static_cast<const IStylePainter&>(kFallbackPainter);
  painter.PaintLabel(ctx, bounds_.LocalRect(), text_, text_align_, state_,
                     style_override_);
}

}  // namespace cppaint
