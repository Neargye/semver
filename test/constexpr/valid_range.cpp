// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <cstdint>
#include <semver.hpp>

using namespace semver;

// Keep this static_assert the first constant evaluation: an earlier one can hide Clang first-use defects.
#if SEMVER_HAS_CONSTEXPR_RANGES
static_assert(valid_range(">=1.2 <2 || ^3.0.0-rc.1"));
static_assert(!valid_range("") && !valid_range("1.2.3 ||") && !valid_range("!=1.2"));
static_assert(valid_range<std::uint8_t>(">=255") && !valid_range<std::uint8_t>("^255"));
#endif

TEST_CASE("constexpr first use: valid_range") {
  CHECK(valid_range(">=1.2 <2 || ^3.0.0-rc.1"));
  CHECK_FALSE(valid_range("1.2.3 ||"));
  CHECK_FALSE(valid_range<std::uint8_t>("^255"));
}
