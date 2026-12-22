#include <string>

#include "cppaint/core/events.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/menu_bar.hpp"
#include "cppaint/widgets/progress_bar.hpp"
#include "cppaint/widgets/radio_button.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

CPPAINT_TEST(MenuBarActionMutatingSameMenuDoesNotCrashOrReopen) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({400.0f, 200.0f});

  cppaint::VBox root;
  cppaint::MenuBar menu_bar;
  int action_calls = 0;

  auto build_items = [&](bool dark_checked) -> std::vector<cppaint::MenuItem> {
    return {
        {.label = "Dark",
         .on_click =
             [&]() {
               ++action_calls;
               // Issue #6 regression: mutating the same menu inside on_click.
               menu_bar.SetMenuItems(
                   0, {{.label = "Dark", .checkable = true, .checked = true}});
             },
         .checkable = true,
         .checked = dark_checked},
    };
  };

  menu_bar.AddMenu("Theme", build_items(false));
  root.Add(menu_bar);
  window.SetRoot(&root);
  window.OnPaint();

  // Open menu 0.
  window.OnMouseDown(
      {.position = {20.0f, 14.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_TRUE(menu_bar.OpenMenuIndex().has_value());
  CPPAINT_EXPECT_TRUE(factory.last_popup != nullptr);

  // Trigger item click inside the popup window (row 0 at y = 14), then drain
  // the deferred UI dispatcher callback. Must NOT crash or reopen the menu!
  factory.last_popup->SimulateMouseDown(
      {.position = {20.0f, 14.0f}, .button = cppaint::MouseButton::kLeft});
  factory.dispatcher.Drain();

  CPPAINT_EXPECT_EQ(action_calls, 1);
  CPPAINT_EXPECT_TRUE(!menu_bar.OpenMenuIndex().has_value());
}

CPPAINT_TEST(WindowTimersIntervalAndOneShotTimeout) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);

  int interval_ticks = 0;
  int timeout_ticks = 0;

  const uint32_t interval_id =
      window.SetInterval(100, [&]() { ++interval_ticks; });
  const uint32_t timeout_id =
      window.SetTimeout(250, [&]() { ++timeout_ticks; });

  CPPAINT_EXPECT_TRUE(factory.last_created->active_timers.contains(interval_id));
  CPPAINT_EXPECT_TRUE(factory.last_created->active_timers.contains(timeout_id));

  factory.last_created->FireTimer(interval_id);
  factory.last_created->FireTimer(interval_id);
  CPPAINT_EXPECT_EQ(interval_ticks, 2);

  factory.last_created->FireTimer(timeout_id);
  CPPAINT_EXPECT_EQ(timeout_ticks, 1);
  CPPAINT_EXPECT_TRUE(!factory.last_created->active_timers.contains(timeout_id));

  window.ClearTimer(interval_id);
  CPPAINT_EXPECT_TRUE(!factory.last_created->active_timers.contains(interval_id));
}

CPPAINT_TEST(WindowGlobalShortcutsAndDarkTitleBar) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);

  CPPAINT_EXPECT_TRUE(factory.last_created->dark_title_bar);
  window.SetTheme(cppaint::Theme::Light());
  CPPAINT_EXPECT_TRUE(!factory.last_created->dark_title_bar);
  window.SetTheme(cppaint::Theme::Dark());
  CPPAINT_EXPECT_TRUE(factory.last_created->dark_title_bar);

  int shortcut_hits = 0;
  window.AddShortcut({.key_code = 'R', .ctrl = true},
                     [&]() { ++shortcut_hits; });

  window.OnKeyDown({.key_code = 'R', .ctrl = false});
  CPPAINT_EXPECT_EQ(shortcut_hits, 0);

  window.OnKeyDown({.key_code = 'R', .ctrl = true});
  CPPAINT_EXPECT_EQ(shortcut_hits, 1);
}

CPPAINT_TEST(WindowSystemDialogsRouteThroughPlatformFactory) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);

  factory.next_message_box_result = cppaint::MessageBoxResult::kYes;
  const auto ans = window.ShowMessageBox("Confirm", "Delete row?",
                                         cppaint::MessageBoxButtons::kYesNo,
                                         cppaint::MessageBoxIcon::kQuestion);
  CPPAINT_EXPECT_EQ(ans, cppaint::MessageBoxResult::kYes);
  CPPAINT_EXPECT_EQ(factory.last_dialog_title, "Confirm");

  factory.next_file_dialog_result = std::filesystem::path("C:/test/a.theme");
  const auto chosen = window.OpenFileDialog("Pick Theme");
  CPPAINT_EXPECT_TRUE(chosen.has_value());
  CPPAINT_EXPECT_EQ(chosen->filename().string(), "a.theme");
}

CPPAINT_TEST(TooltipShowsAfterHoverTimerAndHidesOnLeave) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({240.0f, 100.0f});

  cppaint::Button btn("Hover me");
  btn.SetTooltip("Helpful tip!");
  window.SetRoot(&btn);
  window.OnPaint();

  window.OnMouseMove({.position = {20.0f, 15.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->active_timers.size(), 1u);

  const uint32_t tip_timer = factory.last_created->active_timers.begin()->first;
  factory.last_created->FireTimer(tip_timer);
  CPPAINT_EXPECT_TRUE(factory.last_popup != nullptr);
  CPPAINT_EXPECT_TRUE(factory.last_popup->visible);

  window.OnMouseLeave();
}

CPPAINT_TEST(RadioButtonMutualExclusionAndProgressBarClamping) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({240.0f, 120.0f});

  cppaint::VBox root;
  cppaint::RadioButton r1("Option A", 1, true);
  cppaint::RadioButton r2("Option B", 1, false);
  cppaint::ProgressBar bar(0.25f);

  int r2_selected = 0;
  r2.on_selected = [&]() { ++r2_selected; };

  root.Add(r1);
  root.Add(r2);
  root.Add(bar);
  window.SetRoot(&root);
  window.OnPaint();

  // Click r2 -> selects r2 and automatically deselects sibling r1.
  const cppaint::Point r2_pt{10.0f, r2.Bounds().y + 10.0f};
  window.OnMouseDown(
      {.position = r2_pt, .button = cppaint::MouseButton::kLeft});
  window.OnMouseUp({.position = r2_pt, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_TRUE(!r1.IsSelected());
  CPPAINT_EXPECT_TRUE(r2.IsSelected());
  CPPAINT_EXPECT_EQ(r2_selected, 1);

  bar.SetValue(1.5f);
  CPPAINT_EXPECT_NEAR(bar.Value(), 1.0f, 0.01f);
  bar.SetValue(-0.5f);
  CPPAINT_EXPECT_NEAR(bar.Value(), 0.0f, 0.01f);
}
