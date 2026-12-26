#pragma once

#include "cppaint/core/image.hpp"
#include "cppaint/render/render_context.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class ImageView : public Widget {
 public:
  ImageView() = default;
  ~ImageView() override;

  void SetImage(ImageData image);
  void ClearImage();
  const ImageData& Image() const { return image_; }

  void SetInterpolation(BitmapInterpolation interpolation);
  void SetPreserveAspectRatio(bool preserve);

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  void DestroyCachedBitmap();

  ImageData image_{};
  BitmapHandle bitmap_{};
  IRenderContext* owner_ctx_ = nullptr;
  bool upload_dirty_ = false;
  BitmapInterpolation interpolation_ = BitmapInterpolation::kLinear;
  bool preserve_aspect_ratio_ = true;
};

}  // namespace cppaint
