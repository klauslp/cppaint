#include "win32_render_context.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "win32_utf8.hpp"

namespace cppaint::win32 {

Direct2DRenderContext::Direct2DRenderContext(
    HWND hwnd, ID2D1Factory* d2d_factory, IDWriteFactory* dwrite_factory,
    DirectWriteTextMeasurer& text_measurer)
    : hwnd_(hwnd),
      d2d_factory_(d2d_factory),
      dwrite_factory_(dwrite_factory),
      text_measurer_(text_measurer) {}

bool Direct2DRenderContext::EnsureRenderTarget() {
  if (render_target_) {
    return true;
  }
  if (hwnd_ == nullptr || d2d_factory_ == nullptr) {
    return false;
  }

  RECT rc{};
  GetClientRect(hwnd_, &rc);
  const D2D1_SIZE_U pixel_size = D2D1::SizeU(
      static_cast<UINT32>(std::max<LONG>(1, rc.right - rc.left)),
      static_cast<UINT32>(std::max<LONG>(1, rc.bottom - rc.top)));

  const D2D1_RENDER_TARGET_PROPERTIES rt_props = D2D1::RenderTargetProperties(
      D2D1_RENDER_TARGET_TYPE_DEFAULT,
      D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_PREMULTIPLIED),
      dpi_, dpi_);

  const HRESULT hr = d2d_factory_->CreateHwndRenderTarget(
      rt_props, D2D1::HwndRenderTargetProperties(hwnd_, pixel_size),
      &render_target_);
  if (FAILED(hr) || !render_target_) {
    return false;
  }
  render_target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
  return true;
}

void Direct2DRenderContext::Resize(UINT pixel_width, UINT pixel_height) {
  if (!render_target_) {
    return;
  }
  const D2D1_SIZE_U size =
      D2D1::SizeU(std::max<UINT>(1, pixel_width), std::max<UINT>(1, pixel_height));
  if (FAILED(render_target_->Resize(size))) {
    DiscardDeviceResources();
  }
}

void Direct2DRenderContext::SetDpi(float dpi) {
  dpi_ = dpi;
  if (render_target_) {
    render_target_->SetDpi(dpi_, dpi_);
  }
}

void Direct2DRenderContext::DiscardDeviceResources() {
  brush_cache_.clear();
  for (auto& [id, entry] : bitmaps_) {
    entry.gpu_bitmap.Reset();
  }
  render_target_.Reset();
}

void Direct2DRenderContext::BeginDraw(Size /*viewport_dip*/) {
  if (!EnsureRenderTarget()) {
    drawing_ = false;
    return;
  }
  transform_stack_.clear();
  current_transform_ = Transform2D::Identity();
  render_target_->BeginDraw();
  ApplyCurrentTransform();
  drawing_ = true;
}

bool Direct2DRenderContext::EndDraw() {
  if (!drawing_ || !render_target_) {
    return true;
  }
  drawing_ = false;
  const HRESULT hr = render_target_->EndDraw();
  if (hr == D2DERR_RECREATE_TARGET) {
    DiscardDeviceResources();
    return false;
  }
  return SUCCEEDED(hr);
}

void Direct2DRenderContext::Clear(Color color) {
  if (!drawing_ || !render_target_) {
    return;
  }
  render_target_->Clear(ToD2DColor(color));
}

void Direct2DRenderContext::FillRect(Rect rect, Color color) {
  if (!drawing_ || !render_target_) {
    return;
  }
  if (ID2D1SolidColorBrush* brush = GetBrush(color)) {
    render_target_->FillRectangle(ToD2DRect(rect), brush);
  }
}

void Direct2DRenderContext::FillRoundedRect(Rect rect, float radius,
                                            Color color) {
  if (!drawing_ || !render_target_) {
    return;
  }
  if (ID2D1SolidColorBrush* brush = GetBrush(color)) {
    const D2D1_ROUNDED_RECT rr =
        D2D1::RoundedRect(ToD2DRect(rect), radius, radius);
    render_target_->FillRoundedRectangle(rr, brush);
  }
}

void Direct2DRenderContext::FillRoundedRectGradient(Rect rect, float radius,
                                                    Color top_color,
                                                    Color bottom_color) {
  if (!drawing_ || !render_target_ || rect.width <= 0.0f ||
      rect.height <= 0.0f) {
    return;
  }
  const D2D1_GRADIENT_STOP stops[2]{
      {0.0f, ToD2DColor(top_color)},
      {1.0f, ToD2DColor(bottom_color)},
  };
  Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> stop_collection;
  if (FAILED(render_target_->CreateGradientStopCollection(
          stops, 2, &stop_collection)) ||
      !stop_collection) {
    return;
  }
  Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> brush;
  const D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES props =
      D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.x, rect.y),
                                          D2D1::Point2F(rect.x, rect.Bottom()));
  if (FAILED(render_target_->CreateLinearGradientBrush(
          props, stop_collection.Get(), &brush)) ||
      !brush) {
    return;
  }
  const D2D1_ROUNDED_RECT rr =
      D2D1::RoundedRect(ToD2DRect(rect), radius, radius);
  render_target_->FillRoundedRectangle(rr, brush.Get());
}

void Direct2DRenderContext::StrokeRect(Rect rect, Color color,
                                       float stroke_width,
                                       LineStyle line_style) {
  if (!drawing_ || !render_target_) {
    return;
  }
  if (ID2D1SolidColorBrush* brush = GetBrush(color)) {
    const float half = stroke_width * 0.5f;
    const Rect inset{rect.x + half, rect.y + half,
                     std::max(0.0f, rect.width - stroke_width),
                     std::max(0.0f, rect.height - stroke_width)};
    render_target_->DrawRectangle(ToD2DRect(inset), brush, stroke_width,
                                  GetStrokeStyle(line_style));
  }
}

void Direct2DRenderContext::StrokeRoundedRect(Rect rect, float radius,
                                              Color color, float stroke_width) {
  if (!drawing_ || !render_target_) {
    return;
  }
  if (ID2D1SolidColorBrush* brush = GetBrush(color)) {
    const float half = stroke_width * 0.5f;
    const Rect inset{rect.x + half, rect.y + half,
                     std::max(0.0f, rect.width - stroke_width),
                     std::max(0.0f, rect.height - stroke_width)};
    const D2D1_ROUNDED_RECT rr =
        D2D1::RoundedRect(ToD2DRect(inset), radius, radius);
    render_target_->DrawRoundedRectangle(rr, brush, stroke_width);
  }
}

void Direct2DRenderContext::FillEllipse(Point center, float radius_x,
                                        float radius_y, Color color) {
  if (!drawing_ || !render_target_) {
    return;
  }
  if (ID2D1SolidColorBrush* brush = GetBrush(color)) {
    const D2D1_ELLIPSE ellipse =
        D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius_x, radius_y);
    render_target_->FillEllipse(ellipse, brush);
  }
}

void Direct2DRenderContext::StrokeEllipse(Point center, float radius_x,
                                          float radius_y, Color color,
                                          float stroke_width) {
  if (!drawing_ || !render_target_) {
    return;
  }
  if (ID2D1SolidColorBrush* brush = GetBrush(color)) {
    const D2D1_ELLIPSE ellipse =
        D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius_x, radius_y);
    render_target_->DrawEllipse(ellipse, brush, stroke_width);
  }
}

void Direct2DRenderContext::FillPolygon(std::span<const Point> points,
                                        Color color) {
  if (!drawing_ || !render_target_ || d2d_factory_ == nullptr ||
      points.size() < 3) {
    return;
  }
  ID2D1SolidColorBrush* brush = GetBrush(color);
  if (brush == nullptr) {
    return;
  }

  Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
  if (FAILED(d2d_factory_->CreatePathGeometry(&geometry)) || !geometry) {
    return;
  }
  Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
  if (FAILED(geometry->Open(&sink)) || !sink) {
    return;
  }
  sink->BeginFigure(D2D1::Point2F(points[0].x, points[0].y),
                    D2D1_FIGURE_BEGIN_FILLED);
  for (size_t i = 1; i < points.size(); ++i) {
    sink->AddLine(D2D1::Point2F(points[i].x, points[i].y));
  }
  sink->EndFigure(D2D1_FIGURE_END_CLOSED);
  if (SUCCEEDED(sink->Close())) {
    render_target_->FillGeometry(geometry.Get(), brush);
  }
}

void Direct2DRenderContext::DrawLine(Point from, Point to, Color color,
                                     float stroke_width, LineStyle line_style) {
  if (!drawing_ || !render_target_) {
    return;
  }
  if (ID2D1SolidColorBrush* brush = GetBrush(color)) {
    render_target_->DrawLine(D2D1::Point2F(from.x, from.y),
                             D2D1::Point2F(to.x, to.y), brush, stroke_width,
                             GetStrokeStyle(line_style));
  }
}

void Direct2DRenderContext::DrawPolyline(std::span<const Point> points,
                                         Color color, float stroke_width,
                                         LineStyle line_style) {
  if (!drawing_ || !render_target_ || points.size() < 2) {
    return;
  }
  ID2D1SolidColorBrush* brush = GetBrush(color);
  if (brush == nullptr) {
    return;
  }
  ID2D1StrokeStyle* style = GetStrokeStyle(line_style);
  for (size_t i = 1; i < points.size(); ++i) {
    render_target_->DrawLine(
        D2D1::Point2F(points[i - 1].x, points[i - 1].y),
        D2D1::Point2F(points[i].x, points[i].y), brush, stroke_width, style);
  }
}

void Direct2DRenderContext::DrawString(std::string_view text, Rect bounds,
                                       const FontDesc& font, Color color,
                                       TextAlignment h_align,
                                       TextAlignment v_align,
                                       TextOverflow overflow) {
  if (!drawing_ || !render_target_ || text.empty()) {
    return;
  }
  IDWriteTextFormat* format = text_measurer_.GetOrCreateTextFormat(font);
  ID2D1SolidColorBrush* brush = GetBrush(color);
  if (format == nullptr || brush == nullptr) {
    return;
  }

  const std::wstring wide = Utf8ToWide(text);
  Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
  const HRESULT hr = dwrite_factory_->CreateTextLayout(
      wide.c_str(), static_cast<UINT32>(wide.size()), format,
      std::max(0.0f, bounds.width), std::max(0.0f, bounds.height), &layout);
  if (FAILED(hr) || !layout) {
    return;
  }

  switch (h_align) {
    case TextAlignment::kLeading:
      layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
      break;
    case TextAlignment::kCenter:
      layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
      break;
    case TextAlignment::kTrailing:
      layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
      break;
  }

  switch (v_align) {
    case TextAlignment::kLeading:
      layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
      break;
    case TextAlignment::kCenter:
      layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
      break;
    case TextAlignment::kTrailing:
      layout->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_FAR);
      break;
  }

  if (overflow != TextOverflow::kWrap) {
    layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  }
  if (overflow == TextOverflow::kEllipsis) {
    Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis_sign;
    if (SUCCEEDED(dwrite_factory_->CreateEllipsisTrimmingSign(
            format, &ellipsis_sign)) &&
        ellipsis_sign) {
      DWRITE_TRIMMING trimming{};
      trimming.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER;
      layout->SetTrimming(&trimming, ellipsis_sign.Get());
    }
  }

  render_target_->DrawTextLayout(D2D1::Point2F(bounds.x, bounds.y),
                                 layout.Get(), brush,
                                 D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void Direct2DRenderContext::ConvertRgbaToPremulBgra(
    std::span<const uint8_t> src_rgba, PixelFormat format, uint8_t* dst_bgra,
    size_t pixel_count) {
  for (size_t i = 0; i < pixel_count; ++i) {
    const size_t offset = i * 4;
    uint8_t r = src_rgba[offset + 0];
    uint8_t g = src_rgba[offset + 1];
    uint8_t b = src_rgba[offset + 2];
    const uint8_t a = src_rgba[offset + 3];

    if (format == PixelFormat::kRgba8Straight && a < 255) {
      r = static_cast<uint8_t>((static_cast<uint32_t>(r) * a + 127u) / 255u);
      g = static_cast<uint8_t>((static_cast<uint32_t>(g) * a + 127u) / 255u);
      b = static_cast<uint8_t>((static_cast<uint32_t>(b) * a + 127u) / 255u);
    }

    dst_bgra[offset + 0] = b;
    dst_bgra[offset + 1] = g;
    dst_bgra[offset + 2] = r;
    dst_bgra[offset + 3] = a;
  }
}

BitmapHandle Direct2DRenderContext::CreateBitmap(
    int width, int height, std::span<const uint8_t> rgba8, PixelFormat format) {
  if (width <= 0 || height <= 0) {
    return {};
  }
  const size_t pixel_count =
      static_cast<size_t>(width) * static_cast<size_t>(height);
  const size_t required_bytes = pixel_count * 4;
  if (rgba8.size() < required_bytes) {
    return {};
  }

  BitmapEntry entry{};
  entry.width = width;
  entry.height = height;
  entry.premul_bgra.resize(required_bytes);
  ConvertRgbaToPremulBgra(rgba8, format, entry.premul_bgra.data(), pixel_count);

  const uint64_t id = next_bitmap_id_++;
  bitmaps_.emplace(id, std::move(entry));
  return BitmapHandle{id};
}

void Direct2DRenderContext::UpdateBitmap(BitmapHandle handle,
                                         std::span<const uint8_t> rgba8,
                                         PixelFormat format) {
  auto it = bitmaps_.find(handle.id);
  if (it == bitmaps_.end()) {
    return;
  }
  BitmapEntry& entry = it->second;
  const size_t pixel_count =
      static_cast<size_t>(entry.width) * static_cast<size_t>(entry.height);
  const size_t required_bytes = pixel_count * 4;
  if (rgba8.size() < required_bytes) {
    return;
  }

  ConvertRgbaToPremulBgra(rgba8, format, entry.premul_bgra.data(), pixel_count);
  if (entry.gpu_bitmap) {
    const D2D1_RECT_U dst = D2D1::RectU(
        0, 0, static_cast<UINT32>(entry.width),
        static_cast<UINT32>(entry.height));
    entry.gpu_bitmap->CopyFromMemory(
        &dst, entry.premul_bgra.data(),
        static_cast<UINT32>(entry.width) * 4u);
  }
}

void Direct2DRenderContext::UpdateBitmapRegion(
    BitmapHandle handle, int x, int y, int width, int height,
    std::span<const uint8_t> rgba8, PixelFormat format) {
  auto it = bitmaps_.find(handle.id);
  if (it == bitmaps_.end() || width <= 0 || height <= 0) {
    return;
  }
  BitmapEntry& entry = it->second;
  if (x < 0 || y < 0 || x + width > entry.width || y + height > entry.height) {
    return;
  }
  const size_t region_pixels =
      static_cast<size_t>(width) * static_cast<size_t>(height);
  if (rgba8.size() < region_pixels * 4) {
    return;
  }

  std::vector<uint8_t> temp_bgra(region_pixels * 4);
  ConvertRgbaToPremulBgra(rgba8, format, temp_bgra.data(), region_pixels);

  const size_t dst_pitch = static_cast<size_t>(entry.width) * 4;
  const size_t row_bytes = static_cast<size_t>(width) * 4;
  for (int row = 0; row < height; ++row) {
    uint8_t* dst_row =
        entry.premul_bgra.data() + static_cast<size_t>(y + row) * dst_pitch +
        static_cast<size_t>(x) * 4;
    const uint8_t* src_row = temp_bgra.data() + static_cast<size_t>(row) * row_bytes;
    std::memcpy(dst_row, src_row, row_bytes);
  }

  if (entry.gpu_bitmap) {
    const D2D1_RECT_U dst = D2D1::RectU(
        static_cast<UINT32>(x), static_cast<UINT32>(y),
        static_cast<UINT32>(x + width), static_cast<UINT32>(y + height));
    entry.gpu_bitmap->CopyFromMemory(&dst, temp_bgra.data(),
                                     static_cast<UINT32>(row_bytes));
  }
}

void Direct2DRenderContext::DestroyBitmap(BitmapHandle handle) {
  if (!handle.IsValid()) {
    return;
  }
  bitmaps_.erase(handle.id);
}

ID2D1Bitmap* Direct2DRenderContext::EnsureGpuBitmap(BitmapEntry& entry) {
  if (entry.gpu_bitmap) {
    return entry.gpu_bitmap.Get();
  }
  if (!render_target_ || entry.width <= 0 || entry.height <= 0 ||
      entry.premul_bgra.empty()) {
    return nullptr;
  }
  const D2D1_SIZE_U size = D2D1::SizeU(static_cast<UINT32>(entry.width),
                                       static_cast<UINT32>(entry.height));
  const D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                        D2D1_ALPHA_MODE_PREMULTIPLIED));
  const HRESULT hr = render_target_->CreateBitmap(
      size, entry.premul_bgra.data(), static_cast<UINT32>(entry.width) * 4u,
      props, &entry.gpu_bitmap);
  if (FAILED(hr)) {
    return nullptr;
  }
  return entry.gpu_bitmap.Get();
}

void Direct2DRenderContext::DrawBitmap(BitmapHandle handle, Rect dst_dip,
                                       std::optional<Rect> src_px,
                                       float opacity,
                                       BitmapInterpolation interpolation) {
  if (!drawing_ || !render_target_ || !handle.IsValid()) {
    return;
  }
  auto it = bitmaps_.find(handle.id);
  if (it == bitmaps_.end()) {
    return;
  }
  ID2D1Bitmap* gpu = EnsureGpuBitmap(it->second);
  if (gpu == nullptr) {
    return;
  }

  const D2D1_BITMAP_INTERPOLATION_MODE mode =
      interpolation == BitmapInterpolation::kNearestNeighbor
          ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
          : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR;

  const D2D1_RECT_F dst_rect = ToD2DRect(dst_dip);
  if (src_px.has_value()) {
    const D2D1_RECT_F src_rect = ToD2DRect(*src_px);
    render_target_->DrawBitmap(gpu, dst_rect, std::clamp(opacity, 0.0f, 1.0f),
                               mode, &src_rect);
  } else {
    render_target_->DrawBitmap(gpu, dst_rect, std::clamp(opacity, 0.0f, 1.0f),
                               mode, nullptr);
  }
}

void Direct2DRenderContext::PushOffset(Point offset) {
  PushTransform(Transform2D::Translation(offset.x, offset.y));
}

void Direct2DRenderContext::PopOffset() { PopTransform(); }

void Direct2DRenderContext::PushTransform(const Transform2D& transform) {
  transform_stack_.push_back(current_transform_);
  current_transform_ = transform.Multiply(current_transform_);
  ApplyCurrentTransform();
}

void Direct2DRenderContext::PopTransform() {
  if (transform_stack_.empty()) {
    return;
  }
  current_transform_ = transform_stack_.back();
  transform_stack_.pop_back();
  ApplyCurrentTransform();
}

void Direct2DRenderContext::PushClip(Rect rect) {
  if (!drawing_ || !render_target_) {
    return;
  }
  render_target_->PushAxisAlignedClip(ToD2DRect(rect),
                                      D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
}

void Direct2DRenderContext::PopClip() {
  if (!drawing_ || !render_target_) {
    return;
  }
  render_target_->PopAxisAlignedClip();
}

ID2D1SolidColorBrush* Direct2DRenderContext::GetBrush(Color color) {
  if (!render_target_) {
    return nullptr;
  }
  const uint32_t key = PackColorKey(color);
  if (auto it = brush_cache_.find(key); it != brush_cache_.end()) {
    return it->second.Get();
  }
  Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
  if (FAILED(render_target_->CreateSolidColorBrush(ToD2DColor(color), &brush)) ||
      !brush) {
    return nullptr;
  }
  ID2D1SolidColorBrush* raw = brush.Get();
  brush_cache_.emplace(key, std::move(brush));
  return raw;
}

ID2D1StrokeStyle* Direct2DRenderContext::GetStrokeStyle(LineStyle line_style) {
  if (line_style != LineStyle::kDashed || d2d_factory_ == nullptr) {
    return nullptr;
  }
  if (dashed_stroke_style_) {
    return dashed_stroke_style_.Get();
  }
  const D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
      D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
      D2D1_LINE_JOIN_MITER, 10.0f, D2D1_DASH_STYLE_DASH, 0.0f);
  if (FAILED(d2d_factory_->CreateStrokeStyle(props, nullptr, 0,
                                             &dashed_stroke_style_))) {
    return nullptr;
  }
  return dashed_stroke_style_.Get();
}

void Direct2DRenderContext::ApplyCurrentTransform() {
  if (!render_target_) {
    return;
  }
  render_target_->SetTransform(D2D1::Matrix3x2F(
      current_transform_.m11, current_transform_.m12, current_transform_.m21,
      current_transform_.m22, current_transform_.dx, current_transform_.dy));
}

D2D1_COLOR_F Direct2DRenderContext::ToD2DColor(Color color) {
  return D2D1::ColorF(color.r, color.g, color.b, color.a);
}

D2D1_RECT_F Direct2DRenderContext::ToD2DRect(Rect rect) {
  return D2D1::RectF(rect.x, rect.y, rect.Right(), rect.Bottom());
}

uint32_t Direct2DRenderContext::PackColorKey(Color color) {
  auto to_byte = [](float c) -> uint32_t {
    return static_cast<uint32_t>(
        std::clamp(std::lround(c * 255.0f), 0L, 255L));
  };
  return (to_byte(color.r) << 24) | (to_byte(color.g) << 16) |
         (to_byte(color.b) << 8) | to_byte(color.a);
}

}  // namespace cppaint::win32
