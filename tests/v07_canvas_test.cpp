#include <array>

#include "cppaint/widgets/canvas.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

CPPAINT_TEST(CanvasInvokesPaintCallbackAnd2DPrimitives) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({320.0f, 240.0f});

  cppaint::Canvas canvas({320.0f, 240.0f});
  int paint_calls = 0;
  cppaint::Rect painted_bounds{};

  canvas.on_paint = [&](cppaint::IRenderContext& ctx, cppaint::Rect bounds) {
    ++paint_calls;
    painted_bounds = bounds;
    ctx.FillEllipse({160.0f, 120.0f}, 50.0f, 50.0f, ctx.CurrentTheme().accent);
    ctx.StrokeEllipse({160.0f, 120.0f}, 50.0f, 50.0f,
                      ctx.CurrentTheme().border, 2.0f);
    const std::array<cppaint::Point, 3> poly{
        {{10.0f, 10.0f}, {50.0f, 30.0f}, {90.0f, 10.0f}}};
    ctx.DrawPolyline(poly, ctx.CurrentTheme().text_primary, 1.5f);
  };

  window.SetRoot(&canvas);
  window.OnPaint();

  CPPAINT_EXPECT_EQ(paint_calls, 1);
  CPPAINT_EXPECT_NEAR(painted_bounds.width, 320.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(painted_bounds.height, 240.0f, 0.1f);
  CPPAINT_EXPECT_EQ(factory.last_created->render_context.draw_calls, 3);
}

CPPAINT_TEST(CanvasRoutesMouseCallbacksInLocalCoordinates) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({200.0f, 200.0f});

  cppaint::Canvas canvas;
  cppaint::Point down_pt{};
  canvas.on_mouse_down = [&](const cppaint::MouseEvent& ev) {
    down_pt = ev.position;
    return cppaint::EventResult::kHandled;
  };

  window.SetRoot(&canvas);
  window.OnPaint();
  window.OnMouseDown(
      {.position = {45.0f, 65.0f}, .button = cppaint::MouseButton::kLeft});

  CPPAINT_EXPECT_NEAR(down_pt.x, 45.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(down_pt.y, 65.0f, 0.1f);
}
