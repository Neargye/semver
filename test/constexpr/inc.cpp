// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <semver.hpp>

using namespace semver;

// Each file in this directory is its own translation unit: the static_assert below must stay the first
// constant evaluation, because an earlier instantiation can hide first-use defects (Clang).
#if SEMVER_HAS_CONSTEXPR_OPTIONAL
static_assert([] {
  const auto v = inc(version<>{1, 2, 3, "alpha.9"}, version_change::prerelease);
  return v == version<>{1, 2, 3, "alpha.10"};
}());
// Temporaries with a dotted prerelease: GCC 12 to 15 need the loop in detail::next_identifier.
static_assert(inc(version<>{1, 2, 3, "alpha.9"}, version_change::prerelease) == version<>{1, 2, 3, "alpha.10"});
static_assert(version<>{1, 2, 3, "rc.1"} < version<>{1, 2, 3, "rc.2"} && version<>{1, 2, 3, "rc.1"} == version<>{1, 2, 3, "rc.1"});
static_assert(inc(version<>{1, 2, 3}, version_change::minor) == version<>{1, 3, 0});
static_assert(inc(version<>{1, 2, 3, "rc.1"}, version_change::patch) == version<>{1, 2, 3});
static_assert([] {
  const auto v = inc(version<>{1, 2, 3, "alpha.1"}, version_change::prerelease, "alpha");
  return v == version<>{1, 2, 3, "alpha.2"} && !inc(version<>{1, 2, 3, "beta"}, version_change::prerelease, "alpha");
}());
static_assert([] {
  const auto v = inc(version<>{1, 2, 3}, version_change::prepatch, "rc");
  const auto w = inc(version<>{1, 2, 3, "alpha.1.beta"}, version_change::prerelease);
  return v == version<>{1, 2, 4, "rc.0"} && w == version<>{1, 2, 3, "alpha.2.beta"};
}());
#endif

TEST_CASE("constexpr first use: inc") {
  CHECK(inc(version<>{1, 2, 3, "alpha.9"}, version_change::prerelease) == version<>{1, 2, 3, "alpha.10"});
  CHECK(inc(version<>{1, 2, 3}, version_change::minor) == version<>{1, 3, 0});
  CHECK(inc(version<>{1, 2, 3, "rc.1"}, version_change::patch) == version<>{1, 2, 3});
  CHECK(inc(version<>{1, 2, 3, "alpha.1"}, version_change::prerelease, "alpha") == version<>{1, 2, 3, "alpha.2"});
  CHECK(inc(version<>{1, 2, 3}, version_change::prepatch, "rc") == version<>{1, 2, 4, "rc.0"});
  CHECK(inc(version<>{1, 2, 3, "alpha.1.beta"}, version_change::prerelease) == version<>{1, 2, 3, "alpha.2.beta"});
}
