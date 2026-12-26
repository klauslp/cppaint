#include <memory>

#include "cppaint/core/style.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/layout/grid_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/combo_box.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/progress_bar.hpp"
#include "cppaint/widgets/slider.hpp"
#include "cppaint/widgets/tab_bar.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/toggle_button.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

CPPAINT_TEST(GridResolvesFixedAutoStarAndSpans) {
  cppaint::Theme theme = cppaint::Theme::Dark();
  cppaint::test::MockTextMeasurer measurer;
  cppaint::MeasureContext ctx(theme, measurer);

  cppaint::Grid grid;
  grid.SetPadding({10.0f, 10.0f, 10.0f, 10.0f});
  grid.SetSpacing(10.0f, 10.0f);
  grid.SetColumns({cppaint::TrackSize::Fixed(80.0f),
                   cppaint::TrackSize::Star(1.0f),
                   cppaint::TrackSize::Star(2.0f)});
  grid.SetRows({cppaint::TrackSize::Auto(), cppaint::TrackSize::Star(1.0f)});

  cppaint::Label r0c0("Label");  // height 20
  cppaint::Label r0c1_span("Wide");
  cppaint::Button r1c0("A");
  cppaint::Button r1c1("B");
  cppaint::Button r1c2("C");

  grid.Add(r0c0, {.row = 0, .col = 0});
  grid.Add(r0c1_span, {.row = 0, .col = 1, .col_span = 2});
  grid.Add(r1c0, {.row = 1, .col = 0});
  grid.Add(r1c1, {.row = 1, .col = 1});
  grid.Add(r1c2, {.row = 1, .col = 2});

  // Total width = 420 -> inner = 400 -> spacing = 20 -> remaining after 80 = 300.
  // Star(1) = 100, Star(2) = 200.
  grid.Measure(ctx, {420.0f, 200.0f});
  grid.Arrange({0.0f, 0.0f, 420.0f, 200.0f});

  CPPAINT_EXPECT_NEAR(r1c0.Bounds().x, 10.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(r1c0.Bounds().width, 80.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(r1c1.Bounds().x, 100.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(r1c1.Bounds().width, 100.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(r1c2.Bounds().x, 210.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(r1c2.Bounds().width, 200.0f, 0.1f);

  // Spanning col 1..2 -> width = 100 + 10 + 200 = 310.
  CPPAINT_EXPECT_NEAR(r0c1_span.Bounds().x, 100.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(r0c1_span.Bounds().width, 310.0f, 0.1f);
}

CPPAINT_TEST(ThemeLoadFromStringParsesColorsFloatsAndStrings) {
  constexpr const char* kThemeToml = R"(
    # Custom Nord-inspired theme
    bg_window = #2E3440
    accent = "#88C0D0"
    corner_radius = 10.5
    font_size = 16
    font_family = "Cascadia Code"
    surface_gloss = 0.14
    surface_gradient = 0.12
    shadow_alpha = 0.30
    shadow_offset_y = 3.0
    border_width = 1.5
  )";

  const cppaint::Theme theme = cppaint::Theme::LoadFromString(kThemeToml);
  CPPAINT_EXPECT_EQ(theme.bg_window, cppaint::Color::FromRgba8(0x2E, 0x34, 0x40));
  CPPAINT_EXPECT_EQ(theme.accent, cppaint::Color::FromRgba8(0x88, 0xC0, 0xD0));
  CPPAINT_EXPECT_NEAR(theme.corner_radius, 10.5f, 0.01f);
  CPPAINT_EXPECT_NEAR(theme.font_size, 16.0f, 0.01f);
  CPPAINT_EXPECT_EQ(theme.font_family, "Cascadia Code");
  CPPAINT_EXPECT_NEAR(theme.surface.gloss_alpha, 0.14f, 0.001f);
  CPPAINT_EXPECT_NEAR(theme.surface.gradient_strength, 0.12f, 0.001f);
  CPPAINT_EXPECT_NEAR(theme.surface.shadow_alpha, 0.30f, 0.001f);
  CPPAINT_EXPECT_NEAR(theme.surface.shadow_offset_y, 3.0f, 0.01f);
  CPPAINT_EXPECT_NEAR(theme.surface.border_width, 1.5f, 0.01f);
}

CPPAINT_TEST(CustomSurfacePainterAndGradientTokensWorkAcrossWidgets) {
  struct CountingSurfacePainter : public cppaint::ISurfacePainter {
    mutable int control_paints = 0;
    mutable int card_paints = 0;
    mutable int bar_fill_paints = 0;
    mutable float first_override_radius = -1.0f;

    void PaintControl(cppaint::IRenderContext& /*ctx*/, cppaint::Rect /*local*/,
                      const cppaint::WidgetState& /*state*/,
                      const cppaint::StyleOverride& style,
                      cppaint::ControlVariant /*variant*/) const override {
      ++control_paints;
      if (first_override_radius < 0.0f && style.corner_radius.has_value()) {
        first_override_radius = *style.corner_radius;
      }
    }

    void PaintCard(cppaint::IRenderContext& /*ctx*/, cppaint::Rect /*local*/,
                   const cppaint::StyleOverride& /*style*/) const override {
      ++card_paints;
    }

    void PaintBarFill(cppaint::IRenderContext& /*ctx*/, cppaint::Rect /*local*/,
                      cppaint::Color /*base_color*/,
                      float /*radius*/) const override {
      ++bar_fill_paints;
    }
  };

  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({320.0f, 400.0f});

  auto painter = std::make_shared<CountingSurfacePainter>();
  window.SetSurfacePainter(painter);

  cppaint::VBox root;
  cppaint::Button btn("Styled");
  btn.SetStyleOverride({.corner_radius = 14.0f});
  cppaint::ComboBox combo;
  combo.SetItems({"A", "B"});
  cppaint::TextBox box("Hello");
  cppaint::ProgressBar bar(0.5f);
  cppaint::Slider slider(0.0f, 100.0f, 50.0f);
  cppaint::ToggleButton toggle("Snap");
  cppaint::TabBar tabs;
  tabs.AddTab("Edit");
  cppaint::Label card("KPI");
  card.SetStyleOverride({.background = cppaint::Color::FromRgba8(40, 44, 52)});

  root.Add(btn);
  root.Add(combo);
  root.Add(box);
  root.Add(bar);
  root.Add(slider);
  root.Add(toggle);
  root.Add(tabs);
  root.Add(card);
  window.SetRoot(&root);
  window.OnPaint();

  CPPAINT_EXPECT_TRUE(painter->control_paints >= 6);
  CPPAINT_EXPECT_EQ(painter->card_paints, 1);
  CPPAINT_EXPECT_EQ(painter->bar_fill_paints, 2);
  CPPAINT_EXPECT_NEAR(painter->first_override_radius, 14.0f, 0.01f);

  // Verify DefaultSurfacePainter: flat theme uses 0 gradients; glossy/gradient
  // theme invokes FillRoundedRectGradient.
  window.SetSurfacePainter(std::make_shared<cppaint::DefaultSurfacePainter>());
  auto& ctx = factory.last_created->render_context;
  ctx.gradient_calls = 0;
  window.OnPaint();
  CPPAINT_EXPECT_EQ(ctx.gradient_calls, 0);

  cppaint::Theme glossy = cppaint::Theme::Dark();
  glossy.surface.gradient_strength = 0.15f;
  glossy.surface.gloss_alpha = 0.12f;
  glossy.surface.shadow_alpha = 0.25f;
  window.SetTheme(glossy);
  ctx.gradient_calls = 0;
  window.OnPaint();
  CPPAINT_EXPECT_TRUE(ctx.gradient_calls > 0);

  // Label with background override adds card padding in MeasureCore.
  cppaint::test::MockTextMeasurer measurer;
  cppaint::MeasureContext mctx(glossy, measurer);
  cppaint::Label plain("KPI");
  CPPAINT_EXPECT_TRUE(card.Measure(mctx, {200.0f, 100.0f}).preferred.height >
                      plain.Measure(mctx, {200.0f, 100.0f}).preferred.height);
}
