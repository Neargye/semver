// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <array>
#include <cstdint>
#include <string_view>
#include <semver.hpp>

using namespace semver;

// Keep this static_assert the first constant evaluation: an earlier one can hide Clang first-use defects.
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
static_assert(gtr(version<>{2, 0, 0, "rc.1"}, *try_parse_range("^1 || <0.5")) && !gtr(version<>{1, 5, 0}, *try_parse_range("^1")));
static_assert(ltr(version<>{1, 2, 3}, *try_parse_range(">=1.2.4-0 <2")) && !ltr(version<>{1, 2, 3}, *try_parse_range(">2 <1")));
static_assert(subset(*try_parse_range("~1.2.3"), *try_parse_range("^1 || <0.5")) && !subset(*try_parse_range("^1"), *try_parse_range("~1.2.3")));
static_assert(satisfies(version<>{1, 9, 0}, "^1.x.x >=1.x <2.* ~*") && !satisfies(version<>{0, 0, 0}, ">*"));
static_assert(satisfies(version<>{1, 3, 0}, ">1.2 <=1.x =1") && !satisfies(version<>{1, 2, 9}, ">1.2"));
static_assert(satisfies(version<>{2, 3, 9}, "1.2.3 - 2.3 || 5 - 6") && !satisfies(version<>{2, 4, 0}, "1.2.3 - 2.3"));
static_assert(satisfies(version<>{1, 2, 9}, "~>1.2 || =3 - =4") && !satisfies(version<>{1, 3, 0}, "~=1.2 || =3 - =4"));
static_assert(satisfies(version<>{1, 2, 3}, ">=v1.2.3+build <v2") && !satisfies(version<>{1, 2, 3}, "1.2+build"));
static_assert(satisfies(version<>{1, 2, 3, "b"}, "<2 >=1.2.3-a") && !satisfies(version<>{1, 2, 3}, "1.2.3 || x.y"));
static_assert(satisfies(version<std::uint8_t>{1, 2, 3}, "1.2.3 || 255.255.255") && !satisfies(version<std::uint8_t>{1, 2, 3}, "1.2.3 || 256"));
static_assert([] {
  const std::array<version<>, 3> versions{version<>{1, 2, 3}, version<>{1, 5, 0}, version<>{2, 0, 0}};
  const auto range = *try_parse_range("^1");
  return max_satisfying(versions.begin(), versions.end(), range) == versions.begin() + 1 &&
         min_satisfying(versions.begin(), versions.end(), range) == versions.begin();
}());
#elif SEMVER_HAS_CONSTEXPR_CORE && defined(_MSC_VER) && _MSC_VER < 1930 && !defined(__clang__) && defined(__cpp_lib_optional) && \
    __cpp_lib_optional >= 202106L && defined(__cpp_lib_constexpr_vector) && __cpp_lib_constexpr_vector >= 201907L
// MSVC 2019 has the range functions constexpr with SEMVER_HAS_CONSTEXPR_RANGES 0: rejecting invalid text evaluates, as in 1.0.x.
static_assert(!satisfies(version<>{1, 2, 3}, "?") && !try_parse_range("?"));
#elif SEMVER_HAS_CONSTEXPR_CORE && defined(__clang__) && defined(_MSVC_STL_VERSION) && defined(__cpp_lib_constexpr_vector) && __cpp_lib_constexpr_vector >= 201907L
// clang-cl evaluates the range functions without std::optional, as in 1.0.x.
static_assert(satisfies(version<>{1, 2, 3}, "*") && satisfies(version<>{1, 2, 3}, "^1.2 || 3 - 4") && !satisfies(version<>{1, 2, 3}, "?"));
static_assert(!range_set<>{}.contains(version<>{1, 2, 3}));
#endif

#if SEMVER_HAS_CONSTEXPR_RANGES || (SEMVER_HAS_CONSTEXPR_OPTIONAL && defined(_GLIBCXX_DEBUG))
// Not a template: this must compile also where the range API cannot be constant-evaluated (libstdc++ before 14 with _GLIBCXX_DEBUG).
constexpr bool in_range(const version<>& v, std::string_view text) {
  return satisfies(v, text) && try_parse_range(text).has_value();
}
#else
inline bool in_range(const version<>& v, std::string_view text) {
  return satisfies(v, text) && try_parse_range(text).has_value();
}
#endif

TEST_CASE("constexpr first use: ranges") {
  CHECK(in_range(version<>{1, 2, 3}, "^1.2"));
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
  CHECK(gtr(version<>{2, 0, 0, "rc.1"}, *left));
  CHECK(ltr(version<>{1, 2, 3}, *right));
  CHECK_FALSE(subset(*right, *left));
  CHECK(subset(*right, *left, prerelease_policy::include));
  CHECK(satisfies(version<>{1, 9, 0}, "^1.x.x >=1.x <2.* ~*"));
  CHECK_FALSE(satisfies(version<>{0, 0, 0}, ">*"));
  CHECK(satisfies(version<>{1, 3, 0}, ">1.2 <=1.x =1"));
  CHECK_FALSE(satisfies(version<>{1, 2, 9}, ">1.2"));
  CHECK(satisfies(version<>{2, 3, 9}, "1.2.3 - 2.3 || 5 - 6"));
  CHECK_FALSE(satisfies(version<>{2, 4, 0}, "1.2.3 - 2.3"));
  CHECK(satisfies(version<>{1, 2, 3}, ">=v1.2.3+build <v2"));
  CHECK_FALSE(satisfies(version<>{1, 2, 3}, "1.2+build"));
  CHECK(satisfies(version<>{1, 2, 3, "b"}, "<2 >=1.2.3-a"));
  CHECK_FALSE(satisfies(version<>{1, 2, 3}, "1.2.3 || x.y"));
  CHECK(satisfies(version<std::uint8_t>{1, 2, 3}, "1.2.3 || 255.255.255"));
  CHECK_FALSE(satisfies(version<std::uint8_t>{1, 2, 3}, "1.2.3 || 256"));
}
