#pragma once

#include <optional>
#include <string_view>

#include "cppaint/core/geometry.hpp"
#include "cppaint/render/render_context.hpp"

namespace cppaint {

struct WidgetState;

// Per-widget optional style overrides (v0.6). Any unset field falls back to
// the active Theme token.
struct StyleOverride {
  std::optional<Color> background;
  std::optional<Color> foreground;
  std::optional<Color> border;
  std::optional<float> corner_radius;
  std::optional<float> font_size;

  bool operator==(const StyleOverride&) const = default;
};

// Pluggable rendering strategy separating widget behavior from visual look
// (SOLID / OCP).
class IStylePainter {
 public:
  virtual ~IStylePainter() = default;

  virtual void PaintButton(IRenderContext& ctx, Rect local,
                           std::string_view text, const WidgetState& state,
                           const StyleOverride& style) const = 0;

  virtual void PaintLabel(IRenderContext& ctx, Rect local,
                          std::string_view text, TextAlignment align,
                          const WidgetState& state,
                          const StyleOverride& style) const = 0;
};

class DefaultStylePainter : public IStylePainter {
 public:
  void PaintButton(IRenderContext& ctx, Rect local, std::string_view text,
                   const WidgetState& state,
                   const StyleOverride& style) const override;

  void PaintLabel(IRenderContext& ctx, Rect local, std::string_view text,
                  TextAlignment align, const WidgetState& state,
                  const StyleOverride& style) const override;
};

}  // namespace cppaint
