#pragma once

#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>
#include <wrl/client.h>

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "cppaint/render/render_context.hpp"
#include "win32_text_measurer.hpp"

namespace cppaint::win32 {

class Direct2DRenderContext : public IRenderContext {
 public:
  Direct2DRenderContext(HWND hwnd, ID2D1Factory* d2d_factory,
                        IDWriteFactory* dwrite_factory,
                        DirectWriteTextMeasurer& text_measurer);
  ~Direct2DRenderContext() override = default;

  void Resize(UINT pixel_width, UINT pixel_height);
  void SetDpi(float dpi);
  void DiscardDeviceResources();

  void BeginDraw(Size viewport_dip) override;
  bool EndDraw() override;

  void Clear(Color color) override;
  void FillRect(Rect rect, Color color) override;
  void FillRoundedRect(Rect rect, float radius, Color color) override;
  void FillRoundedRectGradient(Rect rect, float radius, Color top_color,
                               Color bottom_color) override;
  void StrokeRect(Rect rect, Color color, float stroke_width = 1.0f,
                  LineStyle line_style = LineStyle::kSolid) override;
  void StrokeRoundedRect(Rect rect, float radius, Color color,
                         float stroke_width = 1.0f) override;
  void FillEllipse(Point center, float radius_x, float radius_y,
                   Color color) override;
  void StrokeEllipse(Point center, float radius_x, float radius_y, Color color,
                     float stroke_width = 1.0f) override;
  void FillPolygon(std::span<const Point> points, Color color) override;
  void DrawLine(Point from, Point to, Color color, float stroke_width = 1.0f,
                LineStyle line_style = LineStyle::kSolid) override;
  void DrawPolyline(std::span<const Point> points, Color color,
                    float stroke_width = 1.0f,
                    LineStyle line_style = LineStyle::kSolid) override;
  void DrawString(std::string_view text, Rect bounds, const FontDesc& font,
                  Color color, TextAlignment h_align = TextAlignment::kLeading,
                  TextAlignment v_align = TextAlignment::kCenter,
                  TextOverflow overflow = TextOverflow::kWrap) override;

  BitmapHandle CreateBitmap(
      int width, int height, std::span<const uint8_t> rgba8,
      PixelFormat format = PixelFormat::kRgba8Straight) override;
  void UpdateBitmap(
      BitmapHandle handle, std::span<const uint8_t> rgba8,
      PixelFormat format = PixelFormat::kRgba8Straight) override;
  void UpdateBitmapRegion(
      BitmapHandle handle, int x, int y, int width, int height,
      std::span<const uint8_t> rgba8,
      PixelFormat format = PixelFormat::kRgba8Straight) override;
  void DestroyBitmap(BitmapHandle handle) override;
  void DrawBitmap(BitmapHandle handle, Rect dst_dip,
                  std::optional<Rect> src_px = std::nullopt,
                  float opacity = 1.0f,
                  BitmapInterpolation interpolation =
                      BitmapInterpolation::kNearestNeighbor) override;

  void PushOffset(Point offset) override;
  void PopOffset() override;
  void PushTransform(const Transform2D& transform) override;
  void PopTransform() override;
  void PushClip(Rect rect) override;
  void PopClip() override;

  const Theme& CurrentTheme() const override { return theme_; }
  void SetTheme(const Theme& theme) override { theme_ = theme; }

 private:
  struct BitmapEntry {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> premul_bgra;
    Microsoft::WRL::ComPtr<ID2D1Bitmap> gpu_bitmap;
  };

  bool EnsureRenderTarget();
  ID2D1SolidColorBrush* GetBrush(Color color);
  ID2D1StrokeStyle* GetStrokeStyle(LineStyle line_style);
  ID2D1Bitmap* EnsureGpuBitmap(BitmapEntry& entry);
  void ApplyCurrentTransform();

  static void ConvertRgbaToPremulBgra(std::span<const uint8_t> src_rgba,
                                      PixelFormat format, uint8_t* dst_bgra,
                                      size_t pixel_count);
  static D2D1_COLOR_F ToD2DColor(Color color);
  static D2D1_RECT_F ToD2DRect(Rect rect);
  static uint32_t PackColorKey(Color color);

  HWND hwnd_ = nullptr;
  ID2D1Factory* d2d_factory_ = nullptr;
  IDWriteFactory* dwrite_factory_ = nullptr;
  DirectWriteTextMeasurer& text_measurer_;

  Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> render_target_;
  Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dashed_stroke_style_;
  std::unordered_map<uint32_t, Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>>
      brush_cache_;
  std::unordered_map<uint64_t, BitmapEntry> bitmaps_;
  uint64_t next_bitmap_id_ = 1;

  Theme theme_ = Theme::Dark();
  float dpi_ = 96.0f;
  std::vector<Transform2D> transform_stack_;
  Transform2D current_transform_ = Transform2D::Identity();
  bool drawing_ = false;
};

}  // namespace cppaint::win32
