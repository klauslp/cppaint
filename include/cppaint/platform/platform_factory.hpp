#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "cppaint/core/geometry.hpp"
#include "cppaint/platform/dialogs.hpp"
#include "cppaint/platform/platform_window.hpp"
#include "cppaint/platform/ui_dispatcher.hpp"

namespace cppaint {

class IPlatformFactory {
 public:
  virtual ~IPlatformFactory() = default;

  virtual std::unique_ptr<IPlatformWindow> CreatePlatformWindow(
      IWindowEventSink& sink, Size initial_size_dip,
      std::string_view title) = 0;

  // Creates an unclipped top-level popup window (WS_POPUP | WS_EX_TOOLWINDOW |
  // WS_EX_NOACTIVATE) anchored to `anchor_screen_dip` with monitor work-area
  // clamping so dropdowns/menus flip upward/inward at screen edges.
  virtual std::unique_ptr<IPlatformWindow> CreatePopupWindow(
      IWindowEventSink& sink, IPlatformWindow* owner, Rect anchor_screen_dip,
      Size popup_size_dip) = 0;

  virtual IUiDispatcher& Dispatcher() = 0;
  virtual int RunEventLoop() = 0;
  virtual void RunModalLoop(const std::function<bool()>& keep_running) = 0;
  virtual void QuitEventLoop(int exit_code = 0) = 0;

  // Native system dialogs (mockable for headless tests).
  virtual MessageBoxResult ShowMessageBox(IPlatformWindow* owner,
                                          std::string_view title,
                                          std::string_view message,
                                          MessageBoxButtons buttons,
                                          MessageBoxIcon icon) = 0;

  virtual std::optional<std::filesystem::path> ShowOpenFileDialog(
      IPlatformWindow* owner, std::string_view title,
      std::span<const FileFilter> filters) = 0;

  virtual std::optional<std::filesystem::path> ShowSaveFileDialog(
      IPlatformWindow* owner, std::string_view title,
      std::string_view default_name, std::span<const FileFilter> filters) = 0;

  virtual std::optional<std::filesystem::path> ShowSelectFolderDialog(
      IPlatformWindow* owner, std::string_view title) = 0;
};

std::unique_ptr<IPlatformFactory> CreateDefaultPlatformFactory();
std::filesystem::path GetPlatformExecutableDir();

}  // namespace cppaint
