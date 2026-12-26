#include "cppaint/core/style.hpp"

#include <algorithm>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

namespace {

Color Lighten(Color c, float amount) {
  const float t = std::clamp(amount, 0.0f, 1.0f);
  return {
      c.r + (1.0f - c.r) * t,
      c.g + (1.0f - c.g) * t,
      c.b + (1.0f - c.b) * t,
      c.a,
  };
}

Color Darken(Color c, float amount) {
  const float f = 1.0f - std::clamp(amount, 0.0f, 1.0f);
  return {c.r * f, c.g * f, c.b * f, c.a};
}

void PaintDropShadow(IRenderContext& ctx, Rect rect, float radius,
                     float shadow_alpha, float offset_y) {
  if (shadow_alpha <= 0.001f) {
    return;
  }
  const Rect shadow_rect{rect.x, rect.y + offset_y, rect.width, rect.height};
  ctx.FillRoundedRect(shadow_rect, radius, Color{0.0f, 0.0f, 0.0f, shadow_alpha});
}

void FillSurface(IRenderContext& ctx, Rect rect, float radius, Color base,
                 float gradient_strength, float gloss_alpha) {
  if (gradient_strength > 0.001f) {
    ctx.FillRoundedRectGradient(rect, radius, Lighten(base, gradient_strength),
                                Darken(base, gradient_strength));
  } else {
    ctx.FillRoundedRect(rect, radius, base);
  }

  if (gloss_alpha > 0.001f && rect.width > 4.0f && rect.height > 4.0f) {
    const Rect gloss_rect{
        rect.x + 1.0f,
        rect.y + 1.0f,
        rect.width - 2.0f,
        std::max(0.0f, rect.height * 0.48f - 1.0f),
    };
    const float gloss_radius = std::max(0.0f, radius - 1.0f);
    ctx.FillRoundedRectGradient(
        gloss_rect, gloss_radius, Color{1.0f, 1.0f, 1.0f, gloss_alpha},
        Color{1.0f, 1.0f, 1.0f, gloss_alpha * 0.15f});
  }
}

}  // namespace

void DefaultSurfacePainter::PaintControl(IRenderContext& ctx, Rect local,
                                         const WidgetState& state,
                                         const StyleOverride& style,
                                         ControlVariant variant) const {
  const Theme& theme = ctx.CurrentTheme();

  Color fill = style.background.value_or(theme.bg_control);
  if (!state.disabled && variant != ControlVariant::kInput) {
    if (state.pressed) {
      fill = style.background.has_value() ? Darken(fill, 0.18f)
                                          : theme.bg_pressed;
    } else if (state.hovered) {
      fill = style.background.has_value() ? Lighten(fill, 0.10f)
                                          : theme.bg_hover;
    }
  }

  const float radius = style.corner_radius.value_or(theme.corner_radius);
  const float base_bw = std::max(0.0f, theme.surface.border_width);
  const float border_w = state.focused ? std::max(1.5f, base_bw) : base_bw;
  const Color border =
      state.focused ? theme.accent : style.border.value_or(theme.border);

  if (variant == ControlVariant::kDefault && !state.pressed &&
      !state.disabled) {
    PaintDropShadow(ctx, local, radius, theme.surface.shadow_alpha,
                    theme.surface.shadow_offset_y);
  }

  if (variant == ControlVariant::kInput) {
    ctx.FillRoundedRect(local, radius, fill);
  } else {
    FillSurface(ctx, local, radius, fill, theme.surface.gradient_strength,
                state.disabled ? 0.0f : theme.surface.gloss_alpha);
  }

  if (border_w > 0.0f && border.a > 0.0f) {
    ctx.StrokeRoundedRect(local, radius, border, border_w);
  }
}

void DefaultSurfacePainter::PaintCard(IRenderContext& ctx, Rect local,
                                      const StyleOverride& style) const {
  const Theme& theme = ctx.CurrentTheme();
  const Color fill = style.background.value_or(theme.bg_control);
  const float radius = style.corner_radius.value_or(theme.corner_radius);
  const Color border = style.border.value_or(theme.border);
  const float border_w = std::max(0.0f, theme.surface.border_width);

  PaintDropShadow(ctx, local, radius, theme.surface.shadow_alpha,
                  theme.surface.shadow_offset_y);
  FillSurface(ctx, local, radius, fill, theme.surface.gradient_strength * 0.6f,
              theme.surface.gloss_alpha * 0.6f);

  if (border_w > 0.0f && border.a > 0.0f) {
    ctx.StrokeRoundedRect(local, radius, border, border_w);
  }
}

void DefaultSurfacePainter::PaintBarFill(IRenderContext& ctx, Rect local,
                                         Color base_color,
                                         float radius) const {
  if (local.width <= 0.0f || local.height <= 0.0f) {
    return;
  }
  const Theme& theme = ctx.CurrentTheme();
  FillSurface(ctx, local, radius, base_color, theme.surface.gradient_strength,
              theme.surface.gloss_alpha);
}

}  // namespace cppaint
