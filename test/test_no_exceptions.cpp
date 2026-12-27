// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

// The final error must take exactly the selected path: std::abort(), a hook that aborts, or a throwing hook.
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>

// Set right before the expected error: an earlier error fails the test.
volatile std::sig_atomic_t semver_test_expect_error = 0;

#if defined(SEMVER_TEST_THROW_HOOK)
int semver_test_errors = 0;
[[noreturn]] void semver_test_on_error(const char* msg) {
  std::puts(msg);
  std::fflush(stdout);
  // The first statement of the handler must have run exactly once, for this error only.
  std::_Exit(semver_test_expect_error && semver_test_errors == 1 && std::strcmp(msg, "semver: invalid version") == 0 ? 0 : 3);
}
// Two statements, as a handler from 0.3.1 may be: every library call site must expand it as one statement.
#  define SEMVER_THROW(msg) ++semver_test_errors; semver_test_on_error(msg)
#elif defined(SEMVER_TEST_THROWING_HOOK)
struct semver_test_error {
  const char* msg;
};
#  define SEMVER_THROW(msg) throw semver_test_error{msg}
#endif

#include <semver.hpp>
#include <functional>
#include <sstream>
#include <string>

extern "C" void semver_test_on_abort(int) {
#if defined(SEMVER_TEST_THROW_HOOK) || defined(SEMVER_TEST_THROWING_HOOK)
  std::_Exit(4);
#else
  std::_Exit(semver_test_expect_error ? 0 : 3);
#endif
}

int main() {
#if defined(_MSC_VER)
  // The debug CRT reports abort() in a dialog before raising SIGABRT.
  _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
  std::signal(SIGABRT, semver_test_on_abort);
  // An uncaught exception also ends in abort(): fail before that.
  std::set_terminate([] { std::_Exit(5); });
  // Every throwing function is instantiated. The result-returning API reports errors without the handler.
  semver::version<> v;
  if (!semver::parse("1.2.3-rc.1+ci", v) || semver::try_parse("1.2.x") || semver::valid("01.2.3")) return 1;
  if (!semver::satisfies(v, ">=1.2.3-rc <2.0.0") || semver::satisfies(v, "?") || !semver::try_parse_range("^1.2 || 2.x")) return 1;
  if (semver::from_string("1.2.3").to_string() != "1.2.3") return 1;
  if (semver::version<std::uint8_t>{1, 2, 3, "rc", "b"}.bump_major().to_string() != "2.0.0") return 1;
  if (semver::version<>{1, 2, 3}.bump_minor().bump_patch().to_string() != "1.3.1") return 1;
  if (!semver::coerce("v1.2") || !semver::clean(" 1.2.3 ") || !semver::inc(v, semver::version_change::minor)) return 1;
  if (semver::try_make<std::uint8_t>(1, 2, 300) || semver::try_make(1, 2, 3, "01") || !semver::try_make(1, 2, 3, "rc")) return 1;
  semver::range_set<> rs;
  if (!semver::parse(">=1.2.0 <2.0.0", rs) || !semver::min_version(rs) || !semver::intersects(rs, rs)) return 1;
  std::ostringstream out;
  out << v;
  if (out.str() != "1.2.3-rc.1+ci" || std::hash<semver::version<>>{}(v) != std::hash<semver::version<>>{}(semver::version<>{1, 2, 3, "rc.1"})) return 1;
  if (semver::diagnose("1.2").reason != semver::parse_error::unexpected_end) return 1;

  std::fflush(stdout);
  semver_test_expect_error = 1;
#if defined(SEMVER_TEST_THROWING_HOOK)
  // Every group of throwing functions reports through the hook.
  const auto reports = [](auto call, const char* expected) {
    try {
      call();
    } catch (const semver_test_error& e) {
      return std::strcmp(e.msg, expected) == 0;
    }
    return false;
  };
  using small = semver::version<std::uint8_t>;
  return reports([] { (void)semver::from_string("1.2.x"); }, "semver: invalid version") &&
         reports([] { (void)small{256, 0, 0}; }, "semver: major out of range") &&
         reports([] { (void)small{0, 256, 0}; }, "semver: minor out of range") &&
         reports([] { (void)small{0, 0, 256}; }, "semver: patch out of range") &&
         reports([] { (void)small{1, 2, 3, "01"}; }, "semver: invalid prerelease identifier") &&
         reports([] { (void)small{1, 2, 3, "", "a+b"}; }, "semver: invalid build metadata") &&
         reports([] { (void)small{255, 0, 0}.bump_major(); }, "semver: bump_major overflow") &&
         reports([] { (void)small{0, 255, 0}.bump_minor(); }, "semver: bump_minor overflow") &&
         reports([] { (void)small{0, 0, 255}.bump_patch(); }, "semver: bump_patch overflow") ? 0 : 3;
#else
  (void)semver::from_string("1.2.x");
  return 2;
#endif
}
