#include "win32_dispatcher.hpp"

#include <utility>

namespace cppaint::win32 {

namespace {
constexpr wchar_t kDispatcherClassName[] = L"cppaint_ui_dispatcher_window";
}  // namespace

Win32UiDispatcher::Win32UiDispatcher() : ui_thread_id_(GetCurrentThreadId()) {
  const HINSTANCE instance = GetModuleHandleW(nullptr);
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = &Win32UiDispatcher::WndProc;
  wc.hInstance = instance;
  wc.lpszClassName = kDispatcherClassName;
  RegisterClassExW(&wc);

  message_hwnd_ = CreateWindowExW(
      0, kDispatcherClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
      instance, this);
}

Win32UiDispatcher::~Win32UiDispatcher() {
  if (message_hwnd_ != nullptr) {
    SetWindowLongPtrW(message_hwnd_, GWLP_USERDATA, 0);
    DestroyWindow(message_hwnd_);
    message_hwnd_ = nullptr;
  }
}

void Win32UiDispatcher::Post(std::function<void()> task) {
  if (!task) {
    return;
  }
  bool should_notify = false;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    should_notify = queue_.empty();
    queue_.push_back(std::move(task));
  }
  if (should_notify && message_hwnd_ != nullptr) {
    PostMessageW(message_hwnd_, kWmUiDispatch, 0, 0);
  }
}

bool Win32UiDispatcher::IsUiThread() const {
  return GetCurrentThreadId() == ui_thread_id_;
}

LRESULT CALLBACK Win32UiDispatcher::WndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                            LPARAM lparam) {
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                      reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    return DefWindowProcW(hwnd, msg, wparam, lparam);
  }

  auto* self = reinterpret_cast<Win32UiDispatcher*>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self != nullptr && msg == kWmUiDispatch) {
    self->DrainQueue();
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

void Win32UiDispatcher::DrainQueue() {
  std::deque<std::function<void()>> local_queue;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    local_queue.swap(queue_);
  }
  for (auto& task : local_queue) {
    if (task) {
      task();
    }
  }
}

}  // namespace cppaint::win32
