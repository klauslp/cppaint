#pragma once

#include <windows.h>

namespace cppaint::win32 {

// Creates a crisp, anti-aliased default cppaint logo HICON at the requested
// pixel size (e.g., 16 for title bar, 32 for taskbar). Caller owns the HICON.
HICON CreateDefaultAppIcon(int size);

}  // namespace cppaint::win32
