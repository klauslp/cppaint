#include <memory>

#include "cppaint/core/style.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/grid_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/label.hpp"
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
  )";

  const cppaint::Theme theme = cppaint::Theme::LoadFromString(kThemeToml);
  CPPAINT_EXPECT_EQ(theme.bg_window, cppaint::Color::FromRgba8(0x2E, 0x34, 0x40));
  CPPAINT_EXPECT_EQ(theme.accent, cppaint::Color::FromRgba8(0x88, 0xC0, 0xD0));
  CPPAINT_EXPECT_NEAR(theme.corner_radius, 10.5f, 0.01f);
  CPPAINT_EXPECT_NEAR(theme.font_size, 16.0f, 0.01f);
  CPPAINT_EXPECT_EQ(theme.font_family, "Cascadia Code");
}

CPPAINT_TEST(CustomStylePainterReceivesButtonAndStyleOverride) {
  struct CountingPainter : public cppaint::IStylePainter {
    mutable int button_paints = 0;
    mutable float last_radius = -1.0f;

    void PaintButton(cppaint::IRenderContext& /*ctx*/, cppaint::Rect /*local*/,
                     std::string_view /*text*/,
                     const cppaint::WidgetState& /*state*/,
                     const cppaint::StyleOverride& style) const override {
      ++button_paints;
      if (style.corner_radius.has_value()) {
        last_radius = *style.corner_radius;
      }
    }

    void PaintLabel(cppaint::IRenderContext& /*ctx*/, cppaint::Rect /*local*/,
                    std::string_view /*text*/, cppaint::TextAlignment /*align*/,
                    const cppaint::WidgetState& /*state*/,
                    const cppaint::StyleOverride& /*style*/) const override {}
  };

  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({200.0f, 100.0f});

  auto painter = std::make_shared<CountingPainter>();
  window.SetStylePainter(painter);

  cppaint::Button btn("Styled");
  btn.SetStyleOverride({.corner_radius = 14.0f});
  window.SetRoot(&btn);
  window.OnPaint();

  CPPAINT_EXPECT_EQ(painter->button_paints, 1);
  CPPAINT_EXPECT_NEAR(painter->last_radius, 14.0f, 0.01f);
}
