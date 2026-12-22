#pragma once

#include <windows.h>

#include <deque>
#include <functional>
#include <mutex>

#include "cppaint/platform/ui_dispatcher.hpp"

namespace cppaint::win32 {

class Win32UiDispatcher : public IUiDispatcher {
 public:
  Win32UiDispatcher();
  ~Win32UiDispatcher() override;

  Win32UiDispatcher(const Win32UiDispatcher&) = delete;
  Win32UiDispatcher& operator=(const Win32UiDispatcher&) = delete;

  void Post(std::function<void()> task) override;
  bool IsUiThread() const override;

 private:
  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                  LPARAM lparam);
  void DrainQueue();

  static constexpr UINT kWmUiDispatch = WM_APP + 1;

  DWORD ui_thread_id_ = 0;
  HWND message_hwnd_ = nullptr;
  std::mutex mutex_;
  std::deque<std::function<void()>> queue_;
};

}  // namespace cppaint::win32
