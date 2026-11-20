// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <cstdint>
#include <system_error>
#include <semver.hpp>

using namespace semver;

// Each file in this directory is its own translation unit: the static_assert below must stay the first
// constant evaluation, because an earlier instantiation can hide first-use defects (Clang).
#if SEMVER_HAS_CONSTEXPR_CORE
static_assert(diagnose<std::uint8_t>("1.2.256").reason == parse_error::overflow && diagnose<std::uint8_t>("1.2.256").position == 6);
static_assert(diagnose("1.2.3-01").position == 6 && diagnose("1.2.3") && diagnose("1.2").message() == "unexpected end of input");
static_assert(diagnose(" v1.2.3").hint == parse_hint::use_clean && diagnose("1.2").hint_message() == "try semver::coerce");
static_assert(diagnose(std::string{"1.2-a+b"}).hint == parse_hint::use_coerce);
#endif
#if SEMVER_HAS_CONSTEXPR_RANGES
static_assert(diagnose_range<std::uint8_t, std::uint16_t, std::uint64_t>("^1.2 || >=256").reason == parse_error::overflow);
static_assert(diagnose_range<std::uint8_t>("^255").hint == parse_hint::wider_type);
static_assert(diagnose_range("1 - >=2").position == 4 && diagnose_range("1.2.3 || 2").position == 10 && diagnose_range("!=1.2").code() == std::errc::invalid_argument);
#endif

TEST_CASE("constexpr first use: diagnose") {
  CHECK(diagnose<std::uint8_t>("1.2.256").reason == parse_error::overflow);
  CHECK(diagnose<std::uint8_t>("1.2.256").position == 6);
  CHECK(diagnose("1.2.3-01").position == 6);
  CHECK(diagnose("1.2").message() == "unexpected end of input");
  CHECK(diagnose(" v1.2.3").hint == parse_hint::use_clean);
  CHECK(diagnose_range<std::uint8_t>("^255").hint == parse_hint::wider_type);
  CHECK(diagnose_range<std::uint8_t, std::uint16_t, std::uint64_t>("^1.2 || >=256").reason == parse_error::overflow);
  CHECK(diagnose_range("1 - >=2").position == 4);
  CHECK(diagnose_range("1.2.3 || 2").position == 10);
}
