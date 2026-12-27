// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <semver.hpp>

using namespace semver;

// Keep this static_assert the first constant evaluation: an earlier one can hide Clang first-use defects.
#if SEMVER_HAS_CONSTEXPR_CORE
static_assert([] {
  version<> v;
  return parse("1.2.3-rc.1+build.5", v) && v.minor() == 2 && v.prerelease_tag() == "rc.1" && v.build_metadata() == "build.5";
}());
static_assert([] {
  version<> v;
  constexpr char text[] = "1.2.3-rc.1 tail";
  const auto result = from_chars(text, text + sizeof(text) - 1, v);
  return result && result.ptr == text + 10 && v.patch() == 3;
}());
static_assert(valid("1.0.0-alpha+001") && !valid("01.0.0"));
// Reparsing into long tags, a tag of the output as input, and an unchanged output after failure.
static_assert([] {
  version<> v{4, 5, 6, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "1.2.3-rc.1"};
  if (!parse(v.build_metadata(), v) || v.major() != 1 || v.prerelease_tag() != "rc.1" || !v.build_metadata().empty())
    return false;
  if (parse("01.2.3", v) || v.patch() != 3 || v.prerelease_tag() != "rc.1")
    return false;
  version<> w{4, 5, 6, "1.2.3-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", "keep"};
  const auto text = w.prerelease_tag();
  const auto result = from_chars(text.data(), text.data() + text.size(), w);
  return result && w.minor() == 2 && w.prerelease_tag() == "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb" && w.build_metadata().empty();
}());
// Functions of version that no other file here evaluates.
static_assert([] {
  const version<> a{1, 2, 3, "rc.1", "a"}, b{1, 2, 3, "rc.2", "b"};
  return a != b && a < b && a <= b && b > a && b >= a && compare(a, b) == -1 && compare_with_build(a, b) == -1 &&
         a.has_build_metadata() && a.bump_major() == from_string("2.0.0") && !a.without_prerelease().is_prerelease() &&
         !a.without_build_metadata().has_build_metadata();
}());
#endif

TEST_CASE("constexpr first use: parse and from_chars") {
  version<> v;
  CHECK(parse("1.2.3-rc.1+build.5", v));
  CHECK(v.prerelease_tag() == "rc.1");

  constexpr char text[] = "1.2.3-rc.1 tail";
  const auto result = from_chars(text, text + sizeof(text) - 1, v);
  CHECK(result);
  CHECK(result.ptr == text + 10);
  CHECK(valid("1.0.0-alpha+001"));
  CHECK_FALSE(valid("01.0.0"));
}
