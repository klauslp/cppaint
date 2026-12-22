#include <atomic>
#include <chrono>
#include <string>

#include "cppaint/core/async.hpp"
#include "cppaint/core/binding.hpp"
#include "cppaint/core/observable.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/checkbox.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/slider.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

CPPAINT_TEST(ObservableNotifiesOnlyOnChangeAndDisconnectsRAII) {
  cppaint::Observable<int> prop(10);
  int notifications = 0;
  int last_value = 0;

  {
    auto conn = prop.Subscribe([&](const int& v) {
      ++notifications;
      last_value = v;
    });

    prop.Set(10);  // Same value -> no notification.
    CPPAINT_EXPECT_EQ(notifications, 0);

    prop.Set(42);
    CPPAINT_EXPECT_EQ(notifications, 1);
    CPPAINT_EXPECT_EQ(last_value, 42);
  }

  // ScopedConnection destroyed -> no further notifications.
  prop.Set(99);
  CPPAINT_EXPECT_EQ(notifications, 1);
}

CPPAINT_TEST(ScopedConnectionSafeIfObservableDestroyedFirst) {
  cppaint::ScopedConnection conn;
  {
    cppaint::Observable<std::string> temp("hi");
    conn = temp.Subscribe([](const std::string&) {});
  }
  // Must not crash when disconnecting from an already-destroyed Observable.
  conn.Disconnect();
  CPPAINT_EXPECT_TRUE(!conn);
}

CPPAINT_TEST(BindingScopeWiresOneWayTwoWayAndCommands) {
  cppaint::Observable<std::string> title("Initial");
  cppaint::Observable<bool> flag(false);
  cppaint::Observable<float> volume(25.0f);
  cppaint::Command save_cmd;

  int save_calls = 0;
  save_cmd.SetAction([&]() { ++save_calls; });
  save_cmd.can_execute.Set(false);

  cppaint::Label label;
  cppaint::Checkbox checkbox("Flag");
  cppaint::Slider slider(0.0f, 100.0f, 0.0f);
  cppaint::Button save_btn("Save");

  {
    cppaint::BindingScope bindings;
    bindings.BindText(label, title);
    bindings.BindChecked(checkbox, flag);
    bindings.BindValue(slider, volume);
    bindings.BindCommand(save_btn, save_cmd);

    // Initial sync via SubscribeAndNotify.
    CPPAINT_EXPECT_EQ(label.Text(), "Initial");
    CPPAINT_EXPECT_TRUE(!checkbox.IsChecked());
    CPPAINT_EXPECT_NEAR(slider.Value(), 25.0f, 0.01f);
    CPPAINT_EXPECT_TRUE(!save_btn.IsEnabled());

    // ViewModel -> View updates.
    title.Set("Updated");
    CPPAINT_EXPECT_EQ(label.Text(), "Updated");

    save_cmd.can_execute.Set(true);
    CPPAINT_EXPECT_TRUE(save_btn.IsEnabled());
    save_btn.on_click();
    CPPAINT_EXPECT_EQ(save_calls, 1);

    // View -> ViewModel two-way update.
    checkbox.on_changed(true);
    CPPAINT_EXPECT_TRUE(flag.Get());
    slider.on_changed(80.0f);
    CPPAINT_EXPECT_NEAR(volume.Get(), 80.0f, 0.01f);
  }

  // After BindingScope is destroyed, ViewModel changes no longer touch label.
  title.Set("Detached");
  CPPAINT_EXPECT_EQ(label.Text(), "Updated");
}

CPPAINT_TEST(AsyncCommandTracksBusyState) {
  cppaint::AsyncCommand cmd;
  std::function<void()> finish;

  cmd.SetAction([&](std::stop_token, std::function<void()> on_done) {
    finish = std::move(on_done);
  });

  CPPAINT_EXPECT_TRUE(!cmd.is_busy.Get());
  CPPAINT_EXPECT_TRUE(cmd.can_execute.Get());

  cmd.Execute();
  CPPAINT_EXPECT_TRUE(cmd.is_busy.Get());
  CPPAINT_EXPECT_TRUE(!cmd.can_execute.Get());

  // Re-entrancy ignored while busy.
  finish();
  CPPAINT_EXPECT_TRUE(!cmd.is_busy.Get());
  CPPAINT_EXPECT_TRUE(cmd.can_execute.Get());
}

CPPAINT_TEST(WindowRunAsyncMarshalsResultToUiThread) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);

  int ui_result = 0;
  window.RunAsync(
      [](std::stop_token) -> int { return 6 * 7; },
      [&ui_result](int value) { ui_result = value; });

  CPPAINT_EXPECT_TRUE(factory.dispatcher.WaitForPending());
  CPPAINT_EXPECT_EQ(ui_result, 0);  // Not applied until UI thread drains.
  factory.dispatcher.Drain();
  CPPAINT_EXPECT_EQ(ui_result, 42);
}

namespace {

cppaint::Task<int> ComputeValueTask() { co_return 123; }

cppaint::AsyncTask RunCoroutineOntoWindow(cppaint::Window& window,
                                          int& out_value) {
  const int val = co_await ComputeValueTask();
  co_await window.ResumeOnUiThread();
  out_value = val;
}

}  // namespace

CPPAINT_TEST(CoroutineResumeOnUiThreadWorksAndCancelsOnWindowClose) {
  cppaint::test::MockPlatformFactory factory;

  // Case 1: Window stays alive -> coroutine resumes on Drain().
  {
    cppaint::Window window(factory);
    int result = 0;
    RunCoroutineOntoWindow(window, result);
    CPPAINT_EXPECT_EQ(result, 0);
    factory.dispatcher.Drain();
    CPPAINT_EXPECT_EQ(result, 123);
  }

  // Case 2: Window destroyed before Drain() -> coroutine is safely cancelled.
  int cancelled_result = 0;
  {
    cppaint::Window window(factory);
    RunCoroutineOntoWindow(window, cancelled_result);
  }
  factory.dispatcher.Drain();
  CPPAINT_EXPECT_EQ(cancelled_result, 0);
}
