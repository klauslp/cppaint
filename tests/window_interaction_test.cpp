#include <memory>

#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

CPPAINT_TEST(ButtonClickFiresOnlyWhenReleasedInside) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({200.0f, 100.0f});

  cppaint::VBox root;
  cppaint::Button btn("Click");
  int clicks = 0;
  btn.on_click = [&clicks]() { ++clicks; };

  root.Add(btn);
  window.SetRoot(&root);
  window.OnPaint();  // Triggers layout & paint

  const cppaint::Point inside{btn.Bounds().x + 5.0f, btn.Bounds().y + 5.0f};
  const cppaint::Point outside{190.0f, 90.0f};

  // Click inside -> fires on_click.
  window.OnMouseDown({.position = inside, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_TRUE(btn.State().pressed);
  CPPAINT_EXPECT_TRUE(factory.last_created->captured);

  window.OnMouseUp({.position = inside, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_TRUE(!btn.State().pressed);
  CPPAINT_EXPECT_TRUE(!factory.last_created->captured);
  CPPAINT_EXPECT_EQ(clicks, 1);

  // Press inside, release outside -> does NOT fire on_click.
  window.OnMouseDown({.position = inside, .button = cppaint::MouseButton::kLeft});
  window.OnMouseUp({.position = outside, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_EQ(clicks, 1);
}

CPPAINT_TEST(WindowPostDropsTaskIfWindowDestroyed) {
  cppaint::test::MockPlatformFactory factory;
  int executed = 0;

  {
    cppaint::Window window(factory);
    window.Post([&executed]() { ++executed; });
    CPPAINT_EXPECT_EQ(factory.dispatcher.PendingCount(), 1u);
    factory.dispatcher.Drain();
    CPPAINT_EXPECT_EQ(executed, 1);

    // Queue another task, then destroy window before Drain().
    window.Post([&executed]() { ++executed; });
  }

  factory.dispatcher.Drain();
  CPPAINT_EXPECT_EQ(executed, 1);  // Dropped safely after ~Window()
}

CPPAINT_TEST(WindowRenderTargetLostTriggersRepaint) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  const int initial_invalidates = factory.last_created->invalidate_calls;

  factory.last_created->render_context.end_draw_result = false;
  window.OnPaint();

  CPPAINT_EXPECT_TRUE(factory.last_created->invalidate_calls >
                      initial_invalidates);
}
