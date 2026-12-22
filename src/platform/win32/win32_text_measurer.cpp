#include "win32_text_measurer.hpp"

#include <cmath>
#include <limits>

#include "win32_utf8.hpp"

namespace cppaint::win32 {

DirectWriteTextMeasurer::DirectWriteTextMeasurer(IDWriteFactory* dwrite_factory)
    : dwrite_factory_(dwrite_factory) {}

std::string DirectWriteTextMeasurer::MakeFontKey(const FontDesc& font) {
  return font.family + "|" + std::to_string(static_cast<int>(font.size * 10)) +
         "|" + std::to_string(static_cast<int>(font.weight));
}

DWRITE_FONT_WEIGHT DirectWriteTextMeasurer::ToDWriteWeight(FontWeight weight) {
  switch (weight) {
    case FontWeight::kRegular:
      return DWRITE_FONT_WEIGHT_REGULAR;
    case FontWeight::kMedium:
      return DWRITE_FONT_WEIGHT_MEDIUM;
    case FontWeight::kSemiBold:
      return DWRITE_FONT_WEIGHT_SEMI_BOLD;
    case FontWeight::kBold:
      return DWRITE_FONT_WEIGHT_BOLD;
  }
  return DWRITE_FONT_WEIGHT_REGULAR;
}

IDWriteTextFormat* DirectWriteTextMeasurer::GetOrCreateTextFormat(
    const FontDesc& font) {
  const std::string key = MakeFontKey(font);
  if (auto it = format_cache_.find(key); it != format_cache_.end()) {
    return it->second.Get();
  }

  const std::wstring family_wide = Utf8ToWide(font.family);
  Microsoft::WRL::ComPtr<IDWriteTextFormat> format;
  const HRESULT hr = dwrite_factory_->CreateTextFormat(
      family_wide.c_str(), nullptr, ToDWriteWeight(font.weight),
      DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, font.size, L"",
      &format);
  if (FAILED(hr) || !format) {
    return nullptr;
  }

  IDWriteTextFormat* raw = format.Get();
  format_cache_.emplace(key, std::move(format));
  return raw;
}

Size DirectWriteTextMeasurer::MeasureText(std::string_view text,
                                          const FontDesc& font,
                                          float max_width) {
  IDWriteTextFormat* format = GetOrCreateTextFormat(font);
  if (format == nullptr) {
    return {};
  }

  const std::wstring wide = Utf8ToWide(text);
  const float layout_max_w =
      std::isfinite(max_width) ? max_width : std::numeric_limits<float>::max();

  Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
  const HRESULT hr = dwrite_factory_->CreateTextLayout(
      wide.c_str(), static_cast<UINT32>(wide.size()), format, layout_max_w,
      std::numeric_limits<float>::max(), &layout);
  if (FAILED(hr) || !layout) {
    return {};
  }

  DWRITE_TEXT_METRICS metrics{};
  if (FAILED(layout->GetMetrics(&metrics))) {
    return {};
  }

  return {
      std::ceil(metrics.widthIncludingTrailingWhitespace),
      std::ceil(metrics.height),
  };
}

size_t DirectWriteTextMeasurer::HitTestTextX(std::string_view text,
                                             const FontDesc& font, float x) {
  if (text.empty() || x <= 0.0f) {
    return 0;
  }
  IDWriteTextFormat* format = GetOrCreateTextFormat(font);
  if (format == nullptr) {
    return 0;
  }

  const std::wstring wide = Utf8ToWide(text);
  Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
  const HRESULT hr = dwrite_factory_->CreateTextLayout(
      wide.c_str(), static_cast<UINT32>(wide.size()), format,
      std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
      &layout);
  if (FAILED(hr) || !layout) {
    return 0;
  }

  BOOL is_trailing = FALSE;
  BOOL is_inside = FALSE;
  DWRITE_HIT_TEST_METRICS metrics{};
  if (FAILED(layout->HitTestPoint(x, 0.0f, &is_trailing, &is_inside, &metrics))) {
    return 0;
  }
  const size_t wide_index =
      static_cast<size_t>(metrics.textPosition) + (is_trailing ? 1u : 0u);
  const size_t clamped_wide = std::min(wide_index, wide.size());
  return WideToUtf8(std::wstring_view(wide.data(), clamped_wide)).size();
}

float DirectWriteTextMeasurer::MeasureCaretX(std::string_view text,
                                             const FontDesc& font,
                                             size_t index) {
  if (text.empty() || index == 0) {
    return 0.0f;
  }
  IDWriteTextFormat* format = GetOrCreateTextFormat(font);
  if (format == nullptr) {
    return 0.0f;
  }

  const size_t clamped = std::min(index, text.size());
  const std::wstring prefix_wide = Utf8ToWide(text.substr(0, clamped));
  const std::wstring full_wide = Utf8ToWide(text);

  Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
  const HRESULT hr = dwrite_factory_->CreateTextLayout(
      full_wide.c_str(), static_cast<UINT32>(full_wide.size()), format,
      std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
      &layout);
  if (FAILED(hr) || !layout) {
    return 0.0f;
  }

  FLOAT caret_x = 0.0f;
  FLOAT caret_y = 0.0f;
  DWRITE_HIT_TEST_METRICS metrics{};
  if (FAILED(layout->HitTestTextPosition(
          static_cast<UINT32>(prefix_wide.size()), FALSE, &caret_x, &caret_y,
          &metrics))) {
    return 0.0f;
  }
  return caret_x;
}

}  // namespace cppaint::win32
