#include <exception>
#include <iostream>
#include <string_view>

#include "test_harness.hpp"

int main(int argc, char* argv[]) {
  bool list_only = false;
  std::string_view filter;

  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    if (arg == "--list") {
      list_only = true;
    } else if (arg == "--filter" && i + 1 < argc) {
      filter = argv[++i];
    }
  }

  if (list_only) {
    for (const auto& tc : cppaint::test::Registry()) {
      std::cout << tc.name << "\n";
    }
    return 0;
  }

  int passed = 0;
  int failed = 0;

  for (const auto& tc : cppaint::test::Registry()) {
    if (!filter.empty() && tc.name != filter) {
      continue;
    }
    try {
      tc.fn();
      ++passed;
      std::cout << "[PASS] " << tc.name << "\n";
    } catch (const std::exception& ex) {
      ++failed;
      std::cerr << "[FAIL] " << tc.name << ": " << ex.what() << "\n";
    }
  }

  if (!filter.empty() && passed == 0 && failed == 0) {
    std::cerr << "No test matched filter: " << filter << "\n";
    return 1;
  }

  std::cout << "\nSummary: " << passed << " passed, " << failed << " failed.\n";
  return failed == 0 ? 0 : 1;
}
