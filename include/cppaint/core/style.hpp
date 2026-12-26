#pragma once

#include <optional>

#include "cppaint/core/geometry.hpp"
#include "cppaint/render/render_context.hpp"

namespace cppaint {

struct WidgetState;

// Per-widget optional style overrides. Any unset field falls back to the active
// Theme token.
struct StyleOverride {
  std::optional<Color> background;
  std::optional<Color> foreground;
  std::optional<Color> border;
  std::optional<float> corner_radius;
  std::optional<float> font_size;

  bool operator==(const StyleOverride&) const = default;
};

enum class ControlVariant {
  kDefault,  // Interactive controls: Button, ToggleButton, ComboBox, ColorPicker
  kInput,    // Recessed/flat inputs & tracks: TextBox, ProgressBar track
  kTab,      // Tab headers: TabBar, TabControl
};

// Slim, widget-agnostic surface rendering strategy (SOLID: SRP / OCP / ISP / DIP).
// Widgets draw their own content (text, icons, chevrons) and delegate surface
// chrome (shadow, gradient, gloss, border) to ISurfacePainter.
class ISurfacePainter {
 public:
  virtual ~ISurfacePainter() = default;

  virtual void PaintControl(
      IRenderContext& ctx, Rect local, const WidgetState& state,
      const StyleOverride& style,
      ControlVariant variant = ControlVariant::kDefault) const = 0;

  virtual void PaintCard(IRenderContext& ctx, Rect local,
                         const StyleOverride& style) const = 0;

  virtual void PaintBarFill(IRenderContext& ctx, Rect local, Color base_color,
                            float radius) const = 0;
};

class DefaultSurfacePainter : public ISurfacePainter {
 public:
  void PaintControl(
      IRenderContext& ctx, Rect local, const WidgetState& state,
      const StyleOverride& style,
      ControlVariant variant = ControlVariant::kDefault) const override;

  void PaintCard(IRenderContext& ctx, Rect local,
                 const StyleOverride& style) const override;

  void PaintBarFill(IRenderContext& ctx, Rect local, Color base_color,
                    float radius) const override;
};

}  // namespace cppaint
