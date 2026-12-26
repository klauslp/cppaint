// cppaint v0.6 / v1.0 Example — Grid Layout, StyleOverride, ISurfacePainter & Themes
//
// Demonstrates:
// - Grid layout with Fixed, Auto, and Star tracks + col_span
// - Per-widget StyleOverride (accent primary button, custom corner radius)
// - Pluggable ISurfacePainter (switch between Default and Flat Sharp)
// - External TOML-style theme loading with SurfaceTokens (gloss, gradient, shadow)

#include <array>
#include <memory>
#include <string>

#include "cppaint/core/application.hpp"
#include "cppaint/core/style.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/grid_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/progress_bar.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

// Example custom ISurfacePainter: crisp zero-radius flat style with accent bar.
class FlatSharpPainter : public cppaint::DefaultSurfacePainter {
 public:
  void PaintControl(cppaint::IRenderContext& ctx, cppaint::Rect local,
                    const cppaint::WidgetState& state,
                    const cppaint::StyleOverride& style,
                    cppaint::ControlVariant variant) const override {
    cppaint::StyleOverride flat_style = style;
    flat_style.corner_radius = 0.0f;
    DefaultSurfacePainter::PaintControl(ctx, local, state, flat_style, variant);
    if (variant == cppaint::ControlVariant::kDefault &&
        (state.hovered || state.focused)) {
      ctx.FillRect({local.x, local.Bottom() - 2.5f, local.width, 2.5f},
                   ctx.CurrentTheme().accent);
    }
  }
};

constexpr const char* kDarkGlossyThemeToml = R"(
  # Dark theme keeping #1E1E22 window background with glossy/elevated controls
  bg_window        = #1E1E22
  bg_control       = #303036
  bg_hover         = #3E3E46
  bg_pressed       = #26262C
  border           = #52525C
  accent           = #4C9AFF
  text_primary     = #F0F0F4
  text_disabled    = #82828C
  corner_radius    = 6.0
  surface_gloss    = 0.14
  surface_gradient = 0.12
  shadow_alpha     = 0.30
  shadow_offset_y  = 2.0
  border_width     = 1.0
)";

constexpr const char* kNordThemeToml = R"(
  # Nord-inspired external theme with surface tokens
  bg_window        = #2E3440
  bg_control       = #3B4252
  bg_hover         = #434C5E
  bg_pressed       = #242933
  border           = #4C566A
  accent           = #88C0D0
  text_primary     = #ECEFF4
  text_disabled    = #7B88A1
  corner_radius    = 8.0
  surface_gloss    = 0.12
  surface_gradient = 0.10
  shadow_alpha     = 0.25
  shadow_offset_y  = 2.0
  border_width     = 1.0
)";

class GridStylingWindow : public cppaint::Window {
 public:
  GridStylingWindow() {
    SetTitle("cppaint — Grid & Surface Styling");
    SetSize({520.0f, 300.0f});
    SetTheme(cppaint::Theme::Dark());

    title_.SetText("Grid Form + Pluggable Surface Styling");
    title_.SetStyleOverride({
        .background = cppaint::Color::FromRgba8(44, 48, 58),
        .font_size = 18.0f,
    });

    name_label_.SetText("Project:");
    name_input_.SetPlaceholder("cppaint");
    author_label_.SetText("Author:");
    author_input_.SetPlaceholder("Your name");
    progress_label_.SetText("Surface Fill:");
    progress_.SetValue(0.65f);
    progress_.SetShowPercentage(true);

    theme_btn_.SetText("Dark Glossy Theme");
    theme_btn_.SetStyleOverride({
        .background = cppaint::Color::FromRgba8(46, 125, 210),
        .foreground = cppaint::Color::FromRgba8(255, 255, 255),
        .border = cppaint::Color::FromRgba8(90, 165, 245),
    });
    theme_btn_.on_click = [this]() {
      theme_mode_ = (theme_mode_ + 1) % 3;
      if (theme_mode_ == 0) {
        SetTheme(cppaint::Theme::Dark());
        theme_btn_.SetText("Dark Glossy Theme");
      } else if (theme_mode_ == 1) {
        SetTheme(cppaint::Theme::LoadFromString(kDarkGlossyThemeToml));
        theme_btn_.SetText("Nord Glossy Theme");
      } else {
        SetTheme(cppaint::Theme::LoadFromString(kNordThemeToml));
        theme_btn_.SetText("Restore Dark Flat");
      }
    };

    painter_btn_.SetText("Switch to Flat Painter");
    painter_btn_.SetTooltip("Swap the window's ISurfacePainter at runtime");
    painter_btn_.on_click = [this]() {
      if (flat_painter_) {
        SetSurfacePainter(std::make_shared<cppaint::DefaultSurfacePainter>());
        painter_btn_.SetText("Switch to Flat Painter");
      } else {
        SetSurfacePainter(std::make_shared<FlatSharpPainter>());
        painter_btn_.SetText("Switch to Default Painter");
      }
      flat_painter_ = !flat_painter_;
    };

    load_file_btn_.SetText("Load .theme File...");
    load_file_btn_.SetTooltip("Load an external TOML-style .theme file from disk");
    load_file_btn_.on_click = [this]() {
      const std::array<cppaint::FileFilter, 2> filters{{
          {"Theme files", "*.theme"},
          {"All files", "*.*"},
      }};
      if (auto path = OpenFileDialog("Select cppaint Theme", filters)) {
        if (auto loaded = cppaint::Theme::LoadFromFile(*path)) {
          SetTheme(*loaded);
        } else {
          ShowMessageBox("Theme Error", "Could not read theme file.",
                         cppaint::MessageBoxButtons::kOk,
                         cppaint::MessageBoxIcon::kError);
        }
      }
    };

    grid_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    grid_.SetSpacing(10.0f, 12.0f);
    grid_.SetColumns({cppaint::TrackSize::Fixed(130.0f),
                      cppaint::TrackSize::Star(1.0f),
                      cppaint::TrackSize::Star(1.0f)});
    grid_.SetRows({cppaint::TrackSize::Auto(), cppaint::TrackSize::Auto(),
                   cppaint::TrackSize::Auto(), cppaint::TrackSize::Auto(),
                   cppaint::TrackSize::Star(1.0f), cppaint::TrackSize::Auto()});

    grid_.Add(title_, {.row = 0, .col = 0, .col_span = 3});
    grid_.Add(name_label_, {.row = 1, .col = 0, .v_align = cppaint::Alignment::kCenter});
    grid_.Add(name_input_, {.row = 1, .col = 1, .col_span = 2});
    grid_.Add(author_label_, {.row = 2, .col = 0, .v_align = cppaint::Alignment::kCenter});
    grid_.Add(author_input_, {.row = 2, .col = 1, .col_span = 2});
    grid_.Add(progress_label_, {.row = 3, .col = 0, .v_align = cppaint::Alignment::kCenter});
    grid_.Add(progress_, {.row = 3, .col = 1, .col_span = 2});
    grid_.Add(load_file_btn_, {.row = 5, .col = 0});
    grid_.Add(theme_btn_, {.row = 5, .col = 1});
    grid_.Add(painter_btn_, {.row = 5, .col = 2});

    SetRoot(&grid_);
  }

 private:
  int theme_mode_ = 0;
  bool flat_painter_ = false;

  cppaint::Grid grid_;
  cppaint::Label title_;
  cppaint::Label name_label_;
  cppaint::TextBox name_input_;
  cppaint::Label author_label_;
  cppaint::TextBox author_input_;
  cppaint::Label progress_label_;
  cppaint::ProgressBar progress_;
  cppaint::Button load_file_btn_;
  cppaint::Button theme_btn_;
  cppaint::Button painter_btn_;
};

}  // namespace

int main() {
  cppaint::Application app;
  GridStylingWindow window;
  window.Show();
  return app.Run();
}
