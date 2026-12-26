#pragma once

#include <filesystem>
#include <string_view>
#include <vector>

#include "cppaint/core/events.hpp"
#include "cppaint/core/geometry.hpp"
#include "cppaint/render/render_context.hpp"
#include "cppaint/render/text_measurer.hpp"

namespace cppaint {

class IWindowEventSink {
 public:
  virtual ~IWindowEventSink() = default;

  virtual void OnResize(Size new_size_dip) = 0;
  virtual void OnPaint() = 0;
  virtual void OnMouseMove(const MouseEvent& event) = 0;
  virtual void OnMouseDown(const MouseEvent& event) = 0;
  virtual void OnMouseUp(const MouseEvent& event) = 0;
  virtual void OnMouseWheel(const MouseEvent& event) = 0;
  virtual void OnMouseLeave() = 0;
  virtual void OnKeyDown(const KeyEvent& event) = 0;
  virtual void OnKeyUp(const KeyEvent& event) = 0;
  virtual void OnTextInput(const TextInputEvent& event) = 0;
  virtual void OnDpiChanged(float new_dpi_scale) = 0;
  virtual void OnTimer(uint32_t timer_id) = 0;
  virtual void OnFilesDropped(std::vector<std::filesystem::path> files) = 0;
  virtual bool OnCloseRequested() = 0;
  virtual void OnDestroyed() = 0;
};

class IPlatformWindow {
 public:
  virtual ~IPlatformWindow() = default;

  virtual void SetTitle(std::string_view title) = 0;
  virtual void SetSize(Size size_dip) = 0;
  virtual void SetMinSize(Size min_size_dip) = 0;
  virtual Size GetSize() const = 0;

  virtual void Show() = 0;
  virtual void Hide() = 0;
  virtual void Close() = 0;
  virtual void Maximize() = 0;
  virtual void Minimize() = 0;
  virtual void Restore() = 0;
  virtual bool IsMaximized() const = 0;
  virtual void SetEnabled(bool enabled) = 0;
  virtual void SetAcceptFileDrop(bool accept) = 0;

  virtual void Invalidate() = 0;
  virtual void SetCapture() = 0;
  virtual void ReleaseCapture() = 0;
  virtual void SetCursor(CursorType cursor) = 0;

  virtual Point ClientToScreen(Point client_dip) const = 0;
  virtual float GetDpiScale() const = 0;

  virtual void SetClipboardText(std::string_view text) = 0;
  virtual std::string GetClipboardText() const = 0;

  virtual void StartTimer(uint32_t timer_id, uint32_t interval_ms) = 0;
  virtual void StopTimer(uint32_t timer_id) = 0;
  virtual void SetDarkTitleBar(bool dark) = 0;

  virtual IRenderContext& RenderContext() = 0;
  virtual ITextMeasurer& TextMeasurer() = 0;
};

}  // namespace cppaint
