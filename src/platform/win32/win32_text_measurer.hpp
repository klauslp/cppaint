#pragma once

#include <dwrite.h>
#include <wrl/client.h>

#include <string>
#include <unordered_map>

#include "cppaint/render/text_measurer.hpp"

namespace cppaint::win32 {

class DirectWriteTextMeasurer : public ITextMeasurer {
 public:
  explicit DirectWriteTextMeasurer(IDWriteFactory* dwrite_factory);
  ~DirectWriteTextMeasurer() override = default;

  Size MeasureText(std::string_view text, const FontDesc& font,
                   float max_width) override;
  size_t HitTestTextX(std::string_view text, const FontDesc& font,
                      float x) override;
  float MeasureCaretX(std::string_view text, const FontDesc& font,
                      size_t index) override;

  IDWriteTextFormat* GetOrCreateTextFormat(const FontDesc& font);

 private:
  static std::string MakeFontKey(const FontDesc& font);
  static DWRITE_FONT_WEIGHT ToDWriteWeight(FontWeight weight);

  IDWriteFactory* dwrite_factory_ = nullptr;
  std::unordered_map<std::string, Microsoft::WRL::ComPtr<IDWriteTextFormat>>
      format_cache_;
};

}  // namespace cppaint::win32
