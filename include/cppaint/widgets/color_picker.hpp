#pragma once

#include <functional>
#include <memory>
#include <string>

#include "cppaint/core/geometry.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class Window;

// Compact color-swatch widget that opens an unclipped WS_POPUP palette with
// preset swatches and RGBA sliders.
class ColorPicker : public Widget {
 public:
  ColorPicker();
  explicit ColorPicker(Color initial_color);
  ~ColorPicker() override;

  void SetColor(Color color);
  Color ColorValue() const { return color_; }

  void SetShowAlpha(bool show_alpha);
  bool ShowAlpha() const { return show_alpha_; }

  void OpenPopup();
  void ClosePopup();
  bool IsPopupOpen() const { return popup_window_ != nullptr; }

  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnKeyDown(const KeyEvent& event) override;
  void OnFocusLost() override;

  std::function<void(Color)> on_color_changed;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  class PopupPaletteWidget;

  static std::string FormatHex(Color color, bool include_alpha);
  void ApplyColorFromPopup(Color new_color);

  Color color_ = Color::FromRgba8(76, 154, 255);
  bool show_alpha_ = false;

  std::shared_ptr<bool> alive_token_ = std::make_shared<bool>(true);

  std::unique_ptr<PopupPaletteWidget> popup_content_;
  std::unique_ptr<Window> popup_window_;
};

}  // namespace cppaint
