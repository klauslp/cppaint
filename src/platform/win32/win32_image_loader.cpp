#include "cppaint/core/image.hpp"

#include <wincodec.h>
#include <windows.h>
#include <wrl/client.h>

namespace cppaint {

std::optional<ImageData> LoadImageFromFile(const std::filesystem::path& path) {
  if (path.empty()) {
    return std::nullopt;
  }

  const HRESULT com_hr = CoInitializeEx(
      nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  const bool should_uninit = SUCCEEDED(com_hr);

  std::optional<ImageData> result;
  {
    Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
    HRESULT hr = CoCreateInstance(
        CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));

    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
    if (SUCCEEDED(hr) && factory) {
      hr = factory->CreateDecoderFromFilename(
          path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
          &decoder);
    }

    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (SUCCEEDED(hr) && decoder) {
      hr = decoder->GetFrame(0, &frame);
    }

    Microsoft::WRL::ComPtr<IWICFormatConverter> converter;
    if (SUCCEEDED(hr) && frame) {
      hr = factory->CreateFormatConverter(&converter);
    }

    if (SUCCEEDED(hr) && converter) {
      hr = converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
                                 WICBitmapDitherTypeNone, nullptr, 0.0,
                                 WICBitmapPaletteTypeCustom);
    }

    UINT width = 0;
    UINT height = 0;
    if (SUCCEEDED(hr) && converter) {
      hr = converter->GetSize(&width, &height);
    }

    if (SUCCEEDED(hr) && width > 0 && height > 0) {
      const UINT stride = width * 4u;
      const UINT buffer_size = stride * height;
      ImageData data{};
      data.width = static_cast<int>(width);
      data.height = static_cast<int>(height);
      data.rgba8.resize(buffer_size);
      if (SUCCEEDED(converter->CopyPixels(nullptr, stride, buffer_size,
                                          data.rgba8.data()))) {
        result = std::move(data);
      }
    }
  }

  if (should_uninit) {
    CoUninitialize();
  }
  return result;
}

}  // namespace cppaint
