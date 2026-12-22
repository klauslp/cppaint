#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "cppaint/core/geometry.hpp"

namespace cppaint {

struct Theme {
  Color bg_window{};
  Color bg_control{};
  Color bg_hover{};
  Color bg_pressed{};
  Color border{};
  Color accent{};
  Color text_primary{};
  Color text_disabled{};

  float corner_radius = 6.0f;
  float padding_x = 12.0f;
  float padding_y = 6.0f;
  float font_size = 14.0f;
  std::string font_family = "Segoe UI";

  FontDesc DefaultFont() const { return {font_family, font_size, FontWeight::kRegular}; }

  static Theme Dark();
  static Theme Light();

  // Parses flat key = value theme definitions (TOML-compatible, # comments,
  // #RRGGBB / #RRGGBBAA hex colors, floats, and quoted strings).
  static Theme LoadFromString(std::string_view content,
                              Theme base = Theme::Dark());
  static std::optional<Theme> LoadFromFile(const std::filesystem::path& path,
                                           Theme base = Theme::Dark());
};

}  // namespace cppaint
