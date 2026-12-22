// cppaint v0.6 Example — Grid Layout, StyleOverride, IStylePainter & Themes
//
// Demonstrates:
// - Grid layout with Fixed, Auto, and Star tracks + col_span
// - Per-widget StyleOverride (accent primary button, custom corner radius)
// - Pluggable IStylePainter (switch between Modern Rounded and Flat Sharp)
// - External TOML-style theme loading via Theme::LoadFromString

#include <array>
#include <memory>
#include <string>

#include "cppaint/core/application.hpp"
#include "cppaint/core/style.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/grid_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

// Example custom IStylePainter: crisp zero-radius flat style with thick accent.
class FlatSharpPainter : public cppaint::DefaultStylePainter {
 public:
  void PaintButton(cppaint::IRenderContext& ctx, cppaint::Rect local,
                   std::string_view text, const cppaint::WidgetState& state,
                   const cppaint::StyleOverride& style) const override {
    cppaint::StyleOverride flat_style = style;
    flat_style.corner_radius = 0.0f;
    DefaultStylePainter::PaintButton(ctx, local, text, state, flat_style);
    if (state.hovered || state.focused) {
      ctx.FillRect({local.x, local.Bottom() - 2.5f, local.width, 2.5f},
                   ctx.CurrentTheme().accent);
    }
  }
};

constexpr const char* kNordThemeToml = R"(
  # Nord-inspired external theme
  bg_window     = #2E3440
  bg_control    = #3B4252
  bg_hover      = #434C5E
  bg_pressed    = #242933
  border        = #4C566A
  accent        = #88C0D0
  text_primary  = #ECEFF4
  text_disabled = #7B88A1
  corner_radius = 8.0
)";

class GridStylingWindow : public cppaint::Window {
 public:
  GridStylingWindow() {
    SetTitle("cppaint — v0.6 Grid & Styling");
    SetSize({500.0f, 260.0f});
    SetTheme(cppaint::Theme::Dark());

    title_.SetText("Grid Form + Pluggable Styling");
    title_.SetStyleOverride({.font_size = 18.0f});

    name_label_.SetText("Project:");
    name_input_.SetPlaceholder("cppaint");
    author_label_.SetText("Author:");
    author_input_.SetPlaceholder("Your name");

    nord_btn_.SetText("Load Nord Theme");
    nord_btn_.SetStyleOverride({
        .background = cppaint::Color::FromRgba8(46, 125, 210),
        .foreground = cppaint::Color::FromRgba8(255, 255, 255),
        .border = cppaint::Color::FromRgba8(90, 165, 245),
    });
    nord_btn_.on_click = [this]() {
      if (using_nord_) {
        SetTheme(cppaint::Theme::Dark());
        nord_btn_.SetText("Load Nord Theme");
      } else {
        SetTheme(cppaint::Theme::LoadFromString(kNordThemeToml));
        nord_btn_.SetText("Restore Dark Theme");
      }
      using_nord_ = !using_nord_;
    };

    painter_btn_.SetText("Switch to Flat Painter");
    painter_btn_.SetTooltip("Swap the window's IStylePainter at runtime");
    painter_btn_.on_click = [this]() {
      if (flat_painter_) {
        SetStylePainter(std::make_shared<cppaint::DefaultStylePainter>());
        painter_btn_.SetText("Switch to Flat Painter");
      } else {
        SetStylePainter(std::make_shared<FlatSharpPainter>());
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
                   cppaint::TrackSize::Auto(), cppaint::TrackSize::Star(1.0f),
                   cppaint::TrackSize::Auto()});

    grid_.Add(title_, {.row = 0, .col = 0, .col_span = 3});
    grid_.Add(name_label_, {.row = 1, .col = 0, .v_align = cppaint::Alignment::kCenter});
    grid_.Add(name_input_, {.row = 1, .col = 1, .col_span = 2});
    grid_.Add(author_label_, {.row = 2, .col = 0, .v_align = cppaint::Alignment::kCenter});
    grid_.Add(author_input_, {.row = 2, .col = 1, .col_span = 2});
    grid_.Add(load_file_btn_, {.row = 4, .col = 0});
    grid_.Add(nord_btn_, {.row = 4, .col = 1});
    grid_.Add(painter_btn_, {.row = 4, .col = 2});

    SetRoot(&grid_);
  }

 private:
  bool using_nord_ = false;
  bool flat_painter_ = false;

  cppaint::Grid grid_;
  cppaint::Label title_;
  cppaint::Label name_label_;
  cppaint::TextBox name_input_;
  cppaint::Label author_label_;
  cppaint::TextBox author_input_;
  cppaint::Button load_file_btn_;
  cppaint::Button nord_btn_;
  cppaint::Button painter_btn_;
};

}  // namespace

int main() {
  cppaint::Application app;
  GridStylingWindow window;
  window.Show();
  return app.Run();
}
