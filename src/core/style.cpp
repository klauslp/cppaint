#include "cppaint/core/style.hpp"

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

void DefaultStylePainter::PaintButton(IRenderContext& ctx, Rect local,
                                      std::string_view text,
                                      const WidgetState& state,
                                      const StyleOverride& style) const {
  const Theme& theme = ctx.CurrentTheme();

  Color fill = style.background.value_or(theme.bg_control);
  if (!state.disabled) {
    if (state.pressed) {
      fill = style.background.has_value()
                 ? Color{fill.r * 0.82f, fill.g * 0.82f, fill.b * 0.82f, fill.a}
                 : theme.bg_pressed;
    } else if (state.hovered) {
      fill = style.background.has_value()
                 ? Color{std::min(1.0f, fill.r * 1.12f),
                         std::min(1.0f, fill.g * 1.12f),
                         std::min(1.0f, fill.b * 1.12f), fill.a}
                 : theme.bg_hover;
    }
  }

  const float radius = style.corner_radius.value_or(theme.corner_radius);
  const Color border =
      state.focused ? theme.accent : style.border.value_or(theme.border);

  ctx.FillRoundedRect(local, radius, fill);
  ctx.StrokeRoundedRect(local, radius, border, state.focused ? 1.5f : 1.0f);

  FontDesc font = theme.DefaultFont();
  if (style.font_size.has_value()) {
    font.size = *style.font_size;
  }
  const Color text_color =
      state.disabled ? theme.text_disabled
                     : style.foreground.value_or(theme.text_primary);
  ctx.DrawString(text, local, font, text_color, TextAlignment::kCenter,
                 TextAlignment::kCenter, TextOverflow::kEllipsis);
}

void DefaultStylePainter::PaintLabel(IRenderContext& ctx, Rect local,
                                     std::string_view text, TextAlignment align,
                                     const WidgetState& state,
                                     const StyleOverride& style) const {
  const Theme& theme = ctx.CurrentTheme();
  FontDesc font = theme.DefaultFont();
  if (style.font_size.has_value()) {
    font.size = *style.font_size;
  }
  const Color color =
      state.disabled ? theme.text_disabled
                     : style.foreground.value_or(theme.text_primary);
  ctx.DrawString(text, local, font, color, align, TextAlignment::kCenter);
}

}  // namespace cppaint
