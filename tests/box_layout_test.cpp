#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/label.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

CPPAINT_TEST(VBoxDistributesFlexAndSpacing) {
  cppaint::Theme theme = cppaint::Theme::Dark();
  cppaint::test::MockTextMeasurer measurer;
  cppaint::MeasureContext ctx(theme, measurer);

  cppaint::VBox vbox;
  vbox.SetPadding({10.0f, 10.0f, 10.0f, 10.0f});
  vbox.SetSpacing(10.0f);

  cppaint::Label header("Header");     // preferred height = 20
  cppaint::Label body("Body");         // flex = 1
  cppaint::Button footer("OK");        // preferred height = 20 + 2*6 = 32

  vbox.Add(header);
  vbox.Add(body, {.flex = 1.0f});
  vbox.Add(footer);

  // Available height = 200 -> inner height = 180.
  // Fixed = 20 + 32 = 52, spacing = 20 -> remaining for body = 108.
  vbox.Measure(ctx, {300.0f, 200.0f});
  vbox.Arrange({0.0f, 0.0f, 300.0f, 200.0f});

  CPPAINT_EXPECT_NEAR(header.Bounds().y, 10.0f, 0.01f);
  CPPAINT_EXPECT_NEAR(header.Bounds().height, 20.0f, 0.01f);
  CPPAINT_EXPECT_NEAR(body.Bounds().y, 40.0f, 0.01f);
  CPPAINT_EXPECT_NEAR(body.Bounds().height, 108.0f, 0.01f);
  CPPAINT_EXPECT_NEAR(footer.Bounds().y, 158.0f, 0.01f);
  CPPAINT_EXPECT_NEAR(footer.Bounds().height, 32.0f, 0.01f);
}

CPPAINT_TEST(HBoxHeightForWidthWrapsLabel) {
  cppaint::Theme theme = cppaint::Theme::Dark();
  cppaint::test::MockTextMeasurer measurer;
  cppaint::MeasureContext ctx(theme, measurer);

  cppaint::HBox hbox;
  // 20 chars * 8 DIPs = 160 DIPs raw width.
  // Assigned flex width = 80 DIPs -> wraps to 2 lines -> height = 40 DIPs.
  cppaint::Label wrapping_label("12345678901234567890");
  cppaint::Label fixed_label("12345");  // 40 DIPs wide, 20 DIPs tall

  hbox.Add(fixed_label);
  hbox.Add(wrapping_label, {.flex = 1.0f});

  const cppaint::SizeMetrics metrics = hbox.Measure(ctx, {120.0f, 200.0f});
  CPPAINT_EXPECT_NEAR(metrics.preferred.height, 40.0f, 0.01f);
}

CPPAINT_TEST(MeasureCachePreventsRedundantCalls) {
  cppaint::Theme theme = cppaint::Theme::Dark();
  cppaint::test::MockTextMeasurer measurer;
  cppaint::MeasureContext ctx(theme, measurer);

  cppaint::Label label("Cached text");
  label.Measure(ctx, {200.0f, 100.0f});
  const int calls_after_first = measurer.measure_calls;

  label.Measure(ctx, {200.0f, 100.0f});
  CPPAINT_EXPECT_EQ(measurer.measure_calls, calls_after_first);

  label.SetText("Changed text");
  label.Measure(ctx, {200.0f, 100.0f});
  CPPAINT_EXPECT_TRUE(measurer.measure_calls > calls_after_first);
}
