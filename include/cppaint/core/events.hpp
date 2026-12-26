#pragma once

#include <cstdint>

#include "cppaint/core/geometry.hpp"

namespace cppaint {

enum class EventResult {
  kIgnored,
  kHandled,
};

enum class MouseButton {
  kNone,
  kLeft,
  kRight,
  kMiddle,
};

enum class CursorType {
  kArrow,
  kHand,
  kIBeam,
  kSizeHorizontal,
  kSizeVertical,
  kCrosshair,
  kMove,
};

struct MouseEvent {
  Point position{};
  MouseButton button = MouseButton::kNone;
  bool shift = false;
  bool ctrl = false;
  bool alt = false;
  float wheel_delta = 0.0f;
  int click_count = 1;
};

struct KeyEvent {
  uint32_t key_code = 0;
  bool shift = false;
  bool ctrl = false;
  bool alt = false;
  bool repeat = false;
};

// Platform-neutral virtual key codes matching standard Windows VK_* values.
namespace key_code {
inline constexpr uint32_t kBackspace = 0x08;
inline constexpr uint32_t kTab = 0x09;
inline constexpr uint32_t kEnter = 0x0D;
inline constexpr uint32_t kEscape = 0x1B;
inline constexpr uint32_t kSpace = 0x20;
inline constexpr uint32_t kPageUp = 0x21;
inline constexpr uint32_t kPageDown = 0x22;
inline constexpr uint32_t kEnd = 0x23;
inline constexpr uint32_t kHome = 0x24;
inline constexpr uint32_t kLeft = 0x25;
inline constexpr uint32_t kUp = 0x26;
inline constexpr uint32_t kRight = 0x27;
inline constexpr uint32_t kDown = 0x28;
inline constexpr uint32_t kInsert = 0x2D;
inline constexpr uint32_t kDelete = 0x2E;
inline constexpr uint32_t kF2 = 0x71;
}  // namespace key_code

struct TextInputEvent {
  uint32_t codepoint = 0;
};

}  // namespace cppaint
