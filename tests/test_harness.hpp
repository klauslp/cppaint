#pragma once

#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace cppaint::test {

struct TestCase {
  std::string name;
  std::function<void()> fn;
};

inline std::vector<TestCase>& Registry() {
  static std::vector<TestCase> cases;
  return cases;
}

struct Registrar {
  Registrar(std::string name, std::function<void()> fn) {
    Registry().push_back({std::move(name), std::move(fn)});
  }
};

inline void Fail(const char* expr, const char* file, int line) {
  std::ostringstream oss;
  oss << file << ":" << line << ": assertion failed: " << expr;
  throw std::runtime_error(oss.str());
}

inline bool NearlyEqual(float a, float b, float eps = 0.01f) {
  return std::fabs(a - b) <= eps;
}

}  // namespace cppaint::test

#define CPPAINT_TEST(name)                                                 \
  static void Test_##name();                                               \
  static ::cppaint::test::Registrar kReg_##name(#name, &Test_##name);      \
  static void Test_##name()

#define CPPAINT_EXPECT_TRUE(expr)                                          \
  do {                                                                     \
    if (!(expr)) {                                                         \
      ::cppaint::test::Fail(#expr, __FILE__, __LINE__);                    \
    }                                                                      \
  } while (false)

#define CPPAINT_EXPECT_EQ(a, b)                                            \
  do {                                                                     \
    if (!((a) == (b))) {                                                   \
      ::cppaint::test::Fail(#a " == " #b, __FILE__, __LINE__);             \
    }                                                                      \
  } while (false)

#define CPPAINT_EXPECT_NEAR(a, b, eps)                                     \
  do {                                                                     \
    if (!::cppaint::test::NearlyEqual((a), (b), (eps))) {                  \
      ::cppaint::test::Fail(#a " ~= " #b, __FILE__, __LINE__);             \
    }                                                                      \
  } while (false)
