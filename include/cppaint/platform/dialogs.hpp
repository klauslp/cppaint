#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace cppaint {

enum class MessageBoxButtons {
  kOk,
  kOkCancel,
  kYesNo,
};

enum class MessageBoxIcon {
  kNone,
  kInfo,
  kWarning,
  kError,
  kQuestion,
};

enum class MessageBoxResult {
  kOk,
  kCancel,
  kYes,
  kNo,
};

struct FileFilter {
  std::string name;     // e.g. "Theme files"
  std::string pattern;  // e.g. "*.theme" or "*.csv;*.txt"
};

}  // namespace cppaint
