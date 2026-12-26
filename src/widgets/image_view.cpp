#include "cppaint/widgets/image_view.hpp"

#include <algorithm>
#include <utility>

#include "cppaint/widgets/window.hpp"

namespace cppaint {

ImageView::~ImageView() { DestroyCachedBitmap(); }

void ImageView::DestroyCachedBitmap() {
  if (bitmap_.IsValid() && owner_ctx_ != nullptr && OwnerWindow() != nullptr) {
    owner_ctx_->DestroyBitmap(bitmap_);
  }
  bitmap_ = {};
  owner_ctx_ = nullptr;
}

void ImageView::SetImage(ImageData image) {
  image_ = std::move(image);
  upload_dirty_ = true;
  MarkLayoutDirty();
  MarkPaintDirty();
}

void ImageView::ClearImage() {
  image_ = {};
  DestroyCachedBitmap();
  upload_dirty_ = false;
  MarkLayoutDirty();
  MarkPaintDirty();
}

void ImageView::SetInterpolation(BitmapInterpolation interpolation) {
  if (interpolation_ == interpolation) {
    return;
  }
  interpolation_ = interpolation;
  MarkPaintDirty();
}

void ImageView::SetPreserveAspectRatio(bool preserve) {
  if (preserve_aspect_ratio_ == preserve) {
    return;
  }
  preserve_aspect_ratio_ = preserve;
  MarkPaintDirty();
}

SizeMetrics ImageView::MeasureCore(const MeasureContext& /*ctx*/,
                                   Size /*available*/) {
  const Size pref = image_.IsValid()
                        ? Size{static_cast<float>(image_.width),
                               static_cast<float>(image_.height)}
                        : Size{0.0f, 0.0f};
  return {
      .min = {0.0f, 0.0f},
      .preferred = pref,
      .max = {kUnbounded, kUnbounded},
  };
}

void ImageView::PaintSelf(IRenderContext& ctx) {
  if (!image_.IsValid()) {
    return;
  }
  if (owner_ctx_ != &ctx) {
    // Render context changed (e.g., moved to another Window); recreate handle.
    bitmap_ = {};
    owner_ctx_ = &ctx;
    upload_dirty_ = true;
  }
  if (upload_dirty_ || !bitmap_.IsValid()) {
    if (bitmap_.IsValid()) {
      ctx.DestroyBitmap(bitmap_);
    }
    bitmap_ = ctx.CreateBitmap(image_.width, image_.height, image_.rgba8,
                               PixelFormat::kRgba8Straight);
    upload_dirty_ = false;
  }
  if (!bitmap_.IsValid()) {
    return;
  }

  Rect dst = bounds_.LocalRect();
  if (preserve_aspect_ratio_ && image_.width > 0 && image_.height > 0 &&
      dst.width > 0.0f && dst.height > 0.0f) {
    const float img_aspect =
        static_cast<float>(image_.width) / static_cast<float>(image_.height);
    const float dst_aspect = dst.width / dst.height;
    if (dst_aspect > img_aspect) {
      const float new_w = dst.height * img_aspect;
      dst.x += (dst.width - new_w) * 0.5f;
      dst.width = new_w;
    } else {
      const float new_h = dst.width / img_aspect;
      dst.y += (dst.height - new_h) * 0.5f;
      dst.height = new_h;
    }
  }

  ctx.DrawBitmap(bitmap_, dst, std::nullopt, 1.0f, interpolation_);
}

}  // namespace cppaint
