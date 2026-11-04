// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <forward_list>
#include <limits>
#include <ostream>
#include <string>
#include <utility>
#include <vector>
#include <semver.hpp>

static void test_parse_and_check(std::string_view range_str, std::string_view ver_str,
  semver::prerelease_policy policy = semver::prerelease_policy::exclude)
{
  INFO("range: ", range_str, ", version: ", ver_str, ", include policy: ", policy == semver::prerelease_policy::include);
  semver::version v;
  REQUIRE(semver::parse(ver_str, v));

  semver::range_set rs;
  REQUIRE(semver::parse(range_str, rs));

  REQUIRE(rs.contains(v, policy));
}

static void test_parse_and_check_false(std::string_view range_str, std::string_view ver_str,
  semver::prerelease_policy policy = semver::prerelease_policy::exclude)
{
  INFO("range: ", range_str, ", version: ", ver_str, ", include policy: ", policy == semver::prerelease_policy::include);
  semver::version v;
  REQUIRE(semver::parse(ver_str, v));

  semver::range_set rs;
  REQUIRE(semver::parse(range_str, rs));

  REQUIRE_FALSE(rs.contains(v, policy));
}

TEST_CASE("ranges") {
  SUBCASE("default range matches nothing and empty input is invalid") {
    semver::range_set<> rs;
    REQUIRE_FALSE(rs.contains(semver::version<>{1, 2, 3}));

    constexpr std::array<std::string_view, 3> invalid = {{"", " ", "\t\r\n"}};
    for (const auto range : invalid) {
      const auto result = semver::parse(range, rs);
      REQUIRE_FALSE(result);
      REQUIRE(result.ptr == range.data() + range.size());
      REQUIRE_FALSE(rs.contains(semver::version<>{1, 2, 3}));
    }

    const std::string_view empty;
    const auto result = semver::parse(empty, rs);
    REQUIRE_FALSE(result);
    REQUIRE(result.ptr == empty.data());
  }

  SUBCASE("constructor") {
    constexpr std::string_view v1{"1.2.3"};
    constexpr std::string_view r1{">1.0.0 <=2.0.0"};
    test_parse_and_check(r1, v1);

    constexpr std::string_view v2{"2.1.0"};
    test_parse_and_check_false(r1, v2);

    constexpr std::string_view r2{"1.1.1"};
    constexpr std::string_view v3{"1.1.1"};
    test_parse_and_check(r2, v3);
  }

  struct range_test_case {
    std::string_view range;
    std::string_view ver;
    bool contains;
  };

  SUBCASE("one comparator set") {
    constexpr std::array<range_test_case, 6> tests = {{
      {"> 1.2.3", {"1.2.5"}, true},
      {"> 1.2.3", {"1.1.0"}, false},
      {">=1.2.0 <2.0.0", {"1.2.5"}, true},
      {">=1.2.0 <2.0.0", {"2.3.0"}, false},
      {"1.0.0", {"1.0.0"}, true},
      {"1.0.0 < 2.0.0", {"1.5.0"}, false}
    }};

    for (const auto& test : tests) {
      if (test.contains) {
        test_parse_and_check(test.range, test.ver);
      } else {
        test_parse_and_check_false(test.range, test.ver);
      }
    }
  }

  SUBCASE("multiple comparators set") {
    constexpr std::string_view range{"1.2.7 || >=1.2.9 <2.0.0"};
    constexpr std::string_view v1{"1.2.7"};
    constexpr std::string_view v2{"1.2.9"};
    constexpr std::string_view v3{"1.4.6"};
    constexpr std::string_view v4{"1.2.8"};
    constexpr std::string_view v5{"2.0.0"};

    test_parse_and_check(range, v1);
    test_parse_and_check(range, v2);
    test_parse_and_check(range, v3);
    test_parse_and_check_false(range, v4);
    test_parse_and_check_false(range, v5);
  }

  SUBCASE("wildcard aliases are terms in intersections") {
    test_parse_and_check(">=1 x", "1.2.3");
    test_parse_and_check_false(">=1 x", "0.9.9");
    test_parse_and_check(">=1 X <2", "1.5.0");
    test_parse_and_check_false(">=1 X <2", "2.0.0");
    test_parse_and_check("* x X", "42.0.0");
  }

  SUBCASE("partial lower-inclusive and upper-exclusive comparators") {
    constexpr std::array<range_test_case, 8> tests = {{
      {">=1", "1.0.0", true},
      {">=1", "0.9.9", false},
      {">=1.2", "1.2.0", true},
      {">=1.2", "1.1.99", false},
      {"<1.2", "1.1.99", true},
      {"<1.2", "1.2.0", false},
      {"<2", "1.99.99", true},
      {"<2", "2.0.0", false}
    }};

    for (const auto& test : tests) {
      if (test.contains)
        test_parse_and_check(test.range, test.ver);
      else
        test_parse_and_check_false(test.range, test.ver);
    }
  }

  SUBCASE("not-equal comparator excludes one complete version") {
    test_parse_and_check(">=1 <2 !=1.5.0", "1.4.9");
    test_parse_and_check_false(">=1 <2 !=1.5.0", "1.5.0");
    test_parse_and_check(">=1 <2 !=1.5.0", "1.5.1");
    test_parse_and_check_false("!= 1.2.3", "1.2.3+build.7");

    test_parse_and_check_false("!=1.2.3-alpha", "1.2.3-alpha");
    test_parse_and_check_false("!=1.2.3-alpha", "1.2.3-beta");
    test_parse_and_check_false("!=1.2.3-alpha", "1.2.3-alpha", semver::prerelease_policy::include);
    test_parse_and_check("!=1.2.3-alpha", "1.2.3-beta", semver::prerelease_policy::include);
    test_parse_and_check_false("!=1.2.3-alpha", "1.2.4-beta");
    test_parse_and_check("!=1.2.3-alpha", "1.2.4-beta", semver::prerelease_policy::include);

    constexpr auto prerelease_range = ">=1.2.3-alpha <1.2.3 !=1.2.3-beta";
    test_parse_and_check(prerelease_range, "1.2.3-alpha");
    test_parse_and_check_false(prerelease_range, "1.2.3-beta");
    test_parse_and_check(prerelease_range, "1.2.3-rc");
  }

  SUBCASE("not-equal requires a complete version") {
    constexpr std::array<std::string_view, 5> invalid = {{"!1.2.3", "!", "!=", "!=1", "!=1.2"}};
    for (const auto range : invalid) {
      semver::range_set<> rs;
      REQUIRE_FALSE(semver::parse(range, rs));
    }
  }

  SUBCASE("all ASCII whitespace separates comparators") {
    constexpr std::array<char, 6> whitespace = {{' ', '\t', '\n', '\r', '\v', '\f'}};
    for (const auto ws : whitespace) {
      const auto comparator_range = std::string{">=1"} + ws + "<2";
      test_parse_and_check(comparator_range, "1.5.0");
    }
  }
}

TEST_CASE("ranges with prerelease tags") {
  SUBCASE("prerelease tags") {
    constexpr std::string_view r1{">1.2.3-alpha.3"};
    constexpr std::string_view r2{">=1.2.3 < 2.0.0"};
    constexpr std::string_view r3{">=1.2.3-alpha.7 <2.0.0"};
    constexpr std::string_view r4{">1.2.3 <2.0.0-alpha.10"};
    constexpr std::string_view r5{">1.2.3 <2.0.0-alpha.1 || <=2.0.0-alpha.5"};
    constexpr std::string_view r6{"<=2.0.0-alpha.4"};

    constexpr std::string_view v1{"1.2.3-alpha.7"};
    constexpr std::string_view v2{"3.4.5-alpha.9"};
    constexpr std::string_view v3{"3.4.5"};
    constexpr std::string_view v4{"1.2.3-alpha.4"};
    constexpr std::string_view v5{"2.0.0-alpha.5"};

    SUBCASE("exclude prerelease") {
      test_parse_and_check(r1, v1);
      test_parse_and_check_false(r1, v2);
      test_parse_and_check(r1, v3);
      test_parse_and_check(r1, v4);
      test_parse_and_check_false(r2, v1);
      test_parse_and_check(r3, v1);
      test_parse_and_check(r4, v5);
      test_parse_and_check_false(r4, v1);
      test_parse_and_check(r5, v5);
      test_parse_and_check_false(r6, v5);
    }

    SUBCASE("include prerelease") {
      test_parse_and_check(r1, v1, semver::prerelease_policy::include);
      test_parse_and_check(r1, v2, semver::prerelease_policy::include);
      test_parse_and_check(r1, v3, semver::prerelease_policy::include);
      test_parse_and_check(r1, v4, semver::prerelease_policy::include);
      test_parse_and_check_false(r2, v1, semver::prerelease_policy::include);
      test_parse_and_check(r3, v1, semver::prerelease_policy::include);
      test_parse_and_check(r4, v5, semver::prerelease_policy::include);
      test_parse_and_check_false(r4, v1, semver::prerelease_policy::include);
      test_parse_and_check(r5, v5, semver::prerelease_policy::include);
      test_parse_and_check_false(r6, v5, semver::prerelease_policy::include);
    }
  }

  SUBCASE("prerelease type comparison") {
    constexpr std::string_view v1{"1.0.0-alpha.123"};
    constexpr std::string_view v2{"1.0.0-beta.123"};
    constexpr std::string_view v3{"1.0.0-rc.123"};

    constexpr std::string_view r1{"<=1.0.0-alpha.123"};
    constexpr std::string_view r2{"<=1.0.0-beta.123"};
    constexpr std::string_view r3{"<=1.0.0-rc.123"};

    SUBCASE("exclude prerelease") {
      test_parse_and_check(r1, v1);
      test_parse_and_check_false(r1, v2);
      test_parse_and_check_false(r1, v3);

      test_parse_and_check(r2, v1);
      test_parse_and_check(r2, v2);
      test_parse_and_check_false(r2, v3);

      test_parse_and_check(r3, v1);
      test_parse_and_check(r3, v2);
      test_parse_and_check(r3, v3);
    }

    SUBCASE("include prerelease") {
      test_parse_and_check(r1, v1, semver::prerelease_policy::include);
      test_parse_and_check_false(r1, v2, semver::prerelease_policy::include);
      test_parse_and_check_false(r1, v3, semver::prerelease_policy::include);

      test_parse_and_check(r2, v1, semver::prerelease_policy::include);
      test_parse_and_check(r2, v2, semver::prerelease_policy::include);
      test_parse_and_check_false(r2, v3, semver::prerelease_policy::include);

      test_parse_and_check(r3, v1, semver::prerelease_policy::include);
      test_parse_and_check(r3, v2, semver::prerelease_policy::include);
      test_parse_and_check(r3, v3, semver::prerelease_policy::include);
    }
  }
}

TEST_CASE("range parse failures") {
  semver::range_set rs;

  SUBCASE("operator without version") {
    constexpr std::array<std::string_view, 5> invalid = {{"<", "<=", ">", ">=", "="}};
    for (const auto range : invalid)
      REQUIRE_FALSE(semver::parse(range, rs));
  }

  SUBCASE("malformed operator combinations are rejected") {
    constexpr std::array<std::string_view, 6> invalid = {{"==1.2.3", "=>1.2.3", "=<1.2.3", ">>1.2.3", "<<1.2.3", "!1.2.3"}};
    for (const auto range : invalid)
      REQUIRE_FALSE(semver::parse(range, rs));
  }

  SUBCASE("legacy range aliases are rejected") {
    REQUIRE_FALSE(semver::parse("~>1.2.3", rs));
    REQUIRE_FALSE(semver::parse("v1.2.3", rs));
    REQUIRE_FALSE(semver::parse("=v1.2.3", rs));
  }

  SUBCASE("dangling union separator") {
    REQUIRE_FALSE(semver::parse(">=1.0.0 ||", rs));
  }

  SUBCASE("isolated or misplaced union separators") {
    REQUIRE_FALSE(semver::parse("|", rs));
    REQUIRE_FALSE(semver::parse("||", rs));
    REQUIRE_FALSE(semver::parse("|| >=1.0.0", rs));
    REQUIRE_FALSE(semver::parse(">=1.0.0 || || <2.0.0", rs));
  }

  SUBCASE("non-ASCII and embedded null are rejected") {
    REQUIRE_FALSE(semver::parse("1.2.3-\xCE\xB2", rs));

    constexpr char embedded_null[] = "1.2.3\0||2.0.0";
    REQUIRE_FALSE(semver::parse(std::string_view{embedded_null, sizeof(embedded_null) - 1}, rs));
  }

  SUBCASE("comparator sets require spaces between adjacent comparators") {
    REQUIRE_FALSE(semver::parse(">=1.0.0<2.0.0", rs));
    REQUIRE_FALSE(semver::parse("1.2.3>=1.0.0", rs));
    REQUIRE_FALSE(semver::parse("1.*2.0.0", rs));
    REQUIRE_FALSE(semver::parse("1.2.*2.0.0", rs));
    REQUIRE_FALSE(semver::parse("~1.2.3<2.0.0", rs));
    REQUIRE_FALSE(semver::parse("^1.2.3<2.0.0", rs));
  }

  SUBCASE("logical-or remains valid without surrounding spaces") {
    REQUIRE(semver::parse("1.2.3||2.0.0", rs));
  }

  SUBCASE("leading and trailing whitespace is accepted") {
    REQUIRE(semver::parse(" >=1.0.0", rs));
    REQUIRE(semver::parse(">=1.0.0\t", rs));
  }

  SUBCASE("hyphen ranges are not part of the range grammar") {
    REQUIRE_FALSE(semver::parse("1.2.3 - 2.0.0", rs));
    REQUIRE_FALSE(semver::parse("1.2 - 2", rs));
    REQUIRE_FALSE(semver::parse("1.2- 2.0.0", rs));
    REQUIRE_FALSE(semver::parse("1.2 -2.0.0", rs));
  }

  SUBCASE("trailing garbage after valid comparator") {
    REQUIRE_FALSE(semver::parse(">=1.0.0 abc", rs));
    REQUIRE_FALSE(semver::parse("<=2.0.0 ???", rs));
  }

  SUBCASE("trailing garbage after valid union") {
    REQUIRE_FALSE(semver::parse(">=1.0.0 || <2.0.0 tail", rs));
  }

  SUBCASE("tilde or caret without a following version") {
    REQUIRE_FALSE(semver::parse("~",  rs));
    REQUIRE_FALSE(semver::parse("^",  rs));
    REQUIRE_FALSE(semver::parse("~ ", rs));
    REQUIRE_FALSE(semver::parse("^ ", rs));
  }

  SUBCASE("leading zeros rejected in advanced range versions") {
    REQUIRE_FALSE(semver::parse("~01.2.3", rs));
    REQUIRE_FALSE(semver::parse("~1.02.3", rs));
    REQUIRE_FALSE(semver::parse("^01.0.0", rs));
  }

  SUBCASE("a dot in a partial version requires a following component") {
    REQUIRE_FALSE(semver::parse("1.", rs));
    REQUIRE_FALSE(semver::parse("1.2.", rs));
    REQUIRE_FALSE(semver::parse("~1.", rs));
    REQUIRE_FALSE(semver::parse("~1.2.", rs));
    REQUIRE_FALSE(semver::parse("^1.", rs));
    REQUIRE_FALSE(semver::parse("^1.2.", rs));
  }

  SUBCASE("wildcards and qualifiers are rejected outside supported positions") {
    constexpr std::array<std::string_view, 15> invalid = {{
      "*.1", "1.*.3", "1.2.*-alpha", "~*", "~1.*", "^*", "^1.2.*",
      "x.1", "1.x.3", "1.2.X-alpha", "~x", "^1.x",
      "1.2-alpha", "1.2+build", "1.2.x+build"
    }};
    for (const auto range : invalid)
      REQUIRE_FALSE(semver::parse(range, rs));
  }

  SUBCASE("ambiguous partial comparators are rejected") {
    constexpr std::array<std::string_view, 6> invalid = {{">1", ">1.2", "<=1", "<=1.2", "=1", "=1.2"}};
    for (const auto range : invalid)
      REQUIRE_FALSE(semver::parse(range, rs));
  }

  SUBCASE("invalid prerelease qualifiers are rejected in all range forms") {
    REQUIRE_FALSE(semver::parse("^1.2.3-01", rs));
    REQUIRE_FALSE(semver::parse("~1.2.3-alpha.", rs));
    REQUIRE_FALSE(semver::parse("1.2.3-01", rs));
  }

  SUBCASE("build metadata is not accepted in range boundaries") {
    REQUIRE_FALSE(semver::parse("1.2.3+build", rs));
    REQUIRE_FALSE(semver::parse(">=1.2.3+build", rs));
    REQUIRE_FALSE(semver::parse("^1.2.3+build", rs));
    REQUIRE_FALSE(semver::parse("^1.2.3+", rs));
    REQUIRE_FALSE(semver::parse("^1.2.3+build.", rs));
    REQUIRE_FALSE(semver::parse("1.2.3+", rs));
  }

  SUBCASE("wildcards are rejected after operators") {
    REQUIRE_FALSE(semver::parse(">=*", rs));
    REQUIRE_FALSE(semver::parse(">=1.*", rs));
    REQUIRE_FALSE(semver::parse("<1.2.*", rs));
    REQUIRE_FALSE(semver::parse("<=x", rs));
    REQUIRE_FALSE(semver::parse(">X", rs));
  }

  SUBCASE("typed component overflow is reported for every range form") {
    constexpr std::array<std::string_view, 28> invalid = {{
      "~256", "~1.256", "~1.2.256", "^256", "^1.256", "^1.2.256",
      "256.*", "1.256.*", "256.0.0", "1.256.0", "1.2.256",
      ">=256", ">=256.0.0", ">=1.256.0", ">=1.2.256",
      "18446744073709551616.0.0", "1.18446744073709551616.0",
      "1.2.18446744073709551616",
      "255", "255.*", "1.255", "1.255.*", "255.255.*", "~255", "~1.255",
      "^255", "^0.255", "^0.0.255"
    }};
    semver::range_set<std::uint8_t> small;
    REQUIRE(semver::parse("1.*", small));

    for (const auto range : invalid) {
      const auto result = semver::parse(range, small);
      REQUIRE_FALSE(result);
      REQUIRE(result.ec == std::errc::result_out_of_range);
      REQUIRE(small.contains(semver::version<std::uint8_t>{1, 2, 3}));
    }
  }
}

TEST_CASE("try_parse_range returns an optional range") {
  const auto parsed = semver::try_parse_range("1.x || 3.2.X");
  REQUIRE(parsed);
  CHECK(parsed->contains(semver::version<>{1, 9, 0}));
  CHECK(parsed->contains(semver::version<>{3, 2, 7}));
  CHECK_FALSE(parsed->contains(semver::version<>{2, 0, 0}));
  CHECK_FALSE(semver::try_parse_range("1.x ||"));
  CHECK_FALSE(semver::try_parse_range<std::uint8_t>("256.x"));
}

TEST_CASE("range from_chars_result contract") {
  SUBCASE("ptr points past last consumed byte on success") {
    semver::range_set rs;
    constexpr std::string_view sv = ">=1.0.0 <2.0.0 || 3.0.0";
    const auto [ptr, ec] = semver::parse(sv, rs);
    REQUIRE(ec == std::errc{});
    REQUIRE(ptr == sv.data() + sv.size());
  }

  SUBCASE("errc::invalid_argument for structurally malformed input") {
    semver::range_set rs;
    const auto result = semver::parse("||", rs);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::invalid_argument);
  }

  SUBCASE("ptr points to first invalid byte after a valid range prefix") {
    semver::range_set rs;
    constexpr std::string_view bad = ">=1.0.0 abc";
    const auto [ptr, ec] = semver::parse(bad, rs);
    REQUIRE(ec == std::errc::invalid_argument);
    REQUIRE(ptr == bad.data() + 8);
  }

  SUBCASE("ptr reports the earliest parse failure") {
    semver::range_set rs;
    constexpr std::string_view structural = ">=1..2@";
    auto result = semver::parse(structural, rs);
    REQUIRE(result.ec == std::errc::invalid_argument);
    REQUIRE(result.ptr == structural.data() + 4);

    constexpr std::string_view trailing = ">=1.0.0 tail@";
    result = semver::parse(trailing, rs);
    REQUIRE(result.ec == std::errc::invalid_argument);
    REQUIRE(result.ptr == trailing.data() + 8);
  }

  SUBCASE("typed overflow reports the failing union term") {
    semver::range_set<std::uint8_t> rs;
    const semver::version<std::uint8_t> preserved{2, 0, 0};
    REQUIRE(semver::parse(">=2", rs));

    constexpr std::string_view overflow = "1 || >=256";
    const auto result = semver::parse(overflow, rs);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::result_out_of_range);
    REQUIRE(result.ptr == overflow.data() + 5);
    REQUIRE(rs.contains(preserved));
  }

  SUBCASE("failed parse leaves output unchanged") {
    semver::range_set rs;
    semver::version v;
    REQUIRE(semver::parse(">=1.0.0", rs));
    REQUIRE(semver::parse("2.0.0", v));
    REQUIRE(rs.contains(v));

    const auto result = semver::parse("broken", rs);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::invalid_argument);
    REQUIRE(rs.contains(v));
  }

  SUBCASE("lexer failure preserves the previous range prefix") {
    semver::range_set rs;
    semver::version v;
    REQUIRE(semver::parse(">=1.0.0 <2.0.0", rs));
    REQUIRE(semver::parse("1.5.0", v));
    REQUIRE(rs.contains(v));

    const auto result = semver::parse(">=1.0.0,<2.0.0", rs);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::invalid_argument);
    REQUIRE(rs.contains(v));
  }

  SUBCASE("trailing garbage does not modify output") {
    semver::range_set rs;
    semver::version v;
    REQUIRE(semver::parse("1.5.0", v));

    const auto result = semver::parse(">=1.0.0 <2.0.0 tail", rs);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::invalid_argument);
    REQUIRE_FALSE(rs.contains(v));
  }
}

TEST_CASE("parse(range_set) transactional guarantee") {
  semver::range_set rs;
  semver::version v;
  REQUIRE(semver::parse(">=1.0.0 <2.0.0", rs));
  REQUIRE(semver::parse("1.5.0", v));
  REQUIRE(rs.contains(v));

  SUBCASE("failure retains a previously valid range_set") {
    REQUIRE_FALSE(semver::parse(">=3.0.0 <4.0.0 !!", rs));
    REQUIRE(rs.contains(v));
  }

  SUBCASE("success overwrites out atomically") {
    REQUIRE(semver::parse(">=2.0.0", rs));
    REQUIRE_FALSE(rs.contains(v));
  }

  SUBCASE("trailing garbage does not partially update out") {
    const auto result = semver::parse(">=3.0.0 <4.0.0 garbage", rs);
    REQUIRE_FALSE(result);
    REQUIRE(rs.contains(v));
  }
}

TEST_CASE("range boundary conditions") {
  SUBCASE("exact version as range") {
    test_parse_and_check("1.0.0", "1.0.0");
    test_parse_and_check_false("1.0.0", "1.0.1");
    test_parse_and_check_false("1.0.0", "0.9.9");
  }

  SUBCASE("lower-inclusive upper-exclusive [>=, <)") {
    test_parse_and_check(">=1.0.0 <2.0.0", "1.0.0"); // left boundary included
    test_parse_and_check(">=1.0.0 <2.0.0", "1.9.9"); // interior
    test_parse_and_check_false(">=1.0.0 <2.0.0", "2.0.0"); // right boundary excluded
    test_parse_and_check_false(">=1.0.0 <2.0.0", "0.9.9"); // below range
  }

  SUBCASE("lower-exclusive (>)") {
    test_parse_and_check(">=1.0.0", "1.0.0"); // boundary included for >=
    test_parse_and_check(">1.0.0",  "1.0.1"); // just above
    test_parse_and_check_false(">1.0.0", "1.0.0"); // boundary excluded
    test_parse_and_check_false(">1.0.0", "0.9.9"); // below
  }

  SUBCASE("upper-inclusive (<=)") {
    test_parse_and_check("<=2.0.0", "2.0.0"); // boundary included
    test_parse_and_check("<=2.0.0", "1.9.9"); // below
    test_parse_and_check_false("<=2.0.0", "2.0.1"); // above
  }

  SUBCASE("partial comparators use zero-filled typed boundaries") {
    using V = semver::version<std::uint8_t>;
    semver::range_set<std::uint8_t> rs;

    REQUIRE(semver::parse(">=255", rs));
    REQUIRE(rs.contains(V{255, 0, 0}));
    REQUIRE(rs.contains(V{255, 255, 255}));

    REQUIRE(semver::parse("<255", rs));
    REQUIRE(rs.contains(V{254, 255, 255}));
    REQUIRE_FALSE(rs.contains(V{255, 0, 0}));
  }

  SUBCASE("candidate build metadata is ignored for matching") {
    test_parse_and_check("1.2.3", "1.2.3+candidate.2");
  }

  SUBCASE("three-set union covers distinct sub-ranges") {
    constexpr std::string_view r = ">=1.0.0 <2.0.0 || >=3.0.0 <4.0.0 || >=5.0.0";
    test_parse_and_check(r, "1.5.0");
    test_parse_and_check(r, "3.5.0");
    test_parse_and_check(r, "5.0.0");
    test_parse_and_check(r, "99.0.0");
    test_parse_and_check_false(r, "2.0.0");
    test_parse_and_check_false(r, "4.5.0");
    test_parse_and_check_false(r, "0.9.9");
  }
}

TEST_CASE("range prerelease behavior in unions") {
  // The exclude policy should accept prerelease only when at least one
  // comparator in the matching comparator-set carries a prerelease.
  constexpr std::string_view union_range = ">=1.2.3 <2.0.0 || >=1.2.3-alpha.1 <1.2.3";

  SUBCASE("matching prerelease branch includes prerelease") {
    test_parse_and_check(union_range, "1.2.3-alpha.2", semver::prerelease_policy::exclude);
  }

  SUBCASE("plain branch does not include prerelease by default") {
    test_parse_and_check_false(">=1.2.3 <2.0.0", "1.5.0-alpha.1", semver::prerelease_policy::exclude);
  }

  SUBCASE("include policy overrides exclusion") {
    test_parse_and_check(">=1.2.3 <2.0.0", "1.5.0-alpha.1", semver::prerelease_policy::include);
  }
}

namespace {
using namespace semver;

static bool in(const char* range_str, const char* ver_str) {
  range_set<> rs;
  if (!parse(range_str, rs))
    return false;

  const auto v = try_parse(ver_str);
  return v && rs.contains(*v, prerelease_policy::include);
}

static bool in_def(const char* range_str, const char* ver_str) {
  range_set<> rs;
  if (!parse(range_str, rs))
    return false;

  const auto v = try_parse(ver_str);
  return v && rs.contains(*v);
}

TEST_CASE("4-arg constructor and prerelease admission per OR branch") {
  SUBCASE("accessors and OR branch bounds") {
    const version<> v{1, 2, 3, "alpha.1"};
    CHECK(v.major() == 1);
    CHECK(v.minor() == 2);
    CHECK(v.patch() == 3);
    CHECK(v.prerelease_tag() == "alpha.1");
    CHECK(v.build_metadata().empty());
    CHECK(v.to_string() == "1.2.3-alpha.1");
  }

  SUBCASE("prerelease is less than same-M.m.p release") {
    const version<> pre{1, 2, 3, "alpha"};
    const version<> rel{1, 2, 3};
    CHECK(pre < rel);
    CHECK(rel > pre);
    CHECK(compare(pre, rel) == -1);
    CHECK(compare(rel, pre) ==  1);
  }

  SUBCASE("upper-bound sentinel -0 ordering") {
    const version<> sentinel{1, 3, 0, "0"};
    const version<> release{1, 3, 0};
    const version<> pre_alpha{1, 3, 0, "alpha"};
    const version<> pre_1{1, 3, 0, "1"};

    CHECK(sentinel < release);
    CHECK(sentinel < pre_alpha);
    CHECK(sentinel < pre_1);
    CHECK(sentinel == version<>{1, 3, 0, "0"});
  }

  SUBCASE("empty prerelease string equals no-prerelease constructor") {
    const version<> a{1, 0, 0, ""};
    const version<> b{1, 0, 0};
    CHECK(compare(a, b) == 0);
    CHECK(a == b);
  }
}

TEST_CASE("partial and wildcard ranges") {
  SUBCASE("wildcard aliases match any version when prereleases are included") {
    CHECK(in("*", "0.0.0-alpha"));
    CHECK(in("x", "0.0.0"));
    CHECK(in("X", "1.2.3"));
    CHECK(in("x", "99.0.0"));
  }
  SUBCASE("major wildcards expand to a major line") {
    CHECK(in("1.*", "1.5.0"));
    CHECK(in("1.x", "1.5.0"));
    CHECK(in("1.X", "1.5.0"));
    CHECK_FALSE(in("1.*", "2.0.0"));
    CHECK_FALSE(in("1.*", "0.9.9"));
  }
  SUBCASE("minor wildcards expand to a minor line") {
    CHECK(in("1.2.*", "1.2.5"));
    CHECK(in("1.2.x", "1.2.5"));
    CHECK(in("1.2.X", "1.2.5"));
    CHECK_FALSE(in("1.2.*", "1.3.0"));
    CHECK_FALSE(in("1.2.*", "1.1.9"));
  }
  SUBCASE("bare M.m expands to a minor line") {
    CHECK(in("1.2", "1.2.0"));
    CHECK(in("1.2", "1.2.9"));
    CHECK_FALSE(in("1.2", "1.3.0"));
  }
  SUBCASE("bare M expands to a major line") {
    CHECK(in("1", "1.0.0"));
    CHECK(in("1", "1.99.99"));
    CHECK_FALSE(in("1", "2.0.0"));
    CHECK_FALSE(in("1", "0.9.9"));
  }
}

TEST_CASE("tilde ranges") {
  SUBCASE("~M.m.p  =>  >=M.m.p  <M.(m+1).0-0") {
    CHECK(in("~1.2.3", "1.2.3"));
    CHECK(in("~1.2.3", "1.2.9"));
    CHECK_FALSE(in("~1.2.3", "1.3.0"));
    CHECK_FALSE(in("~1.2.3", "1.2.2"));
    CHECK_FALSE(in("~1.2.3", "2.0.0"));
  }
  SUBCASE("~1.2  =>  >=1.2.0  <1.3.0-0") {
    CHECK(in("~1.2", "1.2.0"));
    CHECK(in("~1.2", "1.2.9"));
    CHECK_FALSE(in("~1.2", "1.3.0"));
    CHECK_FALSE(in("~1.2", "1.1.9"));
  }
  SUBCASE("~1  =>  >=1.0.0  <2.0.0-0") {
    CHECK(in("~1", "1.0.0"));
    CHECK(in("~1", "1.9.9"));
    CHECK_FALSE(in("~1", "2.0.0"));
    CHECK_FALSE(in("~1", "0.9.9"));
  }
  SUBCASE("~0.2.3  =>  >=0.2.3  <0.3.0-0") {
    CHECK(in("~0.2.3", "0.2.3"));
    CHECK(in("~0.2.3", "0.2.9"));
    CHECK_FALSE(in("~0.2.3", "0.3.0"));
    CHECK_FALSE(in("~0.2.3", "0.2.2"));
  }
  SUBCASE("~0  =>  >=0.0.0  <1.0.0-0") {
    CHECK(in("~0", "0.0.0"));
    CHECK(in("~0", "0.9.9"));
    CHECK_FALSE(in("~0", "1.0.0"));
  }

  SUBCASE("tilde with prerelease lower bound  =>  >=M.m.p-pre  <M.(m+1).0-0") {
    // Lower bound carries a prerelease; only versions >= that prerelease match.
    CHECK(in("~1.2.3-beta", "1.2.3-beta"));
    CHECK(in("~1.2.3-beta", "1.2.3-beta.1"));
    CHECK(in("~1.2.3-beta", "1.2.3-rc"));
    CHECK(in("~1.2.3-beta", "1.2.5"));
    CHECK_FALSE(in("~1.2.3-beta", "1.2.3-alpha"));
    CHECK_FALSE(in("~1.2.3-beta", "1.3.0"));
  }
}

TEST_CASE("caret ranges") {
  SUBCASE("^M.m.p (M>0)  =>  >=M.m.p  <(M+1).0.0-0") {
    CHECK(in("^1.2.3", "1.2.3"));
    CHECK(in("^1.2.3", "1.9.9"));
    CHECK(in("^1.2.3", "1.2.4"));
    CHECK_FALSE(in("^1.2.3", "2.0.0"));
    CHECK_FALSE(in("^1.2.3", "1.2.2"));
  }
  SUBCASE("^0.m.p (m>0)  =>  >=0.m.p  <0.(m+1).0-0") {
    CHECK(in("^0.2.3", "0.2.3"));
    CHECK(in("^0.2.3", "0.2.9"));
    CHECK_FALSE(in("^0.2.3", "0.3.0"));
    CHECK_FALSE(in("^0.2.3", "0.2.2"));
    CHECK_FALSE(in("^0.2.3", "1.0.0"));
  }
  SUBCASE("^0.0.p  =>  >=0.0.p  <0.0.(p+1)-0") {
    CHECK(in("^0.0.3", "0.0.3"));
    CHECK_FALSE(in("^0.0.3", "0.0.4"));
    CHECK_FALSE(in("^0.0.3", "0.0.2"));
  }
  SUBCASE("^1.2  =>  >=1.2.0  <2.0.0-0") {
    CHECK(in("^1.2", "1.2.0"));
    CHECK(in("^1.2", "1.9.9"));
    CHECK_FALSE(in("^1.2", "2.0.0"));
  }
  SUBCASE("^0.2  =>  >=0.2.0  <0.3.0-0") {
    CHECK(in("^0.2", "0.2.0"));
    CHECK(in("^0.2", "0.2.9"));
    CHECK_FALSE(in("^0.2", "0.3.0"));
  }
  SUBCASE("^0.0  =>  >=0.0.0  <0.1.0-0") {
    CHECK(in("^0.0", "0.0.0"));
    CHECK(in("^0.0", "0.0.9"));
    CHECK_FALSE(in("^0.0", "0.1.0"));
  }
  SUBCASE("^1  =>  >=1.0.0  <2.0.0-0") {
    CHECK(in("^1", "1.0.0"));
    CHECK(in("^1", "1.9.9"));
    CHECK_FALSE(in("^1", "2.0.0"));
    CHECK_FALSE(in("^1", "0.9.9"));
  }
  SUBCASE("^0  =>  >=0.0.0  <1.0.0-0") {
    CHECK(in("^0", "0.0.0"));
    CHECK(in("^0", "0.9.9"));
    CHECK_FALSE(in("^0", "1.0.0"));
  }

  SUBCASE("caret with prerelease lower bound") {
    // ^0.2.3-beta  =>  >=0.2.3-beta  <0.3.0-0
    CHECK(in("^0.2.3-beta", "0.2.3-beta"));
    CHECK(in("^0.2.3-beta", "0.2.3-rc"));
    CHECK(in("^0.2.3-beta", "0.2.5"));
    CHECK_FALSE(in("^0.2.3-beta", "0.2.3-alpha"));
    CHECK_FALSE(in("^0.2.3-beta", "0.3.0"));
  }
}

TEST_CASE("combined advanced range syntax") {
  SUBCASE("~1.2 || ^2.0") {
    CHECK(in("~1.2 || ^2.0", "1.2.5"));
    CHECK(in("~1.2 || ^2.0", "2.3.0"));
    CHECK_FALSE(in("~1.2 || ^2.0", "1.3.0"));
    CHECK_FALSE(in("~1.2 || ^2.0", "3.0.0"));
  }
  SUBCASE("tilde combined with explicit operator") {
    CHECK(in("~1.2 >=1.2.5", "1.2.5"));
    CHECK(in("~1.2 >=1.2.5", "1.2.9"));
    CHECK_FALSE(in("~1.2 >=1.2.5", "1.2.4"));
    CHECK_FALSE(in("~1.2 >=1.2.5", "1.3.0"));
  }
  SUBCASE("caret combined with explicit operator") {
    CHECK(in("^1.0 >=1.2.0", "1.2.0"));
    CHECK(in("^1.0 >=1.2.0", "1.9.9"));
    CHECK_FALSE(in("^1.0 >=1.2.0", "1.1.9"));
    CHECK_FALSE(in("^1.0 >=1.2.0", "2.0.0"));
  }

  SUBCASE("supported spaces are accepted") {
    CHECK(in("~ 1.2.3", "1.2.9"));
    CHECK(in("^ 1.2.3", "1.9.9"));
    CHECK(in(">= 1.0.0   < 2.0.0", "1.5.0"));
  }
}

TEST_CASE("advanced ranges with the default prerelease policy") {
  SUBCASE("tilde: releases in range included, prereleases excluded") {
    // ~1.2.3 => >=1.2.3 <1.3.0-0
    CHECK(in_def("~1.2.3", "1.2.3"));
    CHECK(in_def("~1.2.3", "1.2.9"));
    CHECK_FALSE(in_def("~1.2.3", "1.2.9-alpha"));
    CHECK_FALSE(in_def("~1.2.3", "1.3.0"));
  }

  SUBCASE("upper-bound sentinel -0 excludes ALL versions >= 1.3.0-0") {
    CHECK_FALSE(in_def("~1.2.3", "1.3.0-0"));
    CHECK_FALSE(in_def("~1.2.3", "1.3.0-1"));
    CHECK_FALSE(in_def("~1.2.3", "1.3.0-alpha"));
    CHECK_FALSE(in_def("~1.2.3", "1.3.0"));
  }

  SUBCASE("tilde with prerelease lower bound: same-M.m.p prereleases included by filter") {
    // ~1.2.3-beta => >=1.2.3-beta <1.3.0-0
    // With the exclude policy, a prerelease at 1.2.3 passes the filter because
    // the >=1.2.3-beta comparator explicitly targets 1.2.3 with prerelease.
    CHECK(in_def("~1.2.3-beta", "1.2.3-beta"));
    CHECK(in_def("~1.2.3-beta", "1.2.3-beta.1"));
    CHECK(in_def("~1.2.3-beta", "1.2.3-rc"));
    CHECK(in_def("~1.2.3-beta", "1.2.5"));
    CHECK_FALSE(in_def("~1.2.3-beta", "1.2.3-alpha"));
    CHECK_FALSE(in_def("~1.2.3-beta", "1.2.5-alpha"));
    CHECK_FALSE(in_def("~1.2.3-beta", "1.3.0"));
  }

  SUBCASE("caret: releases included, prereleases excluded") {
    // ^1.2.3 => >=1.2.3 <2.0.0-0
    CHECK(in_def("^1.2.3", "1.9.9"));
    CHECK_FALSE(in_def("^1.2.3", "1.9.9-alpha"));
    CHECK_FALSE(in_def("^1.2.3", "2.0.0-0"));
  }

  SUBCASE("partial range: releases included, prereleases excluded") {
    CHECK(in_def("1.*", "1.5.0"));
    CHECK_FALSE(in_def("1.*", "1.5.0-alpha"));
    CHECK_FALSE(in_def("1.*", "2.0.0"));
  }

  SUBCASE("* (star): matches all releases") {
    CHECK(in_def("*", "0.0.0"));
    CHECK(in_def("*", "99.9.9"));
    CHECK_FALSE(in_def("*", "1.0.0-alpha"));
  }
}

TEST_CASE("the include policy uses generated prerelease boundaries") {
  SUBCASE("star has no lower bound") {
    CHECK(in("*", "0.0.0-alpha"));
  }

  SUBCASE("partial ranges use a prerelease floor") {
    CHECK(in("1.2", "1.2.0-0"));
    CHECK(in("1.2", "1.2.0-alpha"));
    CHECK(in("1.2", "1.2.1-alpha"));
    CHECK_FALSE(in("1.2", "1.3.0-alpha"));
  }

  SUBCASE("tilde lower bounds retain release precedence") {
    CHECK_FALSE(in("~1.2", "1.2.0-alpha"));
    CHECK_FALSE(in("~1.2.3", "1.2.3-alpha"));
    CHECK(in("~1.2.3", "1.2.4-alpha"));
  }

  SUBCASE("caret lower bounds use the expected prerelease floor") {
    CHECK(in("^1.2", "1.2.0-alpha"));
    CHECK_FALSE(in("^1.2.3", "1.2.3-alpha"));
    CHECK(in("^0.2.3", "0.2.3-alpha"));
    CHECK(in("^0.0.3", "0.0.3-alpha"));
    CHECK(in("^0.0", "0.0.0-alpha"));
  }

  SUBCASE("partial comparator bounds use prerelease sentinels") {
    CHECK(in(">=1.2", "1.2.0-0"));
    CHECK(in(">=1.2", "1.2.0-alpha"));
    CHECK(in(">=1.2", "1.2.1-alpha"));
    CHECK_FALSE(in("<2", "2.0.0-0"));
    CHECK_FALSE(in("<2", "2.0.0-alpha"));
  }

  SUBCASE("complete comparators retain normal precedence") {
    CHECK_FALSE(in(">=1.2.0", "1.2.0-0"));
    CHECK_FALSE(in(">=1.2.0", "1.2.0-alpha"));
    CHECK(in("<2.0.0", "2.0.0-0"));
    CHECK(in("<2.0.0", "2.0.0-alpha"));
  }

  SUBCASE("generated upper bounds exclude the next line prereleases") {
    CHECK_FALSE(in("1.*", "2.0.0-alpha"));
    CHECK_FALSE(in("~1.2", "1.3.0-alpha"));
    CHECK_FALSE(in("^1.2", "2.0.0-alpha"));
  }

  SUBCASE("intersections and unions preserve expanded bounds") {
    CHECK(in(">=1.2 <2", "1.2.0-alpha"));
    CHECK(in("^0.0.3 || 1.2", "0.0.3-alpha"));
    CHECK(in("^0.0.3 || 1.2", "1.2.0-alpha"));
    CHECK_FALSE(in("^0.0.3 || 1.2", "1.3.0-alpha"));
  }
}

} // namespace

TEST_CASE("range diagnostics distinguish literal and generated overflow") {
  struct row {
    std::string_view input;
    std::errc error;
    std::size_t offset;
  };
  constexpr row cases[] = {
    {"1 || >=256.0.0", std::errc::result_out_of_range, 5},
    {"1 || ^255.0.0", std::errc::result_out_of_range, 5},
    {"1 || >=18446744073709551616.0.0", std::errc::result_out_of_range, 26},
    {"1 || >=2.0.0 || <", std::errc::invalid_argument, 17},
  };
  for (const auto& c : cases) {
    CAPTURE(c.input);
    INFO("component types: uint8_t/uint8_t/uint8_t");
    semver::range_set<std::uint8_t> range;
    REQUIRE(semver::parse("=9.9.9", range));
    const auto result = semver::parse(c.input, range);
    CHECK(result.ec == c.error);
    CHECK(result.ptr == c.input.data() + c.offset);
    CHECK(range.contains(semver::version<>{9, 9, 9}));
    CHECK_FALSE(range.contains(semver::version<>{1, 5, 0}));
    CHECK_FALSE(range.contains(semver::version<>{2, 0, 0}));
    const auto minimum = semver::min_version(range);
    REQUIRE(minimum);
    CHECK(minimum->to_string() == "9.9.9");
  }
}
