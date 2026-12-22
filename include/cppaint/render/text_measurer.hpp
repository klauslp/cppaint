#pragma once

#include <string_view>

#include "cppaint/core/geometry.hpp"
#include "cppaint/core/theme.hpp"

namespace cppaint {

class ITextMeasurer {
 public:
  virtual ~ITextMeasurer() = default;

  virtual Size MeasureText(std::string_view text, const FontDesc& font,
                           float max_width) = 0;

  // Returns the character index closest to `x` DIPs from the start of `text`.
  virtual size_t HitTestTextX(std::string_view text, const FontDesc& font,
                              float x) = 0;

  // Returns the x-offset in DIPs for a caret positioned at `index` in `text`.
  virtual float MeasureCaretX(std::string_view text, const FontDesc& font,
                              size_t index) = 0;
};

// Read-only context provided during the Measure layout pass (ISP: widgets
// cannot issue draw calls while measuring).
class MeasureContext {
 public:
  MeasureContext(const Theme& theme, ITextMeasurer& text_measurer)
      : theme_(theme), text_measurer_(text_measurer) {}

  const Theme& CurrentTheme() const { return theme_; }
  ITextMeasurer& TextMeasurer() const { return text_measurer_; }

 private:
  const Theme& theme_;
  ITextMeasurer& text_measurer_;
};

}  // namespace cppaint
