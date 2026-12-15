// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <semver.hpp>

using namespace semver;

// Keep this static_assert the first constant evaluation: an earlier one can hide Clang first-use defects.
#if SEMVER_HAS_CONSTEXPR_CORE
static_assert(version<>{1, 2, 3, "rc.1", "build.5"}.to_string() == "1.2.3-rc.1+build.5");
static_assert(diff(version<>{1, 2, 3}, version<>{1, 3, 0}) == version_change::minor);
#endif

TEST_CASE("constexpr first use: to_string and diff") {
  CHECK(version<>{1, 2, 3, "rc.1", "build.5"}.to_string() == "1.2.3-rc.1+build.5");
  CHECK(diff(version<>{1, 2, 3}, version<>{1, 3, 0}) == version_change::minor);
}
