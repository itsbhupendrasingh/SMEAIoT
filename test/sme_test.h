#pragma once
// A tiny test runner (no extra libraries needed): TEST(name) { CHECK(...); }

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace fake { void reset(); }

struct SmeTest {
  const char* name;
  std::function<void()> fn;
};

inline std::vector<SmeTest>& sme_tests() {
  static std::vector<SmeTest> t;
  return t;
}

inline int& sme_failures() {
  static int f = 0;
  return f;
}

inline bool& sme_current_failed() {
  static bool f = false;
  return f;
}

struct SmeTestReg {
  SmeTestReg(const char* n, std::function<void()> f) { sme_tests().push_back({n, f}); }
};

#define SME_CAT2(a, b) a##b
#define SME_CAT(a, b) SME_CAT2(a, b)
#define TEST(name)                                                         \
  static void SME_CAT(sme_test_fn_, __LINE__)();                           \
  static SmeTestReg SME_CAT(sme_test_reg_, __LINE__)(name, SME_CAT(sme_test_fn_, __LINE__)); \
  static void SME_CAT(sme_test_fn_, __LINE__)()

#define CHECK(cond)                                                        \
  do {                                                                     \
    if (!(cond)) {                                                         \
      std::printf("    FAILED  %s:%d  %s\n", __FILE__, __LINE__, #cond);   \
      sme_current_failed() = true;                                         \
    }                                                                      \
  } while (0)

#define CHECK_EQ(a, b)                                                     \
  do {                                                                     \
    auto _va = (a);                                                        \
    auto _vb = (b);                                                        \
    if (!(_va == _vb)) {                                                   \
      std::printf("    FAILED  %s:%d  %s == %s\n", __FILE__, __LINE__, #a, #b); \
      sme_current_failed() = true;                                         \
    }                                                                      \
  } while (0)

inline int sme_run_all(const char* suite) {
  int passed = 0;
  for (const SmeTest& t : sme_tests()) {
    fake::reset();
    sme_current_failed() = false;
    t.fn();
    if (sme_current_failed()) {
      sme_failures()++;
      std::printf("  FAIL  %s\n", t.name);
    } else {
      passed++;
    }
  }
  std::printf("%s: %d passed, %d failed\n", suite, passed, sme_failures());
  return sme_failures() == 0 ? 0 : 1;
}
