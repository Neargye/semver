// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <semver.hpp>

using namespace semver;

// Each file in this directory is its own translation unit: the static_assert below must stay the first
// constant evaluation, because an earlier instantiation can hide first-use defects (Clang).
#if SEMVER_HAS_CONSTEXPR_RANGES
static_assert([] {
  char buf[40] = {};
  const auto range = try_parse_range<std::uint8_t, std::uint16_t, std::uint64_t>("0.2.3 - 0.2 || 1.2 - 2");
  const auto result = to_chars(buf, buf + sizeof(buf), *range);
  return std::string_view{buf, static_cast<std::size_t>(result.ptr - buf)} == "0.2.3 - 0.2 || >=1.2 <3.0.0-0";
}());
static_assert([] {
  const auto range = try_parse_range("1.2.3 - 2 || >*");
  return range->to_string() == "1.2.3 - 2 || <0.0.0-0" && range_set<>{}.to_string() == "<0.0.0-0";
}());
static_assert([] {
  char buf[4] = {'#', '#', '#', '#'};
  const auto range = try_parse_range("1.2.3");
  const auto short_buffer = to_chars(buf, buf + 4, *range);
  const auto reversed = to_chars(buf + 4, buf, *range);
  return short_buffer.ec == std::errc::value_too_large && short_buffer.ptr == buf + 4 && buf[0] == '#' && reversed.ec == std::errc::value_too_large;
}());
#endif

TEST_CASE("constexpr first use: range text") {
  char buf[40] = {};
  const auto range = try_parse_range<std::uint8_t, std::uint16_t, std::uint64_t>("0.2.3 - 0.2 || 1.2 - 2");
  REQUIRE(range);
  const auto result = to_chars(buf, buf + sizeof(buf), *range);
  REQUIRE(result.ec == std::errc{});
  CHECK(std::string_view{buf, static_cast<std::size_t>(result.ptr - buf)} == "0.2.3 - 0.2 || >=1.2 <3.0.0-0");
  CHECK(try_parse_range("1.2.3 - 2 || >*")->to_string() == "1.2.3 - 2 || <0.0.0-0");
  CHECK(range_set<>{}.to_string() == "<0.0.0-0");
}
