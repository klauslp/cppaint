#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "cppaint/core/async.hpp"
#include "cppaint/core/geometry.hpp"
#include "cppaint/core/style.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/platform/dialogs.hpp"
#include "cppaint/platform/platform_factory.hpp"
#include "cppaint/platform/platform_window.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class Window : public IWindowEventSink {
 public:
  Window();
  explicit Window(IPlatformFactory& factory);
  // Popup window constructor (unclipped WS_POPUP owned by `owner`).
  Window(IPlatformFactory& factory, Window* owner, Rect anchor_screen_dip,
         Size popup_size_dip);
  ~Window() override;

  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  void SetTitle(std::string_view title);
  void SetSize(Size size_dip);
  void SetMinSize(Size min_size_dip);
  Size GetSize() const;

  void Maximize();
  void Minimize();
  void Restore();
  bool IsMaximized() const;
  void SetAcceptFileDrop(bool accept);

  void SetTheme(Theme theme);
  const Theme& CurrentTheme() const { return theme_; }

  void SetSurfacePainter(std::shared_ptr<ISurfacePainter> painter);
  const ISurfacePainter& SurfacePainter() const { return *surface_painter_; }

  void SetRoot(Widget* root);
  Widget* Root() const { return root_; }

  void SetFocus(Widget* widget);
  Widget* FocusedWidget() const { return focused_; }
  void FocusNext(bool reverse = false);

  void Show();
  void Hide();
  void Close();

  // UI-thread timers (0% CPU idle, backed by Win32 SetTimer/WM_TIMER).
  uint32_t SetInterval(uint32_t interval_ms, std::function<void()> callback);
  uint32_t SetTimeout(uint32_t delay_ms, std::function<void()> callback);
  void ClearTimer(uint32_t timer_id);

  // Global keyboard shortcuts (accelerators), e.g. Ctrl+R, Ctrl+S.
  struct KeyChord {
    uint32_t key_code = 0;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;

    bool Matches(const KeyEvent& e) const {
      return e.key_code == key_code && e.ctrl == ctrl && e.shift == shift &&
             e.alt == alt;
    }
  };
  enum class ShortcutScope {
    kGlobal,              // Fires regardless of focused widget (e.g. Ctrl+S)
    kWhenNotEditingText,  // Skipped when focused widget WantsTextInput()
  };

  void AddShortcut(KeyChord chord, std::function<void()> action,
                   ShortcutScope scope = ShortcutScope::kGlobal);
  void ClearShortcuts();

  // Native system dialogs.
  MessageBoxResult ShowMessageBox(
      std::string_view title, std::string_view message,
      MessageBoxButtons buttons = MessageBoxButtons::kOk,
      MessageBoxIcon icon = MessageBoxIcon::kInfo);
  std::optional<std::filesystem::path> OpenFileDialog(
      std::string_view title = "Open File",
      std::span<const FileFilter> filters = {});
  std::optional<std::filesystem::path> SaveFileDialog(
      std::string_view title = "Save File",
      std::string_view default_name = "",
      std::span<const FileFilter> filters = {});
  std::optional<std::filesystem::path> SelectFolderDialog(
      std::string_view title = "Select Folder");

  // Thread-safe dispatch to UI thread; automatically dropped if this Window is
  // destroyed before execution.
  void Post(std::function<void()> task);

  // Cooperative cancellation token triggered when this Window is destroyed.
  std::stop_token StopToken() const { return stop_source_.get_token(); }

  // C++20 coroutine awaiter that switches execution back to the UI thread,
  // safely cancelling the coroutine if this Window is destroyed first.
  UiThreadAwaiter ResumeOnUiThread() {
    return UiThreadAwaiter(factory_.Dispatcher(), alive_token_);
  }

  // Runs `work(std::stop_token)` on a background thread and marshals the
  // result to `on_complete(result)` on the UI thread (dropped if Window closes).
  template <typename WorkFn, typename CompleteFn>
  void RunAsync(WorkFn&& work, CompleteFn&& on_complete) {
    using Result = std::invoke_result_t<WorkFn, std::stop_token>;
    std::stop_token token = stop_source_.get_token();
    std::weak_ptr<bool> weak_alive = alive_token_;
    IUiDispatcher* dispatcher = &factory_.Dispatcher();

    std::thread([work = std::forward<WorkFn>(work),
                 on_complete = std::forward<CompleteFn>(on_complete), token,
                 weak_alive, dispatcher]() mutable {
      if constexpr (std::is_void_v<Result>) {
        work(token);
        if (token.stop_requested()) {
          return;
        }
        dispatcher->Post(
            [weak_alive, on_complete = std::move(on_complete)]() mutable {
              auto locked = weak_alive.lock();
              if (locked && *locked) {
                on_complete();
              }
            });
      } else {
        auto result = work(token);
        if (token.stop_requested()) {
          return;
        }
        dispatcher->Post([weak_alive, on_complete = std::move(on_complete),
                          result = std::move(result)]() mutable {
          auto locked = weak_alive.lock();
          if (locked && *locked) {
            on_complete(std::move(result));
          }
        });
      }
    }).detach();
  }

  void RequestLayout();
  void RequestPaint();
  void NotifyWidgetDestroyed(Widget* widget);

  Point ClientToScreen(Point client_dip) const;
  IPlatformWindow& PlatformWindow() { return *platform_window_; }
  IPlatformFactory& PlatformFactory() { return factory_; }

  // Optional callback invoked before mouse-down dispatch (used by popups to
  // auto-dismiss when the user clicks elsewhere in the owner window).
  std::function<void()> on_before_mouse_down;
  std::function<void(const std::vector<std::filesystem::path>&)>
      on_files_dropped;
  void OnResize(Size new_size_dip) override;
  void OnPaint() override;
  void OnMouseMove(const MouseEvent& event) override;
  void OnMouseDown(const MouseEvent& event) override;
  void OnMouseUp(const MouseEvent& event) override;
  void OnMouseWheel(const MouseEvent& event) override;
  void OnMouseLeave() override;
  void OnKeyDown(const KeyEvent& event) override;
  void OnKeyUp(const KeyEvent& event) override;
  void OnTextInput(const TextInputEvent& event) override;
  void OnDpiChanged(float new_dpi_scale) override;
  void OnTimer(uint32_t timer_id) override;
  void OnFilesDropped(std::vector<std::filesystem::path> files) override;
  bool OnCloseRequested() override;
  void OnDestroyed() override;

 protected:
  struct NonRegisteringTag {};
  Window(IPlatformFactory& factory, NonRegisteringTag);

 private:
  void EnsureLayout();
  void UpdateHoveredWidget(Point window_point);
  void UpdateCursor(Point window_point);
  void ShowTooltipFor(Widget* widget, Point window_point);
  void HideTooltip();
  void SyncDarkTitleBar();
  static MouseEvent ToLocalMouseEvent(const MouseEvent& window_event,
                                      const Widget& target);

  struct TimerEntry {
    std::function<void()> callback;
    bool one_shot = false;
  };
  struct ShortcutEntry {
    KeyChord chord{};
    std::function<void()> action;
    ShortcutScope scope = ShortcutScope::kGlobal;
  };
  class TooltipContentWidget;

  IPlatformFactory& factory_;
  std::unique_ptr<IPlatformWindow> platform_window_;
  std::shared_ptr<bool> alive_token_;
  std::stop_source stop_source_;

  Theme theme_ = Theme::Dark();
  std::shared_ptr<ISurfacePainter> surface_painter_ =
      std::make_shared<DefaultSurfacePainter>();
  Widget* root_ = nullptr;
  Widget* hovered_ = nullptr;
  Widget* captured_ = nullptr;
  Widget* focused_ = nullptr;

  uint32_t next_timer_id_ = 1;
  std::unordered_map<uint32_t, TimerEntry> timers_;
  std::vector<ShortcutEntry> shortcuts_;

  uint32_t tooltip_timer_id_ = 0;
  Point last_mouse_pos_{};
  std::unique_ptr<TooltipContentWidget> tooltip_content_;
  std::unique_ptr<Window> tooltip_popup_;

  bool layout_dirty_ = true;
  bool registered_with_app_ = false;
  bool is_popup_ = false;
};

}  // namespace cppaint
