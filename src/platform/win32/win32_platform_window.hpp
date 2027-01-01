#pragma once

#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>

#include <memory>
#include <string_view>

#include "cppaint/platform/platform_window.hpp"
#include "win32_render_context.hpp"
#include "win32_text_measurer.hpp"

namespace cppaint::win32 {

class Win32PlatformWindow : public IPlatformWindow {
 public:
  Win32PlatformWindow(IWindowEventSink& sink, ID2D1Factory* d2d_factory,
                      IDWriteFactory* dwrite_factory, Size initial_size_dip,
                      std::string_view title);
  Win32PlatformWindow(IWindowEventSink& sink, ID2D1Factory* d2d_factory,
                      IDWriteFactory* dwrite_factory, HWND owner_hwnd,
                      Rect anchor_screen_dip, Size popup_size_dip);
  ~Win32PlatformWindow() override;

  Win32PlatformWindow(const Win32PlatformWindow&) = delete;
  Win32PlatformWindow& operator=(const Win32PlatformWindow&) = delete;

  void SetTitle(std::string_view title) override;
  void SetSize(Size size_dip) override;
  void SetMinSize(Size min_size_dip) override;
  Size GetSize() const override;

  void Show() override;
  void Hide() override;
  void Close() override;
  void Maximize() override;
  void Minimize() override;
  void Restore() override;
  bool IsMaximized() const override;
  void SetEnabled(bool enabled) override;
  void SetAcceptFileDrop(bool accept) override;

  void Invalidate() override;
  void SetCapture() override;
  void ReleaseCapture() override;
  void SetCursor(CursorType cursor) override;

  Point ClientToScreen(Point client_dip) const override;
  float GetDpiScale() const override { return dpi_ / 96.0f; }

  void SetClipboardText(std::string_view text) override;
  std::string GetClipboardText() const override;

  void StartTimer(uint32_t timer_id, uint32_t interval_ms) override;
  void StopTimer(uint32_t timer_id) override;
  void SetDarkTitleBar(bool dark) override;

  HWND NativeHandle() const { return hwnd_; }

  IRenderContext& RenderContext() override { return *render_context_; }
  ITextMeasurer& TextMeasurer() override { return text_measurer_; }

 private:
  static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                        LPARAM lparam);
  LRESULT HandleMessage(UINT msg, WPARAM wparam, LPARAM lparam);
  bool TryHandleMouseMessage(UINT msg, WPARAM wparam, LPARAM lparam,
                             LRESULT& out);
  bool TryHandleKeyMessage(UINT msg, WPARAM wparam, LPARAM lparam,
                           LRESULT& out);
  LRESULT HandleDpiChanged(WPARAM wparam, LPARAM lparam);
  LRESULT HandleMinMaxInfo(LPARAM lparam);
  LRESULT HandleDropFiles(WPARAM wparam);
  LRESULT HandleMouseWheel(WPARAM wparam, LPARAM lparam);
  MouseEvent MakeMouseEvent(WPARAM wparam, LPARAM lparam, MouseButton button,
                            int click_count = 1) const;
  KeyEvent MakeKeyEvent(WPARAM wparam, LPARAM lparam) const;
  void UpdateDpiFromWindow();

  IWindowEventSink& sink_;
  HWND hwnd_ = nullptr;
  float dpi_ = 96.0f;
  Size client_size_dip_{};
  Size min_size_dip_{};
  bool tracking_mouse_leave_ = false;
  bool initialized_ = false;
  bool destroying_ = false;
  bool is_popup_ = false;
  HCURSOR current_cursor_ = nullptr;

  DirectWriteTextMeasurer text_measurer_;
  std::unique_ptr<Direct2DRenderContext> render_context_;
};

}  // namespace cppaint::win32
