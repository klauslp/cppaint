#include "win32_render_context.hpp"

#include <algorithm>
#include <cmath>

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
  render_target_.Reset();
}

void Direct2DRenderContext::BeginDraw(Size /*viewport_dip*/) {
  if (!EnsureRenderTarget()) {
    drawing_ = false;
    return;
  }
  offset_stack_.clear();
  current_offset_ = {0.0f, 0.0f};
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

void Direct2DRenderContext::StrokeRect(Rect rect, Color color,
                                       float stroke_width) {
  if (!drawing_ || !render_target_) {
    return;
  }
  if (ID2D1SolidColorBrush* brush = GetBrush(color)) {
    const float half = stroke_width * 0.5f;
    const Rect inset{rect.x + half, rect.y + half,
                     std::max(0.0f, rect.width - stroke_width),
                     std::max(0.0f, rect.height - stroke_width)};
    render_target_->DrawRectangle(ToD2DRect(inset), brush, stroke_width);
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

void Direct2DRenderContext::DrawLine(Point from, Point to, Color color,
                                     float stroke_width) {
  if (!drawing_ || !render_target_) {
    return;
  }
  if (ID2D1SolidColorBrush* brush = GetBrush(color)) {
    render_target_->DrawLine(D2D1::Point2F(from.x, from.y),
                             D2D1::Point2F(to.x, to.y), brush, stroke_width);
  }
}

void Direct2DRenderContext::DrawPolyline(std::span<const Point> points,
                                         Color color, float stroke_width) {
  if (!drawing_ || !render_target_ || points.size() < 2) {
    return;
  }
  ID2D1SolidColorBrush* brush = GetBrush(color);
  if (brush == nullptr) {
    return;
  }
  for (size_t i = 1; i < points.size(); ++i) {
    render_target_->DrawLine(
        D2D1::Point2F(points[i - 1].x, points[i - 1].y),
        D2D1::Point2F(points[i].x, points[i].y), brush, stroke_width);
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

void Direct2DRenderContext::PushOffset(Point offset) {
  offset_stack_.push_back(current_offset_);
  current_offset_ = current_offset_ + offset;
  ApplyCurrentTransform();
}

void Direct2DRenderContext::PopOffset() {
  if (offset_stack_.empty()) {
    return;
  }
  current_offset_ = offset_stack_.back();
  offset_stack_.pop_back();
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

void Direct2DRenderContext::ApplyCurrentTransform() {
  if (!render_target_) {
    return;
  }
  render_target_->SetTransform(
      D2D1::Matrix3x2F::Translation(current_offset_.x, current_offset_.y));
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
