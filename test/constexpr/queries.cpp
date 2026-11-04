// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <semver.hpp>

using namespace semver;

// Each file in this directory is its own translation unit: the static_assert below must stay the first
// constant evaluation, because an earlier instantiation can hide first-use defects (Clang).
#if SEMVER_HAS_CONSTEXPR_OPTIONAL
static_assert(try_parse("1.2.3-beta")->is_prerelease());
static_assert(*clean("  =v1.2.3  ") == version<>{1, 2, 3});
static_assert(*coerce("v2.3") == version<>{2, 3, 0});
#endif

TEST_CASE("constexpr first use: try_parse, clean and coerce") {
  const auto parsed = try_parse("1.2.3-beta");
  REQUIRE(parsed);
  CHECK(parsed->is_prerelease());
  const auto cleaned = clean("  =v1.2.3  ");
  REQUIRE(cleaned);
  CHECK(*cleaned == version<>{1, 2, 3});
  const auto coerced = coerce("v2.3");
  REQUIRE(coerced);
  CHECK(*coerced == version<>{2, 3, 0});
}
