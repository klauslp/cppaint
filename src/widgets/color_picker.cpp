#include "cppaint/widgets/color_picker.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/slider.hpp"
#include "cppaint/widgets/window.hpp"

namespace cppaint {

namespace {

constexpr std::array<Color, 16> kPresetColors{{
    Color::FromRgba8(255, 255, 255),
    Color::FromRgba8(200, 200, 210),
    Color::FromRgba8(120, 125, 138),
    Color::FromRgba8(30, 32, 38),
    Color::FromRgba8(255, 99, 99),
    Color::FromRgba8(255, 159, 67),
    Color::FromRgba8(255, 214, 70),
    Color::FromRgba8(46, 213, 115),
    Color::FromRgba8(0, 210, 211),
    Color::FromRgba8(76, 154, 255),
    Color::FromRgba8(95, 110, 255),
    Color::FromRgba8(190, 110, 255),
    Color::FromRgba8(255, 105, 180),
    Color::FromRgba8(165, 105, 65),
    Color::FromRgba8(0, 138, 105),
    Color::FromRgba8(20, 75, 155),
}};

uint8_t ToByte(float c) {
  return static_cast<uint8_t>(std::clamp(std::lround(c * 255.0f), 0L, 255L));
}

class SwatchGridWidget : public Widget {
 public:
  explicit SwatchGridWidget(std::function<void(Color)> on_pick)
      : on_pick_(std::move(on_pick)) {}

  EventResult OnMouseDown(const MouseEvent& event) override {
    if (event.button != MouseButton::kLeft) {
      return EventResult::kIgnored;
    }
    const int col = static_cast<int>(event.position.x / (kSwatch + kGap));
    const int row = static_cast<int>(event.position.y / (kSwatch + kGap));
    if (col >= 0 && col < kCols && row >= 0 && row < kRows) {
      const size_t idx = static_cast<size_t>(row * kCols + col);
      if (idx < kPresetColors.size() && on_pick_) {
        on_pick_(kPresetColors[idx]);
        return EventResult::kHandled;
      }
    }
    return EventResult::kIgnored;
  }

 protected:
  SizeMetrics MeasureCore(const MeasureContext& /*ctx*/,
                          Size /*available*/) override {
    const float w = kCols * kSwatch + (kCols - 1) * kGap;
    const float h = kRows * kSwatch + (kRows - 1) * kGap;
    return {.min = {w, h}, .preferred = {w, h}, .max = {w, h}};
  }

  void PaintSelf(IRenderContext& ctx) override {
    const Theme& theme = ctx.CurrentTheme();
    for (int r = 0; r < kRows; ++r) {
      for (int c = 0; c < kCols; ++c) {
        const size_t idx = static_cast<size_t>(r * kCols + c);
        const Rect rect{static_cast<float>(c) * (kSwatch + kGap),
                        static_cast<float>(r) * (kSwatch + kGap), kSwatch,
                        kSwatch};
        ctx.FillRoundedRect(rect, 3.0f, kPresetColors[idx]);
        ctx.StrokeRoundedRect(rect, 3.0f, theme.border, 1.0f);
      }
    }
  }

 private:
  static constexpr int kCols = 8;
  static constexpr int kRows = 2;
  static constexpr float kSwatch = 22.0f;
  static constexpr float kGap = 4.0f;
  std::function<void(Color)> on_pick_;
};

}  // namespace

class ColorPicker::PopupPaletteWidget : public Widget {
 public:
  PopupPaletteWidget(Color initial, bool show_alpha,
                     std::function<void(Color)> on_change)
      : color_(initial),
        show_alpha_(show_alpha),
        on_change_(std::move(on_change)),
        swatches_([this](Color picked) {
          color_.r = picked.r;
          color_.g = picked.g;
          color_.b = picked.b;
          SyncSliders();
          Emit();
        }) {
    r_slider_.SetRange(0.0f, 255.0f);
    g_slider_.SetRange(0.0f, 255.0f);
    b_slider_.SetRange(0.0f, 255.0f);
    a_slider_.SetRange(0.0f, 255.0f);
    r_slider_.SetStep(1.0f);
    g_slider_.SetStep(1.0f);
    b_slider_.SetStep(1.0f);
    a_slider_.SetStep(1.0f);

    r_slider_.on_changed = [this](float v) {
      color_.r = v / 255.0f;
      Emit();
    };
    g_slider_.on_changed = [this](float v) {
      color_.g = v / 255.0f;
      Emit();
    };
    b_slider_.on_changed = [this](float v) {
      color_.b = v / 255.0f;
      Emit();
    };
    a_slider_.on_changed = [this](float v) {
      color_.a = v / 255.0f;
      Emit();
    };

    SyncSliders();

    root_.SetPadding({10.0f, 10.0f, 10.0f, 10.0f});
    root_.SetSpacing(6.0f);
    root_.Add(swatches_);

    r_row_.SetSpacing(6.0f);
    r_row_.Add(r_label_, {.min_width = 14.0f});
    r_row_.Add(r_slider_, {.flex = 1.0f});
    root_.Add(r_row_);

    g_row_.SetSpacing(6.0f);
    g_row_.Add(g_label_, {.min_width = 14.0f});
    g_row_.Add(g_slider_, {.flex = 1.0f});
    root_.Add(g_row_);

    b_row_.SetSpacing(6.0f);
    b_row_.Add(b_label_, {.min_width = 14.0f});
    b_row_.Add(b_slider_, {.flex = 1.0f});
    root_.Add(b_row_);

    if (show_alpha_) {
      a_row_.SetSpacing(6.0f);
      a_row_.Add(a_label_, {.min_width = 14.0f});
      a_row_.Add(a_slider_, {.flex = 1.0f});
      root_.Add(a_row_);
    }

    AddChild(root_);
  }

  void Arrange(Rect bounds) override {
    bounds_ = bounds;
    root_.Arrange(bounds.LocalRect());
  }

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override {
    return root_.Measure(ctx, available);
  }

  void PaintSelf(IRenderContext& ctx) override {
    const Theme& theme = ctx.CurrentTheme();
    const Rect local = bounds_.LocalRect();
    ctx.FillRect(local, theme.bg_control);
    ctx.StrokeRect(local, theme.border, 1.0f);
  }

 private:
  void SyncSliders() {
    r_slider_.SetValue(static_cast<float>(ToByte(color_.r)));
    g_slider_.SetValue(static_cast<float>(ToByte(color_.g)));
    b_slider_.SetValue(static_cast<float>(ToByte(color_.b)));
    a_slider_.SetValue(static_cast<float>(ToByte(color_.a)));
  }

  void Emit() {
    if (on_change_) {
      on_change_(color_);
    }
  }

  Color color_;
  bool show_alpha_;
  std::function<void(Color)> on_change_;

  VBox root_;
  SwatchGridWidget swatches_;
  HBox r_row_;
  Label r_label_{"R"};
  Slider r_slider_;
  HBox g_row_;
  Label g_label_{"G"};
  Slider g_slider_;
  HBox b_row_;
  Label b_label_{"B"};
  Slider b_slider_;
  HBox a_row_;
  Label a_label_{"A"};
  Slider a_slider_;
};

ColorPicker::ColorPicker() { SetFocusable(true); }

ColorPicker::ColorPicker(Color initial_color) : color_(initial_color) {
  SetFocusable(true);
}

ColorPicker::~ColorPicker() {
  if (alive_token_) {
    *alive_token_ = false;
  }
  ClosePopup();
}

std::string ColorPicker::FormatHex(Color color, bool include_alpha) {
  char buf[16]{};
  if (include_alpha) {
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", ToByte(color.r),
                  ToByte(color.g), ToByte(color.b), ToByte(color.a));
  } else {
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", ToByte(color.r),
                  ToByte(color.g), ToByte(color.b));
  }
  return std::string(buf);
}

void ColorPicker::SetColor(Color color) {
  if (color_ == color) {
    return;
  }
  color_ = color;
  MarkPaintDirty();
}

void ColorPicker::SetShowAlpha(bool show_alpha) {
  if (show_alpha_ == show_alpha) {
    return;
  }
  show_alpha_ = show_alpha;
  MarkLayoutDirty();
  MarkPaintDirty();
}

void ColorPicker::ApplyColorFromPopup(Color new_color) {
  if (color_ == new_color) {
    return;
  }
  color_ = new_color;
  MarkPaintDirty();
  if (Window* owner = OwnerWindow()) {
    std::weak_ptr<bool> weak_alive = alive_token_;
    owner->Post([this, weak_alive, new_color]() {
      auto alive = weak_alive.lock();
      if (!alive || !*alive) {
        return;
      }
      if (on_color_changed) {
        on_color_changed(new_color);
      }
    });
  } else if (on_color_changed) {
    on_color_changed(new_color);
  }
}

void ColorPicker::OpenPopup() {
  if (IsPopupOpen() || state_.disabled) {
    return;
  }
  Window* owner = OwnerWindow();
  if (owner == nullptr) {
    return;
  }
  const Point win_origin = LocalToWindow({0.0f, 0.0f});
  const Point screen_origin = owner->ClientToScreen(win_origin);
  const Rect anchor{screen_origin.x, screen_origin.y, bounds_.width,
                    bounds_.height};
  const Size popup_size{228.0f, show_alpha_ ? 196.0f : 166.0f};

  popup_window_ =
      std::make_unique<Window>(owner->PlatformFactory(), owner, anchor,
                               popup_size);
  popup_content_ = std::make_unique<PopupPaletteWidget>(
      color_, show_alpha_, [this](Color c) { ApplyColorFromPopup(c); });
  popup_window_->SetRoot(popup_content_.get());
  popup_window_->Show();

  owner->on_before_mouse_down = [this]() { ClosePopup(); };
  MarkPaintDirty();
}

void ColorPicker::ClosePopup() {
  const bool was_open = (popup_window_ != nullptr);
  if (was_open) {
    if (Window* owner = OwnerWindow()) {
      owner->on_before_mouse_down = nullptr;
    }
  }
  if (popup_window_) {
    popup_window_->SetRoot(nullptr);
    popup_window_.reset();
  }
  popup_content_.reset();
  MarkPaintDirty();
}

EventResult ColorPicker::OnMouseDown(const MouseEvent& event) {
  if (state_.disabled || event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  if (IsPopupOpen()) {
    ClosePopup();
  } else {
    OpenPopup();
  }
  return EventResult::kHandled;
}

EventResult ColorPicker::OnKeyDown(const KeyEvent& event) {
  if (state_.disabled) {
    return EventResult::kIgnored;
  }
  if (event.key_code == key_code::kEscape && IsPopupOpen()) {
    ClosePopup();
    return EventResult::kHandled;
  }
  if (event.key_code == key_code::kSpace ||
      event.key_code == key_code::kEnter) {
    if (IsPopupOpen()) {
      ClosePopup();
    } else {
      OpenPopup();
    }
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

void ColorPicker::OnFocusLost() {
  Widget::OnFocusLost();
  ClosePopup();
}

SizeMetrics ColorPicker::MeasureCore(const MeasureContext& ctx,
                                     Size /*available*/) {
  const Theme& theme = ctx.CurrentTheme();
  const Size line =
      ctx.TextMeasurer().MeasureText("Mg", theme.DefaultFont(), kUnbounded);
  const float height = line.height + theme.padding_y * 2.0f;
  const float width = show_alpha_ ? 132.0f : 112.0f;
  return {
      .min = {width, height},
      .preferred = {width, height},
      .max = {kUnbounded, height},
  };
}

void ColorPicker::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  WidgetState eff_state = state_;
  if (IsPopupOpen()) {
    eff_state.hovered = true;
    eff_state.focused = true;
  }
  SurfacePainter().PaintControl(ctx, local, eff_state, style_override_,
                                ControlVariant::kDefault);

  const float swatch_size = std::max(12.0f, local.height - 10.0f);
  const Rect swatch{6.0f, (local.height - swatch_size) * 0.5f, swatch_size,
                    swatch_size};
  ctx.FillRoundedRect(swatch, 3.0f, color_);
  ctx.StrokeRoundedRect(swatch, 3.0f, theme.border, 1.0f);

  const float text_x = swatch.Right() + 8.0f;
  const Rect text_rect{text_x, 0.0f,
                       std::max(0.0f, local.width - text_x - 6.0f),
                       local.height};
  ctx.DrawString(FormatHex(color_, show_alpha_), text_rect, theme.DefaultFont(),
                 state_.disabled ? theme.text_disabled : theme.text_primary,
                 TextAlignment::kLeading, TextAlignment::kCenter,
                 TextOverflow::kClip);
}

}  // namespace cppaint
