#pragma once

#include <string>
#include <string_view>

#include "cppaint/render/render_context.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class Label : public Widget {
 public:
  Label() = default;
  explicit Label(std::string text);

  void SetText(std::string text);
  std::string_view Text() const { return text_; }

  void SetTextAlignment(TextAlignment align);
  void SetWordWrap(bool wrap);

  bool IsHeightForWidth() const override { return word_wrap_; }

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  std::string text_;
  TextAlignment text_align_ = TextAlignment::kLeading;
  bool word_wrap_ = true;
};

}  // namespace cppaint
