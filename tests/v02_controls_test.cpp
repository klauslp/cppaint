#include <deque>
#include <string>

#include "cppaint/core/events.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/layout/scroll_view.hpp"
#include "cppaint/layout/splitter.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/checkbox.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/slider.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

CPPAINT_TEST(TabNavigationCyclesFocusableWidgetsAndSkipsDisabled) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 200.0f});

  cppaint::VBox root;
  cppaint::Label non_focusable("Title");
  cppaint::Button btn("Action");
  cppaint::Checkbox disabled_cb("Disabled");
  disabled_cb.SetEnabled(false);
  cppaint::Slider slider(0.0f, 100.0f, 25.0f);

  root.Add(non_focusable);
  root.Add(btn);
  root.Add(disabled_cb);
  root.Add(slider);
  window.SetRoot(&root);

  CPPAINT_EXPECT_EQ(window.FocusedWidget(), nullptr);

  window.OnKeyDown({.key_code = cppaint::key_code::kTab});
  CPPAINT_EXPECT_EQ(window.FocusedWidget(), &btn);
  CPPAINT_EXPECT_TRUE(btn.State().focused);

  window.OnKeyDown({.key_code = cppaint::key_code::kTab});
  CPPAINT_EXPECT_EQ(window.FocusedWidget(), &slider);
  CPPAINT_EXPECT_TRUE(!btn.State().focused);
  CPPAINT_EXPECT_TRUE(slider.State().focused);

  // Wraps back to btn.
  window.OnKeyDown({.key_code = cppaint::key_code::kTab});
  CPPAINT_EXPECT_EQ(window.FocusedWidget(), &btn);

  // Shift+Tab goes backward to slider.
  window.OnKeyDown({.key_code = cppaint::key_code::kTab, .shift = true});
  CPPAINT_EXPECT_EQ(window.FocusedWidget(), &slider);
}

CPPAINT_TEST(CheckboxTogglesViaMouseAndKeyboard) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({240.0f, 80.0f});

  cppaint::VBox root;
  cppaint::Checkbox cb("Enable feature");
  int changes = 0;
  bool last_state = false;
  cb.on_changed = [&](bool checked) {
    ++changes;
    last_state = checked;
  };

  root.Add(cb);
  window.SetRoot(&root);
  window.OnPaint();

  const cppaint::Point hit{10.0f, 10.0f};
  window.OnMouseDown({.position = hit, .button = cppaint::MouseButton::kLeft});
  window.OnMouseUp({.position = hit, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_TRUE(cb.IsChecked());
  CPPAINT_EXPECT_EQ(changes, 1);
  CPPAINT_EXPECT_TRUE(last_state);

  // Space toggles while focused.
  window.OnKeyDown({.key_code = cppaint::key_code::kSpace});
  CPPAINT_EXPECT_TRUE(!cb.IsChecked());
  CPPAINT_EXPECT_EQ(changes, 2);
  CPPAINT_EXPECT_TRUE(!last_state);
}

CPPAINT_TEST(SliderUpdatesViaDragAndKeyboard) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({216.0f, 60.0f});

  cppaint::VBox root;
  cppaint::Slider slider(0.0f, 100.0f, 0.0f);
  slider.SetStep(10.0f);

  float last_val = -1.0f;
  slider.on_changed = [&](float v) { last_val = v; };

  root.Add(slider);
  window.SetRoot(&root);
  window.OnPaint();

  // Usable track width is 216 - 16 = 200. Halfway is x = 8 + 100 = 108 -> 50.
  window.OnMouseDown(
      {.position = {108.0f, 12.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_NEAR(slider.Value(), 50.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(last_val, 50.0f, 0.1f);

  window.OnMouseUp(
      {.position = {108.0f, 12.0f}, .button = cppaint::MouseButton::kLeft});

  window.OnKeyDown({.key_code = cppaint::key_code::kRight});
  CPPAINT_EXPECT_NEAR(slider.Value(), 60.0f, 0.1f);

  window.OnKeyDown({.key_code = cppaint::key_code::kHome});
  CPPAINT_EXPECT_NEAR(slider.Value(), 0.0f, 0.1f);

  window.OnKeyDown({.key_code = cppaint::key_code::kEnd});
  CPPAINT_EXPECT_NEAR(slider.Value(), 100.0f, 0.1f);
}

CPPAINT_TEST(ScrollViewScrollsWithWheelAndAdjustsHitTesting) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({200.0f, 100.0f});

  cppaint::ScrollView scroll;
  cppaint::VBox list;
  std::deque<cppaint::Button> buttons;
  int clicked_index = -1;
  for (int i = 0; i < 10; ++i) {
    auto& b = buttons.emplace_back("Item " + std::to_string(i));
    b.on_click = [&, i]() { clicked_index = i; };
    list.Add(b);
  }

  scroll.SetContent(list);
  window.SetRoot(&scroll);
  window.OnPaint();

  // 10 buttons * 32 DIPs = 320 DIPs tall in a 100 DIP viewport -> MaxScrollY = 220.
  CPPAINT_EXPECT_NEAR(scroll.MaxScrollY(), 220.0f, 0.1f);

  // Scroll down 2 wheel notches (72 DIPs).
  window.OnMouseWheel({.position = {50.0f, 50.0f}, .wheel_delta = -2.0f});
  CPPAINT_EXPECT_NEAR(scroll.ScrollY(), 72.0f, 0.1f);

  // At y = 10 in viewport, content y = 82 -> button index 2 (64..96).
  const cppaint::Point click_pt{40.0f, 10.0f};
  window.OnMouseDown(
      {.position = click_pt, .button = cppaint::MouseButton::kLeft});
  window.OnMouseUp(
      {.position = click_pt, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_EQ(clicked_index, 2);
}

CPPAINT_TEST(SplitterDragsToResizePanes) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({306.0f, 200.0f});

  cppaint::Splitter splitter(cppaint::SplitOrientation::kHorizontal);
  cppaint::VBox left_pane;
  cppaint::VBox right_pane;
  splitter.SetPanes(left_pane, right_pane);

  window.SetRoot(&splitter);
  window.OnPaint();

  // Initial 50/50 split of 300 usable DIPs -> left = 150, handle = [150..156].
  CPPAINT_EXPECT_NEAR(left_pane.Bounds().width, 150.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(right_pane.Bounds().width, 150.0f, 0.1f);

  // Hovering over the handle switches cursor to horizontal resize; moving off restores arrow.
  window.OnMouseMove({.position = {153.0f, 100.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->last_cursor,
                    cppaint::CursorType::kSizeHorizontal);
  window.OnMouseMove({.position = {50.0f, 100.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->last_cursor,
                    cppaint::CursorType::kArrow);

  // Drag handle from x=153 to x=93 -> left ~ 90, right ~ 210.
  window.OnMouseDown(
      {.position = {153.0f, 100.0f}, .button = cppaint::MouseButton::kLeft});
  window.OnMouseMove({.position = {93.0f, 100.0f}});
  window.OnMouseUp(
      {.position = {93.0f, 100.0f}, .button = cppaint::MouseButton::kLeft});

  CPPAINT_EXPECT_NEAR(left_pane.Bounds().width, 90.0f, 1.0f);
  CPPAINT_EXPECT_NEAR(right_pane.Bounds().width, 210.0f, 1.0f);
}
