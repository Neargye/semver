// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <cstdint>
#include <string_view>
#include <semver.hpp>

using namespace semver;

// Each file in this directory is its own translation unit: the static_assert below must stay the first
// constant evaluation, because an earlier instantiation can hide first-use defects (Clang).
#if SEMVER_HAS_CONSTEXPR_RANGES
static_assert(satisfies(version<>{1, 2, 3}, ">=1.0.0 <2.0.0"));
static_assert(try_parse_range<std::uint64_t>("1.x").has_value());
static_assert([] {
  const auto v = min_version(*try_parse_range(">1.2.3-alpha"));
  return v == version<>{1, 2, 3, "alpha.0"};
}());
// Temporaries with a dotted prerelease: GCC 12 to 15 need the loop in detail::next_identifier.
static_assert(min_version(*try_parse_range(">1.2.3-alpha")) == version<>{1, 2, 3, "alpha.0"});
static_assert(satisfies(version<>{1, 2, 3, "rc.1"}, ">=1.2.3-alpha.2 <2"));
static_assert(intersects(*try_parse_range("^1"), *try_parse_range(">=1.5.0-rc.1 <1.6")));
#endif

TEST_CASE("constexpr first use: ranges") {
  CHECK(satisfies(version<>{1, 2, 3}, ">=1.0.0 <2.0.0"));
  CHECK(try_parse_range<std::uint64_t>("1.x").has_value());
  const auto range = try_parse_range(">1.2.3-alpha");
  REQUIRE(range);
  CHECK(min_version(*range) == version<>{1, 2, 3, "alpha.0"});
  const auto left = try_parse_range("^1");
  const auto right = try_parse_range(">=1.5.0-rc.1 <1.6");
  REQUIRE(left);
  REQUIRE(right);
  CHECK(intersects(*left, *right));
}
