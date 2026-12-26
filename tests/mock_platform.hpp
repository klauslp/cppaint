#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "cppaint/platform/platform_factory.hpp"

namespace cppaint::test {

class ManualUiDispatcher : public IUiDispatcher {
 public:
  void Post(std::function<void()> task) override {
    if (!task) {
      return;
    }
    {
      std::lock_guard<std::mutex> lock(mutex_);
      queue_.push_back(std::move(task));
    }
    cv_.notify_all();
  }

  bool IsUiThread() const override { return true; }

  void Drain() {
    std::deque<std::function<void()>> local;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      local.swap(queue_);
    }
    for (auto& task : local) {
      task();
    }
  }

  bool WaitForPending(std::chrono::milliseconds timeout =
                          std::chrono::milliseconds(2000)) {
    std::unique_lock<std::mutex> lock(mutex_);
    return cv_.wait_for(lock, timeout, [this]() { return !queue_.empty(); });
  }

  size_t PendingCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
  }

 private:
  mutable std::mutex mutex_;
  std::condition_variable cv_;
  std::deque<std::function<void()>> queue_;
};

// Deterministic monospace text measurer (8 DIPs per char, 20 DIPs per line).
class MockTextMeasurer : public ITextMeasurer {
 public:
  Size MeasureText(std::string_view text, const FontDesc& /*font*/,
                   float max_width) override {
    ++measure_calls;
    const float char_w = 8.0f;
    const float line_h = 20.0f;
    const float raw_w = static_cast<float>(text.size()) * char_w;
    if (!std::isfinite(max_width) || max_width <= 0.0f || raw_w <= max_width) {
      return {raw_w, line_h};
    }
    const float lines = std::ceil(raw_w / max_width);
    return {max_width, lines * line_h};
  }

  size_t HitTestTextX(std::string_view text, const FontDesc& /*font*/,
                      float x) override {
    if (text.empty() || x <= 0.0f) {
      return 0;
    }
    const size_t idx = static_cast<size_t>(std::lround(x / 8.0f));
    return std::min(idx, text.size());
  }

  float MeasureCaretX(std::string_view text, const FontDesc& /*font*/,
                      size_t index) override {
    return static_cast<float>(std::min(index, text.size())) * 8.0f;
  }

  int measure_calls = 0;
};

class MockRenderContext : public IRenderContext {
 public:
  struct MockBitmap {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> data;
    PixelFormat format = PixelFormat::kRgba8Straight;
  };

  void BeginDraw(Size /*viewport_dip*/) override { ++begin_draw_calls; }
  bool EndDraw() override {
    ++end_draw_calls;
    return end_draw_result;
  }

  void Clear(Color /*color*/) override {}
  void FillRect(Rect /*rect*/, Color /*color*/) override { ++draw_calls; }
  void FillRoundedRect(Rect /*rect*/, float /*radius*/,
                       Color /*color*/) override {
    ++draw_calls;
  }
  void FillRoundedRectGradient(Rect /*rect*/, float /*radius*/, Color top_color,
                               Color bottom_color) override {
    last_gradient_top = top_color;
    last_gradient_bottom = bottom_color;
    ++gradient_calls;
    ++draw_calls;
  }
  void StrokeRect(Rect /*rect*/, Color /*color*/, float /*w*/,
                  LineStyle line_style = LineStyle::kSolid) override {
    last_line_style = line_style;
    ++draw_calls;
  }
  void StrokeRoundedRect(Rect /*rect*/, float /*radius*/, Color /*color*/,
                         float /*w*/) override {
    ++draw_calls;
  }
  void FillEllipse(Point /*center*/, float /*rx*/, float /*ry*/,
                   Color /*color*/) override {
    ++draw_calls;
  }
  void StrokeEllipse(Point /*center*/, float /*rx*/, float /*ry*/,
                     Color /*color*/, float /*w*/) override {
    ++draw_calls;
  }
  void FillPolygon(std::span<const Point> points, Color /*color*/) override {
    last_polygon_vertex_count = points.size();
    ++fill_polygon_calls;
    ++draw_calls;
  }
  void DrawLine(Point /*from*/, Point /*to*/, Color /*color*/, float /*w*/,
                LineStyle line_style = LineStyle::kSolid) override {
    last_line_style = line_style;
    ++draw_calls;
  }
  void DrawPolyline(std::span<const Point> /*points*/, Color /*color*/,
                    float /*w*/,
                    LineStyle line_style = LineStyle::kSolid) override {
    last_line_style = line_style;
    ++draw_calls;
  }
  void DrawString(std::string_view /*text*/, Rect /*bounds*/,
                  const FontDesc& /*font*/, Color /*color*/,
                  TextAlignment /*h*/, TextAlignment /*v*/,
                  TextOverflow overflow = TextOverflow::kWrap) override {
    last_text_overflow = overflow;
    ++draw_calls;
  }

  BitmapHandle CreateBitmap(
      int width, int height, std::span<const uint8_t> rgba8,
      PixelFormat format = PixelFormat::kRgba8Straight) override {
    if (width <= 0 || height <= 0 ||
        rgba8.size() <
            static_cast<size_t>(width) * static_cast<size_t>(height) * 4u) {
      return {};
    }
    const uint64_t id = next_bitmap_id_++;
    bitmaps[id] = MockBitmap{width, height,
                             std::vector<uint8_t>(rgba8.begin(), rgba8.end()),
                             format};
    return BitmapHandle{id};
  }

  void UpdateBitmap(
      BitmapHandle handle, std::span<const uint8_t> rgba8,
      PixelFormat format = PixelFormat::kRgba8Straight) override {
    auto it = bitmaps.find(handle.id);
    if (it == bitmaps.end()) {
      return;
    }
    it->second.data.assign(rgba8.begin(), rgba8.end());
    it->second.format = format;
    ++bitmap_update_calls;
  }

  void UpdateBitmapRegion(
      BitmapHandle handle, int x, int y, int width, int height,
      std::span<const uint8_t> rgba8,
      PixelFormat format = PixelFormat::kRgba8Straight) override {
    auto it = bitmaps.find(handle.id);
    if (it == bitmaps.end() || width <= 0 || height <= 0 || x < 0 || y < 0 ||
        x + width > it->second.width || y + height > it->second.height) {
      return;
    }
    const size_t dst_pitch = static_cast<size_t>(it->second.width) * 4u;
    const size_t row_bytes = static_cast<size_t>(width) * 4u;
    for (int row = 0; row < height; ++row) {
      const size_t dst_off =
          static_cast<size_t>(y + row) * dst_pitch + static_cast<size_t>(x) * 4u;
      const size_t src_off = static_cast<size_t>(row) * row_bytes;
      std::copy_n(rgba8.data() + src_off, row_bytes,
                  it->second.data.data() + dst_off);
    }
    it->second.format = format;
    ++bitmap_update_region_calls;
  }

  void DestroyBitmap(BitmapHandle handle) override {
    bitmaps.erase(handle.id);
    ++bitmap_destroy_calls;
  }

  void DrawBitmap(BitmapHandle handle, Rect dst_dip,
                  std::optional<Rect> src_px = std::nullopt,
                  float opacity = 1.0f,
                  BitmapInterpolation interpolation =
                      BitmapInterpolation::kNearestNeighbor) override {
    if (!bitmaps.contains(handle.id)) {
      return;
    }
    last_bitmap_handle = handle;
    last_bitmap_dst = dst_dip;
    last_bitmap_src = src_px;
    last_bitmap_opacity = opacity;
    last_bitmap_interpolation = interpolation;
    ++draw_bitmap_calls;
    ++draw_calls;
  }

  void PushOffset(Point offset) override {
    offset_stack.push_back(offset);
    PushTransform(Transform2D::Translation(offset.x, offset.y));
  }
  void PopOffset() override {
    if (!offset_stack.empty()) {
      offset_stack.pop_back();
    }
    PopTransform();
  }
  void PushTransform(const Transform2D& transform) override {
    transform_stack.push_back(transform);
  }
  void PopTransform() override {
    if (!transform_stack.empty()) {
      transform_stack.pop_back();
    }
  }
  void PushClip(Rect rect) override {
    clip_stack.push_back(rect);
    recorded_clips.push_back(rect);
    ++push_clip_calls;
  }
  void PopClip() override {
    if (!clip_stack.empty()) {
      clip_stack.pop_back();
    }
    ++pop_clip_calls;
  }

  const Theme& CurrentTheme() const override { return theme_; }
  void SetTheme(const Theme& theme) override { theme_ = theme; }

  int begin_draw_calls = 0;
  int end_draw_calls = 0;
  int draw_calls = 0;
  int gradient_calls = 0;
  Color last_gradient_top{};
  Color last_gradient_bottom{};
  int fill_polygon_calls = 0;
  size_t last_polygon_vertex_count = 0;
  LineStyle last_line_style = LineStyle::kSolid;
  TextOverflow last_text_overflow = TextOverflow::kWrap;
  bool end_draw_result = true;
  std::vector<Point> offset_stack;
  std::vector<Transform2D> transform_stack;
  std::vector<Rect> clip_stack;
  std::vector<Rect> recorded_clips;
  int push_clip_calls = 0;
  int pop_clip_calls = 0;

  std::unordered_map<uint64_t, MockBitmap> bitmaps;
  BitmapHandle last_bitmap_handle{};
  Rect last_bitmap_dst{};
  std::optional<Rect> last_bitmap_src;
  float last_bitmap_opacity = 1.0f;
  BitmapInterpolation last_bitmap_interpolation =
      BitmapInterpolation::kNearestNeighbor;
  int bitmap_update_calls = 0;
  int bitmap_update_region_calls = 0;
  int bitmap_destroy_calls = 0;
  int draw_bitmap_calls = 0;

 private:
  uint64_t next_bitmap_id_ = 1;
  Theme theme_ = Theme::Dark();
};

class MockPlatformWindow : public IPlatformWindow {
 public:
  MockPlatformWindow(IWindowEventSink& sink, Size initial_size,
                     std::string_view title)
      : sink_(sink), size_(initial_size), title_(title) {}

  void SetTitle(std::string_view title) override { title_ = std::string(title); }
  void SetSize(Size size_dip) override { size_ = size_dip; }
  void SetMinSize(Size min_size_dip) override { min_size = min_size_dip; }
  Size GetSize() const override { return size_; }

  void Show() override { visible = true; }
  void Hide() override { visible = false; }
  void Close() override {
    if (sink_.OnCloseRequested()) {
      closed = true;
      sink_.OnDestroyed();
    }
  }
  void Maximize() override { maximized = true; }
  void Minimize() override { minimized = true; }
  void Restore() override {
    maximized = false;
    minimized = false;
  }
  bool IsMaximized() const override { return maximized; }
  void SetEnabled(bool is_enabled) override { enabled = is_enabled; }
  void SetAcceptFileDrop(bool accept) override { accepts_file_drop = accept; }

  void Invalidate() override { ++invalidate_calls; }
  void SetCapture() override { captured = true; }
  void ReleaseCapture() override { captured = false; }
  void SetCursor(CursorType cursor) override { last_cursor = cursor; }

  Point ClientToScreen(Point client_dip) const override {
    return client_dip + screen_origin;
  }
  float GetDpiScale() const override { return dpi_scale; }

  void SetClipboardText(std::string_view text) override {
    clipboard_text = std::string(text);
  }
  std::string GetClipboardText() const override { return clipboard_text; }

  void StartTimer(uint32_t timer_id, uint32_t interval_ms) override {
    active_timers[timer_id] = interval_ms;
  }
  void StopTimer(uint32_t timer_id) override { active_timers.erase(timer_id); }
  void SetDarkTitleBar(bool dark) override { dark_title_bar = dark; }

  void FireTimer(uint32_t timer_id) { sink_.OnTimer(timer_id); }
  void SimulateMouseDown(const MouseEvent& e) { sink_.OnMouseDown(e); }
  void SimulateKeyUp(const KeyEvent& e) { sink_.OnKeyUp(e); }
  void SimulateFilesDropped(std::vector<std::filesystem::path> files) {
    sink_.OnFilesDropped(std::move(files));
  }

  IRenderContext& RenderContext() override { return render_context; }
  ITextMeasurer& TextMeasurer() override { return text_measurer; }

  bool visible = false;
  bool closed = false;
  bool maximized = false;
  bool minimized = false;
  bool enabled = true;
  bool accepts_file_drop = false;
  bool captured = false;
  Size min_size{};
  CursorType last_cursor = CursorType::kArrow;
  int invalidate_calls = 0;
  float dpi_scale = 1.0f;
  Point screen_origin{100.0f, 50.0f};
  std::string clipboard_text;
  bool is_popup = false;
  bool dark_title_bar = false;
  Rect last_popup_anchor{};
  std::unordered_map<uint32_t, uint32_t> active_timers;
  MockRenderContext render_context;
  MockTextMeasurer text_measurer;

 private:
  IWindowEventSink& sink_;
  Size size_{};
  std::string title_;
};

class MockPlatformFactory : public IPlatformFactory {
 public:
  std::unique_ptr<IPlatformWindow> CreatePlatformWindow(
      IWindowEventSink& sink, Size initial_size_dip,
      std::string_view title) override {
    auto win = std::make_unique<MockPlatformWindow>(sink, initial_size_dip,
                                                    title);
    last_created = win.get();
    return win;
  }

  std::unique_ptr<IPlatformWindow> CreatePopupWindow(
      IWindowEventSink& sink, IPlatformWindow* /*owner*/,
      Rect anchor_screen_dip, Size popup_size_dip) override {
    auto win = std::make_unique<MockPlatformWindow>(sink, popup_size_dip, "");
    win->is_popup = true;
    win->last_popup_anchor = anchor_screen_dip;
    last_popup = win.get();
    sink.OnResize(popup_size_dip);
    return win;
  }

  IUiDispatcher& Dispatcher() override { return dispatcher; }
  int RunEventLoop() override { return exit_code; }
  void RunModalLoop(const std::function<bool()>& keep_running) override {
    ++modal_loop_calls;
    if (on_modal_loop) {
      on_modal_loop(keep_running);
    }
  }
  void QuitEventLoop(int code = 0) override {
    quit_called = true;
    exit_code = code;
  }

  MessageBoxResult ShowMessageBox(IPlatformWindow* /*owner*/,
                                  std::string_view title,
                                  std::string_view message,
                                  MessageBoxButtons /*buttons*/,
                                  MessageBoxIcon /*icon*/) override {
    last_dialog_title = std::string(title);
    last_dialog_message = std::string(message);
    return next_message_box_result;
  }

  std::optional<std::filesystem::path> ShowOpenFileDialog(
      IPlatformWindow* /*owner*/, std::string_view title,
      std::span<const FileFilter> /*filters*/) override {
    last_dialog_title = std::string(title);
    return next_file_dialog_result;
  }

  std::optional<std::filesystem::path> ShowSaveFileDialog(
      IPlatformWindow* /*owner*/, std::string_view title,
      std::string_view /*default_name*/,
      std::span<const FileFilter> /*filters*/) override {
    last_dialog_title = std::string(title);
    return next_file_dialog_result;
  }

  std::optional<std::filesystem::path> ShowSelectFolderDialog(
      IPlatformWindow* /*owner*/, std::string_view title) override {
    last_dialog_title = std::string(title);
    return next_file_dialog_result;
  }

  ManualUiDispatcher dispatcher;
  MockPlatformWindow* last_created = nullptr;
  MockPlatformWindow* last_popup = nullptr;
  bool quit_called = false;
  int exit_code = 0;
  int modal_loop_calls = 0;
  std::function<void(const std::function<bool()>&)> on_modal_loop;
  std::string last_dialog_title;
  std::string last_dialog_message;
  MessageBoxResult next_message_box_result = MessageBoxResult::kOk;
  std::optional<std::filesystem::path> next_file_dialog_result;
};

}  // namespace cppaint::test
