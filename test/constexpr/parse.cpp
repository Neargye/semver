// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <semver.hpp>

using namespace semver;

// Each file in this directory is its own translation unit: the static_assert below must stay the first
// constant evaluation, because an earlier instantiation can hide first-use defects (Clang).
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
