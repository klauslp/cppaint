#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "cppaint/core/geometry.hpp"

namespace cppaint {

struct SurfaceTokens {
  float gloss_alpha = 0.0f;        // 0.0 = flat, e.g. 0.14 = soft top gloss
  float gradient_strength = 0.0f;  // 0.0 = solid, e.g. 0.12 = light top / dark bottom
  float shadow_alpha = 0.0f;       // 0.0 = none, e.g. 0.30 = drop shadow
  float shadow_offset_y = 2.0f;
  float border_width = 1.0f;

  constexpr bool operator==(const SurfaceTokens&) const = default;
};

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
  SurfaceTokens surface{};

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
