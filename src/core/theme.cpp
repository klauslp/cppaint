#include "cppaint/core/theme.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <fstream>
#include <sstream>

namespace cppaint {

namespace {

std::string_view Trim(std::string_view sv) {
  while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) {
    sv.remove_prefix(1);
  }
  while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) {
    sv.remove_suffix(1);
  }
  return sv;
}

std::string_view Unquote(std::string_view sv) {
  sv = Trim(sv);
  if (sv.size() >= 2 && ((sv.front() == '"' && sv.back() == '"') ||
                         (sv.front() == '\'' && sv.back() == '\''))) {
    sv.remove_prefix(1);
    sv.remove_suffix(1);
  }
  return sv;
}

std::optional<Color> ParseHexColor(std::string_view sv) {
  sv = Unquote(sv);
  if (sv.empty() || sv.front() != '#') {
    return std::nullopt;
  }
  sv.remove_prefix(1);
  if (sv.size() != 6 && sv.size() != 8) {
    return std::nullopt;
  }
  auto parse_byte = [](std::string_view hex) -> std::optional<uint8_t> {
    unsigned int val = 0;
    const auto res = std::from_chars(hex.data(), hex.data() + hex.size(), val, 16);
    if (res.ec != std::errc{} || res.ptr != hex.data() + hex.size()) {
      return std::nullopt;
    }
    return static_cast<uint8_t>(val);
  };

  auto r = parse_byte(sv.substr(0, 2));
  auto g = parse_byte(sv.substr(2, 2));
  auto b = parse_byte(sv.substr(4, 2));
  std::optional<uint8_t> a = uint8_t{255};
  if (sv.size() == 8) {
    a = parse_byte(sv.substr(6, 2));
  }
  if (!r || !g || !b || !a) {
    return std::nullopt;
  }
  return Color::FromRgba8(*r, *g, *b, *a);
}

std::optional<float> ParseFloat(std::string_view sv) {
  sv = Trim(sv);
  try {
    return std::stof(std::string(sv));
  } catch (...) {
    return std::nullopt;
  }
}

}  // namespace

Theme Theme::Dark() {
  Theme theme;
  theme.bg_window = Color::FromRgba8(30, 30, 34);
  theme.bg_control = Color::FromRgba8(48, 48, 54);
  theme.bg_hover = Color::FromRgba8(62, 62, 70);
  theme.bg_pressed = Color::FromRgba8(38, 38, 44);
  theme.border = Color::FromRgba8(82, 82, 92);
  theme.accent = Color::FromRgba8(76, 154, 255);
  theme.text_primary = Color::FromRgba8(240, 240, 244);
  theme.text_disabled = Color::FromRgba8(130, 130, 140);
  theme.corner_radius = 6.0f;
  theme.padding_x = 12.0f;
  theme.padding_y = 6.0f;
  theme.font_size = 14.0f;
  theme.font_family = "Segoe UI";
  return theme;
}

Theme Theme::Light() {
  Theme theme;
  theme.bg_window = Color::FromRgba8(245, 246, 248);
  theme.bg_control = Color::FromRgba8(255, 255, 255);
  theme.bg_hover = Color::FromRgba8(236, 239, 244);
  theme.bg_pressed = Color::FromRgba8(220, 224, 232);
  theme.border = Color::FromRgba8(196, 200, 208);
  theme.accent = Color::FromRgba8(25, 118, 210);
  theme.text_primary = Color::FromRgba8(28, 30, 34);
  theme.text_disabled = Color::FromRgba8(148, 152, 160);
  theme.corner_radius = 6.0f;
  theme.padding_x = 12.0f;
  theme.padding_y = 6.0f;
  theme.font_size = 14.0f;
  theme.font_family = "Segoe UI";
  return theme;
}

Theme Theme::LoadFromString(std::string_view content, Theme base) {
  Theme theme = std::move(base);
  size_t pos = 0;
  while (pos < content.size()) {
    size_t nl = content.find('\n', pos);
    if (nl == std::string_view::npos) {
      nl = content.size();
    }
    std::string_view line = Trim(content.substr(pos, nl - pos));
    pos = nl + 1;

    if (line.empty() || line.front() == '#' || line.front() == '[') {
      continue;
    }

    const size_t eq = line.find('=');
    if (eq == std::string_view::npos) {
      continue;
    }

    const std::string_view key = Trim(line.substr(0, eq));
    std::string_view val = Trim(line.substr(eq + 1));

    // Strip inline comments outside quotes (avoiding '#' inside hex colors).
    if (!val.empty() && val.front() != '"' && val.front() != '\'') {
      const size_t comment = val.find(" #");
      if (comment != std::string_view::npos) {
        val = Trim(val.substr(0, comment));
      }
    }

    if (key == "bg_window") {
      if (auto c = ParseHexColor(val)) theme.bg_window = *c;
    } else if (key == "bg_control") {
      if (auto c = ParseHexColor(val)) theme.bg_control = *c;
    } else if (key == "bg_hover") {
      if (auto c = ParseHexColor(val)) theme.bg_hover = *c;
    } else if (key == "bg_pressed") {
      if (auto c = ParseHexColor(val)) theme.bg_pressed = *c;
    } else if (key == "border") {
      if (auto c = ParseHexColor(val)) theme.border = *c;
    } else if (key == "accent") {
      if (auto c = ParseHexColor(val)) theme.accent = *c;
    } else if (key == "text_primary") {
      if (auto c = ParseHexColor(val)) theme.text_primary = *c;
    } else if (key == "text_disabled") {
      if (auto c = ParseHexColor(val)) theme.text_disabled = *c;
    } else if (key == "corner_radius") {
      if (auto f = ParseFloat(val)) theme.corner_radius = *f;
    } else if (key == "padding_x") {
      if (auto f = ParseFloat(val)) theme.padding_x = *f;
    } else if (key == "padding_y") {
      if (auto f = ParseFloat(val)) theme.padding_y = *f;
    } else if (key == "font_size") {
      if (auto f = ParseFloat(val)) theme.font_size = *f;
    } else if (key == "font_family") {
      const std::string_view unq = Unquote(val);
      if (!unq.empty()) {
        theme.font_family = std::string(unq);
      }
    } else if (key == "surface_gloss") {
      if (auto f = ParseFloat(val)) {
        theme.surface.gloss_alpha = std::clamp(*f, 0.0f, 1.0f);
      }
    } else if (key == "surface_gradient") {
      if (auto f = ParseFloat(val)) {
        theme.surface.gradient_strength = std::clamp(*f, 0.0f, 1.0f);
      }
    } else if (key == "shadow_alpha") {
      if (auto f = ParseFloat(val)) {
        theme.surface.shadow_alpha = std::clamp(*f, 0.0f, 1.0f);
      }
    } else if (key == "shadow_offset_y") {
      if (auto f = ParseFloat(val)) {
        theme.surface.shadow_offset_y = std::clamp(*f, 0.0f, 24.0f);
      }
    } else if (key == "border_width") {
      if (auto f = ParseFloat(val)) {
        theme.surface.border_width = std::clamp(*f, 0.0f, 8.0f);
      }
    }
  }
  return theme;
}

std::optional<Theme> Theme::LoadFromFile(const std::filesystem::path& path,
                                         Theme base) {
  std::ifstream file(path);
  if (!file.is_open()) {
    return std::nullopt;
  }
  std::ostringstream ss;
  ss << file.rdbuf();
  return LoadFromString(ss.str(), std::move(base));
}

}  // namespace cppaint
