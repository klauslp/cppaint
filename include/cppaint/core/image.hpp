#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace cppaint {

struct ImageData {
  int width = 0;
  int height = 0;
  std::vector<uint8_t> rgba8;  // Straight RGBA8, row-major

  bool IsValid() const {
    return width > 0 && height > 0 &&
           rgba8.size() ==
               static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
  }
};

// Loads PNG/JPEG/BMP/GIF/TIFF images via the platform imaging backend (WIC on
// Windows) with zero external runtime dependencies.
std::optional<ImageData> LoadImageFromFile(const std::filesystem::path& path);

}  // namespace cppaint
