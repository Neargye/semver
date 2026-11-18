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
static_assert(try_make<std::uint8_t>(1, 2, 3, "rc.1")->prerelease_tag() == "rc.1");
static_assert(!try_make<std::uint8_t>(1, 2, 256) && !try_make(1, 2, 3, "01"));
#endif
// MSVC 2019 has these functions constexpr with SEMVER_HAS_CONSTEXPR_OPTIONAL 0: calls that assign no version
// evaluate there, as in 1.0.x.
#if SEMVER_HAS_CONSTEXPR_OPTIONAL || (SEMVER_HAS_CONSTEXPR_CORE && defined(_MSC_VER) && _MSC_VER < 1930 && !defined(__clang__) && \
                                     defined(__cpp_lib_optional) && __cpp_lib_optional >= 202106L)
static_assert(*coerce("v2.3") == version<>{2, 3, 0});
static_assert(*coerce("pkg@v2.3 and 4", coerce_mode::search) == version<>{2, 3, 0} && !coerce("pkg@v2.3", coerce_mode::start));
static_assert([] {
  const auto v = coerce<std::uint8_t>("01.07.02-alpha+b");
  return v && v->minor() == 7 && v->prerelease_tag() == "alpha" && v->build_metadata() == "b";
}());
static_assert(!try_parse("1.2") && !clean("1.2") && !try_make<std::uint8_t>(1, 2, 256));
static_assert(!inc(version<std::uint8_t>{255, 0, 0}, version_change::major));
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
