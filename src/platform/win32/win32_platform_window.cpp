#include "win32_platform_window.hpp"

#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>
#ifdef IsMaximized
#undef IsMaximized
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

#include "win32_default_icon.hpp"
#include "win32_utf8.hpp"

namespace cppaint::win32 {

namespace {

constexpr wchar_t kWindowClassName[] = L"cppaint_win32_window";

void EnsureWindowClassRegistered(WNDPROC wnd_proc) {
  static bool registered = false;
  if (registered) {
    return;
  }
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
  wc.lpfnWndProc = wnd_proc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.hIcon = CreateDefaultAppIcon(32);
  wc.hIconSm = CreateDefaultAppIcon(16);
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.lpszClassName = kWindowClassName;
  RegisterClassExW(&wc);
  registered = true;
}

}  // namespace

Win32PlatformWindow::Win32PlatformWindow(IWindowEventSink& sink,
                                         ID2D1Factory* d2d_factory,
                                         IDWriteFactory* dwrite_factory,
                                         Size initial_size_dip,
                                         std::string_view title)
    : sink_(sink),
      client_size_dip_(initial_size_dip),
      text_measurer_(dwrite_factory) {
  EnsureWindowClassRegistered(&Win32PlatformWindow::StaticWndProc);

  const std::wstring wide_title = Utf8ToWide(title);
  RECT desired{0, 0, static_cast<LONG>(std::lround(initial_size_dip.width)),
               static_cast<LONG>(std::lround(initial_size_dip.height))};
  AdjustWindowRectEx(&desired, WS_OVERLAPPEDWINDOW, FALSE, 0);

  hwnd_ = CreateWindowExW(
      0, kWindowClassName, wide_title.c_str(), WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT, CW_USEDEFAULT, desired.right - desired.left,
      desired.bottom - desired.top, nullptr, nullptr, GetModuleHandleW(nullptr),
      this);

  if (hwnd_ == nullptr) {
    throw std::runtime_error("Failed to create Win32 window.");
  }

  UpdateDpiFromWindow();
  render_context_ = std::make_unique<Direct2DRenderContext>(
      hwnd_, d2d_factory, dwrite_factory, text_measurer_);
  render_context_->SetDpi(dpi_);

  // Adjust window to match initial DIP size at actual monitor DPI.
  SetSize(initial_size_dip);
  initialized_ = true;
}

Win32PlatformWindow::Win32PlatformWindow(IWindowEventSink& sink,
                                         ID2D1Factory* d2d_factory,
                                         IDWriteFactory* dwrite_factory,
                                         HWND owner_hwnd,
                                         Rect anchor_screen_dip,
                                         Size popup_size_dip)
    : sink_(sink),
      client_size_dip_(popup_size_dip),
      is_popup_(true),
      text_measurer_(dwrite_factory) {
  EnsureWindowClassRegistered(&Win32PlatformWindow::StaticWndProc);

  if (owner_hwnd != nullptr) {
    const UINT owner_dpi = GetDpiForWindow(owner_hwnd);
    dpi_ = owner_dpi > 0 ? static_cast<float>(owner_dpi) : 96.0f;
  }
  const float scale = GetDpiScale();

  const int anchor_x = static_cast<int>(std::lround(anchor_screen_dip.x * scale));
  const int anchor_y = static_cast<int>(std::lround(anchor_screen_dip.y * scale));
  const int anchor_bottom = static_cast<int>(
      std::lround((anchor_screen_dip.y + anchor_screen_dip.height) * scale));
  const int popup_w = static_cast<int>(std::lround(popup_size_dip.width * scale));
  const int popup_h = static_cast<int>(std::lround(popup_size_dip.height * scale));

  // Default position: directly below anchor. Flip upward/inward if clipped by
  // the monitor's work area.
  int x = anchor_x;
  int y = anchor_bottom;

  HMONITOR monitor = MonitorFromPoint(POINT{anchor_x, anchor_y},
                                      MONITOR_DEFAULTTONEAREST);
  MONITORINFO mi{};
  mi.cbSize = sizeof(mi);
  if (monitor != nullptr && GetMonitorInfoW(monitor, &mi)) {
    const RECT& work = mi.rcWork;
    if (y + popup_h > work.bottom && anchor_y - popup_h >= work.top) {
      y = anchor_y - popup_h;
    } else if (y + popup_h > work.bottom) {
      y = std::max<int>(work.top, work.bottom - popup_h);
    }
    if (x + popup_w > work.right) {
      x = std::max<int>(work.left, work.right - popup_w);
    }
    if (x < work.left) {
      x = work.left;
    }
  }

  hwnd_ = CreateWindowExW(
      WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, kWindowClassName,
      L"", WS_POPUP, x, y, popup_w, popup_h, owner_hwnd, nullptr,
      GetModuleHandleW(nullptr), this);
  if (hwnd_ == nullptr) {
    throw std::runtime_error("Failed to create Win32 popup window.");
  }

  UpdateDpiFromWindow();
  render_context_ = std::make_unique<Direct2DRenderContext>(
      hwnd_, d2d_factory, dwrite_factory, text_measurer_);
  render_context_->SetDpi(dpi_);
  initialized_ = true;
}

Win32PlatformWindow::~Win32PlatformWindow() {
  destroying_ = true;
  render_context_.reset();
  if (hwnd_ != nullptr) {
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, 0);
    DestroyWindow(hwnd_);
    hwnd_ = nullptr;
  }
}

void Win32PlatformWindow::SetTitle(std::string_view title) {
  if (hwnd_ != nullptr) {
    const std::wstring wide = Utf8ToWide(title);
    SetWindowTextW(hwnd_, wide.c_str());
  }
}

void Win32PlatformWindow::SetSize(Size size_dip) {
  client_size_dip_ = size_dip;
  if (hwnd_ == nullptr) {
    return;
  }
  const float scale = GetDpiScale();
  RECT rect{0, 0, static_cast<LONG>(std::lround(size_dip.width * scale)),
            static_cast<LONG>(std::lround(size_dip.height * scale))};
  AdjustWindowRectExForDpi(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0,
                           static_cast<UINT>(dpi_));
  SetWindowPos(hwnd_, nullptr, 0, 0, rect.right - rect.left,
               rect.bottom - rect.top,
               SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Win32PlatformWindow::SetMinSize(Size min_size_dip) {
  min_size_dip_ = {std::max(0.0f, min_size_dip.width),
                   std::max(0.0f, min_size_dip.height)};
}

Size Win32PlatformWindow::GetSize() const { return client_size_dip_; }

void Win32PlatformWindow::Show() {
  if (hwnd_ != nullptr) {
    ShowWindow(hwnd_, is_popup_ ? SW_SHOWNOACTIVATE : SW_SHOW);
    UpdateWindow(hwnd_);
  }
}

void Win32PlatformWindow::Hide() {
  if (hwnd_ != nullptr) {
    ShowWindow(hwnd_, SW_HIDE);
  }
}

void Win32PlatformWindow::Close() {
  if (hwnd_ != nullptr) {
    PostMessageW(hwnd_, WM_CLOSE, 0, 0);
  }
}

void Win32PlatformWindow::Maximize() {
  if (hwnd_ != nullptr) {
    ShowWindow(hwnd_, SW_MAXIMIZE);
  }
}

void Win32PlatformWindow::Minimize() {
  if (hwnd_ != nullptr) {
    ShowWindow(hwnd_, SW_MINIMIZE);
  }
}

void Win32PlatformWindow::Restore() {
  if (hwnd_ != nullptr) {
    ShowWindow(hwnd_, SW_RESTORE);
  }
}

bool Win32PlatformWindow::IsMaximized() const {
  return hwnd_ != nullptr && IsZoomed(hwnd_) != FALSE;
}

void Win32PlatformWindow::SetEnabled(bool enabled) {
  if (hwnd_ != nullptr) {
    EnableWindow(hwnd_, enabled ? TRUE : FALSE);
  }
}

void Win32PlatformWindow::SetAcceptFileDrop(bool accept) {
  if (hwnd_ != nullptr) {
    DragAcceptFiles(hwnd_, accept ? TRUE : FALSE);
  }
}

void Win32PlatformWindow::Invalidate() {
  if (hwnd_ != nullptr) {
    InvalidateRect(hwnd_, nullptr, FALSE);
  }
}

void Win32PlatformWindow::SetCapture() {
  if (hwnd_ != nullptr) {
    ::SetCapture(hwnd_);
  }
}

void Win32PlatformWindow::ReleaseCapture() {
  if (GetCapture() == hwnd_) {
    ::ReleaseCapture();
  }
}

void Win32PlatformWindow::SetCursor(CursorType cursor) {
  LPCWSTR resource = IDC_ARROW;
  switch (cursor) {
    case CursorType::kArrow:
      resource = IDC_ARROW;
      break;
    case CursorType::kHand:
      resource = IDC_HAND;
      break;
    case CursorType::kIBeam:
      resource = IDC_IBEAM;
      break;
    case CursorType::kSizeHorizontal:
      resource = IDC_SIZEWE;
      break;
    case CursorType::kSizeVertical:
      resource = IDC_SIZENS;
      break;
    case CursorType::kCrosshair:
      resource = IDC_CROSS;
      break;
    case CursorType::kMove:
      resource = IDC_SIZEALL;
      break;
  }
  current_cursor_ = LoadCursorW(nullptr, resource);
  ::SetCursor(current_cursor_);
}

Point Win32PlatformWindow::ClientToScreen(Point client_dip) const {
  if (hwnd_ == nullptr) {
    return client_dip;
  }
  const float scale = GetDpiScale();
  POINT pt{static_cast<LONG>(std::lround(client_dip.x * scale)),
           static_cast<LONG>(std::lround(client_dip.y * scale))};
  ::ClientToScreen(hwnd_, &pt);
  return {static_cast<float>(pt.x) / scale, static_cast<float>(pt.y) / scale};
}

void Win32PlatformWindow::SetClipboardText(std::string_view text) {
  if (!OpenClipboard(hwnd_)) {
    return;
  }
  EmptyClipboard();
  const std::wstring wide = Utf8ToWide(text);
  const size_t bytes = (wide.size() + 1) * sizeof(wchar_t);
  HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
  if (mem != nullptr) {
    if (void* locked = GlobalLock(mem)) {
      std::memcpy(locked, wide.c_str(), bytes);
      GlobalUnlock(mem);
      SetClipboardData(CF_UNICODETEXT, mem);
    } else {
      GlobalFree(mem);
    }
  }
  CloseClipboard();
}

std::string Win32PlatformWindow::GetClipboardText() const {
  if (!OpenClipboard(hwnd_)) {
    return {};
  }
  std::string result;
  HANDLE data = GetClipboardData(CF_UNICODETEXT);
  if (data != nullptr) {
    if (const auto* wide = static_cast<const wchar_t*>(GlobalLock(data))) {
      result = WideToUtf8(wide);
      GlobalUnlock(data);
    }
  }
  CloseClipboard();
  return result;
}

void Win32PlatformWindow::StartTimer(uint32_t timer_id, uint32_t interval_ms) {
  if (hwnd_ != nullptr) {
    ::SetTimer(hwnd_, static_cast<UINT_PTR>(timer_id), interval_ms, nullptr);
  }
}

void Win32PlatformWindow::StopTimer(uint32_t timer_id) {
  if (hwnd_ != nullptr) {
    ::KillTimer(hwnd_, static_cast<UINT_PTR>(timer_id));
  }
}

void Win32PlatformWindow::SetDarkTitleBar(bool dark) {
  if (hwnd_ == nullptr || is_popup_) {
    return;
  }
  const BOOL use_dark = dark ? TRUE : FALSE;
  // Attribute 20 = DWMWA_USE_IMMERSIVE_DARK_MODE (Windows 10 20H1+ & Win 11).
  constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
  DwmSetWindowAttribute(hwnd_, kDwmwaUseImmersiveDarkMode, &use_dark,
                        sizeof(use_dark));
}

void Win32PlatformWindow::UpdateDpiFromWindow() {
  if (hwnd_ != nullptr) {
    const UINT window_dpi = GetDpiForWindow(hwnd_);
    dpi_ = window_dpi > 0 ? static_cast<float>(window_dpi) : 96.0f;
  }
}

MouseEvent Win32PlatformWindow::MakeMouseEvent(WPARAM wparam, LPARAM lparam,
                                               MouseButton button,
                                               int click_count) const {
  const float scale = GetDpiScale();
  MouseEvent event{};
  event.position = {
      static_cast<float>(GET_X_LPARAM(lparam)) / scale,
      static_cast<float>(GET_Y_LPARAM(lparam)) / scale,
  };
  event.button = button;
  event.shift = (wparam & MK_SHIFT) != 0;
  event.ctrl = (wparam & MK_CONTROL) != 0;
  event.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
  event.click_count = click_count;
  return event;
}

KeyEvent Win32PlatformWindow::MakeKeyEvent(WPARAM wparam, LPARAM lparam) const {
  KeyEvent event{};
  event.key_code = static_cast<uint32_t>(wparam);
  event.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  event.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  event.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
  event.repeat = (lparam & (1LL << 30)) != 0;
  return event;
}

LRESULT CALLBACK Win32PlatformWindow::StaticWndProc(HWND hwnd, UINT msg,
                                                    WPARAM wparam,
                                                    LPARAM lparam) {
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
    auto* self = static_cast<Win32PlatformWindow*>(cs->lpCreateParams);
    self->hwnd_ = hwnd;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    return DefWindowProcW(hwnd, msg, wparam, lparam);
  }

  auto* self = reinterpret_cast<Win32PlatformWindow*>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self != nullptr && self->initialized_ && !self->destroying_) {
    return self->HandleMessage(msg, wparam, lparam);
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

bool Win32PlatformWindow::TryHandleMouseMessage(UINT msg, WPARAM wparam,
                                                LPARAM lparam, LRESULT& out) {
  out = 0;
  switch (msg) {
    case WM_MOUSEMOVE:
      if (!tracking_mouse_leave_) {
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd_;
        if (TrackMouseEvent(&tme)) {
          tracking_mouse_leave_ = true;
        }
      }
      sink_.OnMouseMove(MakeMouseEvent(wparam, lparam, MouseButton::kNone));
      return true;
    case WM_MOUSELEAVE:
      tracking_mouse_leave_ = false;
      sink_.OnMouseLeave();
      return true;
    case WM_LBUTTONDOWN:
      sink_.OnMouseDown(MakeMouseEvent(wparam, lparam, MouseButton::kLeft, 1));
      return true;
    case WM_LBUTTONDBLCLK:
      sink_.OnMouseDown(MakeMouseEvent(wparam, lparam, MouseButton::kLeft, 2));
      return true;
    case WM_LBUTTONUP:
      sink_.OnMouseUp(MakeMouseEvent(wparam, lparam, MouseButton::kLeft));
      return true;
    case WM_RBUTTONDOWN:
      sink_.OnMouseDown(MakeMouseEvent(wparam, lparam, MouseButton::kRight, 1));
      return true;
    case WM_RBUTTONDBLCLK:
      sink_.OnMouseDown(MakeMouseEvent(wparam, lparam, MouseButton::kRight, 2));
      return true;
    case WM_RBUTTONUP:
      sink_.OnMouseUp(MakeMouseEvent(wparam, lparam, MouseButton::kRight));
      return true;
    case WM_MBUTTONDOWN:
      sink_.OnMouseDown(MakeMouseEvent(wparam, lparam, MouseButton::kMiddle, 1));
      return true;
    case WM_MBUTTONUP:
      sink_.OnMouseUp(MakeMouseEvent(wparam, lparam, MouseButton::kMiddle));
      return true;
    case WM_MOUSEWHEEL:
      out = HandleMouseWheel(wparam, lparam);
      return true;
    default:
      return false;
  }
}

bool Win32PlatformWindow::TryHandleKeyMessage(UINT msg, WPARAM wparam,
                                              LPARAM lparam, LRESULT& out) {
  out = 0;
  switch (msg) {
    case WM_KEYDOWN:
      sink_.OnKeyDown(MakeKeyEvent(wparam, lparam));
      return true;
    case WM_SYSKEYDOWN:
      sink_.OnKeyDown(MakeKeyEvent(wparam, lparam));
      if (wparam == VK_F4) {
        out = DefWindowProcW(hwnd_, msg, wparam, lparam);
      }
      return true;
    case WM_KEYUP:
      sink_.OnKeyUp(MakeKeyEvent(wparam, lparam));
      return true;
    case WM_SYSKEYUP:
      sink_.OnKeyUp(MakeKeyEvent(wparam, lparam));
      out = DefWindowProcW(hwnd_, msg, wparam, lparam);
      return true;
    case WM_CHAR:
      sink_.OnTextInput(TextInputEvent{.codepoint = static_cast<uint32_t>(wparam)});
      return true;
    default:
      return false;
  }
}

LRESULT Win32PlatformWindow::HandleDpiChanged(WPARAM wparam, LPARAM lparam) {
  const UINT new_dpi = HIWORD(wparam);
  dpi_ = new_dpi > 0 ? static_cast<float>(new_dpi) : 96.0f;
  if (render_context_) {
    render_context_->SetDpi(dpi_);
  }
  if (const auto* suggested = reinterpret_cast<const RECT*>(lparam)) {
    SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                 suggested->right - suggested->left,
                 suggested->bottom - suggested->top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
  }
  sink_.OnDpiChanged(GetDpiScale());
  return 0;
}

LRESULT Win32PlatformWindow::HandleMinMaxInfo(LPARAM lparam) {
  if (is_popup_ || (min_size_dip_.width <= 0.0f && min_size_dip_.height <= 0.0f)) {
    return DefWindowProcW(hwnd_, WM_GETMINMAXINFO, 0, lparam);
  }
  auto* mmi = reinterpret_cast<MINMAXINFO*>(lparam);
  const float scale = GetDpiScale();
  RECT rect{0, 0, static_cast<LONG>(std::lround(min_size_dip_.width * scale)),
            static_cast<LONG>(std::lround(min_size_dip_.height * scale))};
  AdjustWindowRectExForDpi(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0,
                           static_cast<UINT>(dpi_));
  if (min_size_dip_.width > 0.0f) {
    mmi->ptMinTrackSize.x = rect.right - rect.left;
  }
  if (min_size_dip_.height > 0.0f) {
    mmi->ptMinTrackSize.y = rect.bottom - rect.top;
  }
  return 0;
}

LRESULT Win32PlatformWindow::HandleDropFiles(WPARAM wparam) {
  auto hdrop = reinterpret_cast<HDROP>(wparam);
  const UINT count = DragQueryFileW(hdrop, 0xFFFFFFFF, nullptr, 0);
  std::vector<std::filesystem::path> files;
  files.reserve(count);
  for (UINT i = 0; i < count; ++i) {
    const UINT len = DragQueryFileW(hdrop, i, nullptr, 0);
    if (len == 0) {
      continue;
    }
    std::wstring buf(len + 1, L'\0');
    DragQueryFileW(hdrop, i, buf.data(), len + 1);
    buf.resize(len);
    files.emplace_back(buf);
  }
  DragFinish(hdrop);
  sink_.OnFilesDropped(std::move(files));
  return 0;
}

LRESULT Win32PlatformWindow::HandleMouseWheel(WPARAM wparam, LPARAM lparam) {
  POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
  ::ScreenToClient(hwnd_, &pt);
  const float scale = GetDpiScale();
  MouseEvent event{};
  event.position = {static_cast<float>(pt.x) / scale,
                    static_cast<float>(pt.y) / scale};
  event.wheel_delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wparam)) /
                      static_cast<float>(WHEEL_DELTA);
  event.shift = (GET_KEYSTATE_WPARAM(wparam) & MK_SHIFT) != 0;
  event.ctrl = (GET_KEYSTATE_WPARAM(wparam) & MK_CONTROL) != 0;
  event.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
  sink_.OnMouseWheel(event);
  return 0;
}

LRESULT Win32PlatformWindow::HandleMessage(UINT msg, WPARAM wparam,
                                           LPARAM lparam) {
  LRESULT result = 0;
  if (TryHandleMouseMessage(msg, wparam, lparam, result) ||
      TryHandleKeyMessage(msg, wparam, lparam, result)) {
    return result;
  }

  switch (msg) {
    case WM_ERASEBKGND:
      return 1;  // Direct2D clears the entire client area.
    case WM_MOUSEACTIVATE:
      return is_popup_ ? MA_NOACTIVATE
                       : DefWindowProcW(hwnd_, msg, wparam, lparam);
    case WM_SETCURSOR:
      if (LOWORD(lparam) == HTCLIENT) {
        if (current_cursor_ == nullptr) {
          current_cursor_ = LoadCursorW(nullptr, IDC_ARROW);
        }
        ::SetCursor(current_cursor_);
        return TRUE;
      }
      return DefWindowProcW(hwnd_, msg, wparam, lparam);
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      BeginPaint(hwnd_, &ps);
      sink_.OnPaint();
      EndPaint(hwnd_, &ps);
      return 0;
    }
    case WM_SIZE: {
      const UINT px_w = LOWORD(lparam);
      const UINT px_h = HIWORD(lparam);
      const float scale = GetDpiScale();
      client_size_dip_ = {static_cast<float>(px_w) / scale,
                          static_cast<float>(px_h) / scale};
      if (render_context_) {
        render_context_->Resize(px_w, px_h);
      }
      sink_.OnResize(client_size_dip_);
      return 0;
    }
    case WM_DPICHANGED:
      return HandleDpiChanged(wparam, lparam);
    case WM_GETMINMAXINFO:
      return HandleMinMaxInfo(lparam);
    case WM_DROPFILES:
      return HandleDropFiles(wparam);
    case WM_TIMER:
      sink_.OnTimer(static_cast<uint32_t>(wparam));
      return 0;
    case WM_CLOSE:
      if (sink_.OnCloseRequested()) {
        DestroyWindow(hwnd_);
      }
      return 0;
    case WM_DESTROY:
      hwnd_ = nullptr;
      sink_.OnDestroyed();
      return 0;
    default:
      return DefWindowProcW(hwnd_, msg, wparam, lparam);
  }
}

}  // namespace cppaint::win32
