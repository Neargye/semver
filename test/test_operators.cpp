// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ostream>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>
#include <semver.hpp>

using namespace semver;

template <typename Operator>
static void test_parse_and_compare_reverse(const std::string_view v1, const std::string_view v2, Operator op) {
  INFO("lhs: ", v1, ", rhs: ", v2);
  semver::version parsed_v1;
  REQUIRE(semver::parse(v1, parsed_v1));

  semver::version parsed_v2;
  REQUIRE(semver::parse(v2, parsed_v2));

  REQUIRE(op(parsed_v1, parsed_v2));
  REQUIRE(op(parsed_v2, parsed_v1));
}

template <typename Operator>
static void test_parse_and_compare_reverse_false(const std::string_view v1, const std::string_view v2, Operator op) {
  INFO("lhs: ", v1, ", rhs: ", v2);
  semver::version parsed_v1;
  REQUIRE(semver::parse(v1, parsed_v1));

  semver::version parsed_v2;
  REQUIRE(semver::parse(v2, parsed_v2));

  REQUIRE(op(parsed_v1, parsed_v2));
  REQUIRE_FALSE(op(parsed_v2, parsed_v1));
}

TEST_CASE("operators") {
  constexpr std::array<std::string_view, 56> versions = { {
    std::string_view{"0.0.0-alpha.0"},
    std::string_view{"0.0.0-alpha.1"},
    std::string_view{"0.0.0-beta.0"},
    std::string_view{"0.0.0-beta.1"},
    std::string_view{"0.0.0-rc.0"},
    std::string_view{"0.0.0-rc.1"},
    std::string_view{"0.0.0"},

    std::string_view{"0.0.1-alpha.0"},
    std::string_view{"0.0.1-alpha.1"},
    std::string_view{"0.0.1-beta.0"},
    std::string_view{"0.0.1-beta.1"},
    std::string_view{"0.0.1-rc.0"},
    std::string_view{"0.0.1-rc.1"},
    std::string_view{"0.0.1"},

    std::string_view{"0.1.0-alpha.0"},
    std::string_view{"0.1.0-alpha.1"},
    std::string_view{"0.1.0-beta.0"},
    std::string_view{"0.1.0-beta.1"},
    std::string_view{"0.1.0-rc.0"},
    std::string_view{"0.1.0-rc.1"},
    std::string_view{"0.1.0"},

    std::string_view{"0.1.1-alpha.0"},
    std::string_view{"0.1.1-alpha.1"},
    std::string_view{"0.1.1-beta.0"},
    std::string_view{"0.1.1-beta.1"},
    std::string_view{"0.1.1-rc.0"},
    std::string_view{"0.1.1-rc.1"},
    std::string_view{"0.1.1"},

    std::string_view{"1.0.0-alpha.0"},
    std::string_view{"1.0.0-alpha.1"},
    std::string_view{"1.0.0-beta.0"},
    std::string_view{"1.0.0-beta.1"},
    std::string_view{"1.0.0-rc.0"},
    std::string_view{"1.0.0-rc.1"},
    std::string_view{"1.0.0"},

    std::string_view{"1.0.1-alpha.0"},
    std::string_view{"1.0.1-alpha.1"},
    std::string_view{"1.0.1-beta.0"},
    std::string_view{"1.0.1-beta.1"},
    std::string_view{"1.0.1-rc.0"},
    std::string_view{"1.0.1-rc.1"},
    std::string_view{"1.0.1"},

    std::string_view{"1.1.0-alpha.0"},
    std::string_view{"1.1.0-alpha.1"},
    std::string_view{"1.1.0-beta.0"},
    std::string_view{"1.1.0-beta.1"},
    std::string_view{"1.1.0-rc.0"},
    std::string_view{"1.1.0-rc.1"},
    std::string_view{"1.1.0"},

    std::string_view{"1.1.1-alpha.0"},
    std::string_view{"1.1.1-alpha.1"},
    std::string_view{"1.1.1-beta.0"},
    std::string_view{"1.1.1-beta.1"},
    std::string_view{"1.1.1-rc.0"},
    std::string_view{"1.1.1-rc.1"},
    std::string_view{"1.1.1"},
  } };

  SUBCASE("operator ==") {
    for (auto version : versions) {
      test_parse_and_compare_reverse(version, version,
          [](const semver::version<>& a, const semver::version<>& b) { return a == b; });
    }
  }

  SUBCASE("operator !=") {
    for (std::size_t i = 1; i < versions.size(); ++i) {
      for (std::size_t j = 1; j < i; ++j) {
        test_parse_and_compare_reverse(versions[i], versions[i - j],
            [](const semver::version<>& a, const semver::version<>& b) { return a != b; });
      }
    }
  }

  SUBCASE("operator >") {
    for (std::size_t i = 1; i < versions.size(); ++i) {
      for (std::size_t j = 1; j < i; ++j) {
        test_parse_and_compare_reverse_false(versions[i], versions[i - j],
            [](const semver::version<>& a, const semver::version<>& b) { return a > b; });
      }
    }
  }

  SUBCASE("operator >=") {
    for (std::size_t i = 1; i < versions.size(); ++i) {
      for (std::size_t j = 1; j < i; ++j) {
        test_parse_and_compare_reverse_false(versions[i], versions[i - j],
            [](const semver::version<>& a, const semver::version<>& b) { return a >= b; });
        test_parse_and_compare_reverse(versions[i], versions[i],
            [](const semver::version<>& a, const semver::version<>& b) { return a >= b; });
      }
    }
  }

  SUBCASE("operator <") {
    for (std::size_t i = 1; i < versions.size(); ++i) {
      for (std::size_t j = 1; j < i; ++j) {
        test_parse_and_compare_reverse_false(versions[i - j], versions[i],
            [](const semver::version<>& a, const semver::version<>& b) { return a < b; });
      }
    }
  }

  SUBCASE("operator <=") {
    for (std::size_t i = 1; i < versions.size(); ++i) {
      for (std::size_t j = 1; j < i; ++j) {
        test_parse_and_compare_reverse_false(versions[i - j], versions[i],
            [](const semver::version<>& a, const semver::version<>& b) { return a <= b; });
        test_parse_and_compare_reverse(versions[i - j], versions[i - j],
            [](const semver::version<>& a, const semver::version<>& b) { return a <= b; });
      }
    }
  }

  SUBCASE("prerelease compare") {
    // 1.0.0-alpha < 1.0.0-alpha.1 < 1.0.0-alpha.beta < 1.0.0-beta < 1.0.0-beta.2 < 1.0.0-beta.11 < 1.0.0-rc.1 < 1.0.0.
    constexpr std::string_view v1 = "1.0.0-alpha";
    constexpr std::string_view v2 = "1.0.0-alpha.1";
    constexpr std::string_view v3 = "1.0.0-alpha.beta";
    constexpr std::string_view v4 = "1.0.0-beta";
    constexpr std::string_view v5 = "1.0.0-beta.2";
    constexpr std::string_view v6 = "1.0.0-beta.11";
    constexpr std::string_view v7 = "1.0.0-rc.1";
    constexpr std::string_view v8 = "1.0.0";

    const auto lt = [](const semver::version<>& a, const semver::version<>& b) { return a < b; };
    const auto gt = [](const semver::version<>& a, const semver::version<>& b) { return a > b; };

    test_parse_and_compare_reverse_false(v1, v2, lt);
    test_parse_and_compare_reverse_false(v2, v3, lt);
    test_parse_and_compare_reverse_false(v3, v4, lt);
    test_parse_and_compare_reverse_false(v4, v5, lt);
    test_parse_and_compare_reverse_false(v5, v6, lt);
    test_parse_and_compare_reverse_false(v6, v7, lt);
    test_parse_and_compare_reverse_false(v7, v8, lt);

    test_parse_and_compare_reverse_false(v2, v1, gt);
    test_parse_and_compare_reverse_false(v3, v2, gt);
    test_parse_and_compare_reverse_false(v4, v3, gt);
    test_parse_and_compare_reverse_false(v5, v4, gt);
    test_parse_and_compare_reverse_false(v6, v5, gt);
    test_parse_and_compare_reverse_false(v7, v6, gt);
    test_parse_and_compare_reverse_false(v8, v7, gt);

    constexpr std::string_view v9 = "1.0.0-alpha.5";
    constexpr std::string_view v10 = "1.0.0-alpha.10";
    test_parse_and_compare_reverse_false(v9, v10, lt);
    test_parse_and_compare_reverse_false(v10, v9, gt);
  }
}

TEST_CASE("build metadata equality") {
  // semver spec §10: build metadata MUST be ignored when determining precedence
  SUBCASE("versions differing only in build metadata are equal") {
    semver::version v1, v2, v3;
    REQUIRE(semver::parse("1.0.0+build.1", v1));
    REQUIRE(semver::parse("1.0.0+build.2", v2));
    REQUIRE(semver::parse("1.0.0", v3));
    REQUIRE(v1 == v2);
    REQUIRE(v1 == v3);
    REQUIRE_FALSE(v1 != v2);
  }
}

TEST_CASE("operator== excludes build metadata (spec §10)") {
  const auto a = from_string("1.2.3+build.1");
  const auto b = from_string("1.2.3+build.2");
  CHECK(a == b);
  CHECK(!(a != b));
  CHECK(compare(a, b) == 0);
  CHECK(compare_with_build(a, b) != 0);
}

TEST_CASE("operator== includes prerelease") {
  const auto a = from_string("1.2.3-alpha");
  const auto b = from_string("1.2.3");
  CHECK(a != b);
  CHECK(a < b);
  CHECK(compare(a, b) == -1);
}

TEST_CASE("hash") {
  SUBCASE("same version, same hash") {
    semver::version v1, v2;
    REQUIRE(semver::parse("1.2.3", v1));
    REQUIRE(semver::parse("1.2.3", v2));
    REQUIRE(std::hash<semver::version<>>{}(v1) == std::hash<semver::version<>>{}(v2));
  }

  SUBCASE("build metadata ignored in hash") {
    semver::version v1, v2;
    REQUIRE(semver::parse("1.0.0+build.1", v1));
    REQUIRE(semver::parse("1.0.0+build.999", v2));
    REQUIRE(std::hash<semver::version<>>{}(v1) == std::hash<semver::version<>>{}(v2));
  }

  SUBCASE("different versions produce different hashes") {
    semver::version v1, v2, v3;
    REQUIRE(semver::parse("1.2.3", v1));
    REQUIRE(semver::parse("1.2.4", v2));
    REQUIRE(semver::parse("1.2.3-alpha", v3));
    REQUIRE(std::hash<semver::version<>>{}(v1) != std::hash<semver::version<>>{}(v2));
    REQUIRE(std::hash<semver::version<>>{}(v1) != std::hash<semver::version<>>{}(v3));
  }

  SUBCASE("equal versions of different component types hash equally") {
    const semver::version<std::uint8_t> narrow{1, 2, 3, "rc.1", "b"};
    const semver::version<std::uint64_t, std::uint16_t, std::uint32_t> wide{1, 2, 3, "rc.1"};
    REQUIRE(narrow == wide);
    CHECK(std::hash<semver::version<std::uint8_t>>{}(narrow) == std::hash<semver::version<std::uint64_t, std::uint16_t, std::uint32_t>>{}(wide));
    const semver::version<std::uint64_t> max_major{(std::numeric_limits<std::uint64_t>::max)(), 0, 0};
    const semver::version<std::uint64_t> max_patch{0, 0, (std::numeric_limits<std::uint64_t>::max)()};
    CHECK(std::hash<semver::version<std::uint64_t>>{}(max_major) != std::hash<semver::version<std::uint64_t>>{}(max_patch));
  }

  SUBCASE("usable in unordered_map") {
    std::unordered_map<semver::version<>, std::string> map;
    semver::version v;
    REQUIRE(semver::parse("1.0.0", v));
    map.emplace(v, "stable");
    REQUIRE(map.at(v) == "stable");
  }
}

TEST_CASE("mixed-type comparisons") {
  // versions with the same numeric values but different unsigned widths must compare equal.
  semver::version<std::uint32_t, std::uint32_t, std::uint32_t> a;
  semver::version<unsigned, unsigned, unsigned>                 b;
  semver::version<std::uint64_t, std::uint64_t, std::uint64_t> c;

  REQUIRE(semver::parse("1.2.3", a));
  REQUIRE(semver::parse("1.2.3", b));
  REQUIRE(semver::parse("1.2.3", c));

  SUBCASE("equality across types") {
    REQUIRE(a == b);
    REQUIRE(a == c);
    REQUIRE(b == c);
  }

  SUBCASE("ordering across types") {
    semver::version<std::uint8_t>  lo;
    semver::version<unsigned>      hi;
    REQUIRE(semver::parse("1.2.2", lo));
    REQUIRE(semver::parse("1.2.3", hi));
    REQUIRE(lo < hi);
    REQUIRE(hi > lo);
    REQUIRE(lo <= hi);
    REQUIRE(hi >= lo);
  }

  SUBCASE("prerelease ordering across types") {
    semver::version<std::uint16_t> pre;
    semver::version<unsigned>      rel;
    REQUIRE(semver::parse("1.0.0-alpha", pre));
    REQUIRE(semver::parse("1.0.0",       rel));
    REQUIRE(pre < rel);
  }
}

TEST_CASE("a component beyond the narrower type is not truncated") {
  const semver::version<std::uint8_t> narrow{1, 2, 3};
  for (const auto& wide : {semver::version<>{257, 258, 259}, semver::version<>{257, 2, 3}, semver::version<>{1, 258, 3}, semver::version<>{1, 2, 259}, semver::version<>{256, 0, 0}}) {
    CAPTURE(wide);
    CHECK(narrow != wide);
    CHECK(narrow < wide);
    CHECK(wide > narrow);
    CHECK(semver::compare(narrow, wide) == -1);
  }
}

TEST_CASE("build metadata does not affect ordering operators") {
  // spec §10: build metadata MUST be ignored for all version precedence comparisons
  semver::version a, b;
  REQUIRE(semver::parse("1.0.0+aaa", a));
  REQUIRE(semver::parse("1.0.0+zzz", b));
  CHECK(a == b);
  CHECK_FALSE(a != b);
  CHECK_FALSE(a <  b);
  CHECK_FALSE(a >  b);
  CHECK(a <= b);
  CHECK(a >= b);
}

// operator<=> must exist whenever the standard library provides <compare>.
#if defined(__cpp_impl_three_way_comparison) && __cpp_impl_three_way_comparison >= 201907L && __has_include(<compare>)
TEST_CASE("operator<=>") {
  semver::version<> a, b;
  static_assert(std::is_same_v<decltype(a <=> b), std::weak_ordering>);

  SUBCASE("equal") {
    REQUIRE(semver::parse("1.2.3", a));
    REQUIRE(semver::parse("1.2.3", b));
    REQUIRE((a <=> b) == std::weak_ordering::equivalent);
    REQUIRE((a <=> a) == std::weak_ordering::equivalent);
  }

  SUBCASE("less") {
    REQUIRE(semver::parse("1.0.0-alpha", a));
    REQUIRE(semver::parse("1.0.0",       b));
    REQUIRE((a <=> b) == std::weak_ordering::less);

    REQUIRE(semver::parse("1.0.0", a));
    REQUIRE(semver::parse("2.0.0", b));
    REQUIRE((a <=> b) == std::weak_ordering::less);
  }

  SUBCASE("greater") {
    REQUIRE(semver::parse("2.0.0", a));
    REQUIRE(semver::parse("1.0.0", b));
    REQUIRE((a <=> b) == std::weak_ordering::greater);

    REQUIRE(semver::parse("1.0.0",       a));
    REQUIRE(semver::parse("1.0.0-alpha", b));
    REQUIRE((a <=> b) == std::weak_ordering::greater);
  }

  SUBCASE("build metadata ignored in <=>") {
    REQUIRE(semver::parse("1.0.0+build.1",   a));
    REQUIRE(semver::parse("1.0.0+build.999", b));
    REQUIRE((a <=> b) == std::weak_ordering::equivalent);
  }

  SUBCASE("mixed component types") {
    const semver::version<std::uint8_t> narrow{1, 2, 3, "alpha"};
    const semver::version<std::uint64_t> wide{1, 2, 3, "beta"};
    static_assert(std::is_same_v<decltype(narrow <=> wide), std::weak_ordering>);
    REQUIRE((narrow <=> wide) == std::weak_ordering::less);
    REQUIRE((wide <=> narrow) == std::weak_ordering::greater);
  }
}
#endif

TEST_CASE("std::sort compatibility") {
  std::vector<semver::version<>> vs(5);
  REQUIRE(semver::parse("2.0.0",       vs[0]));
  REQUIRE(semver::parse("0.9.0",       vs[1]));
  REQUIRE(semver::parse("1.0.0-alpha", vs[2]));
  REQUIRE(semver::parse("1.0.0",       vs[3]));
  REQUIRE(semver::parse("1.0.0-beta",  vs[4]));

  std::sort(vs.begin(), vs.end());

  constexpr std::array<std::string_view, 5> expected_strs = {{
    "0.9.0", "1.0.0-alpha", "1.0.0-beta", "1.0.0", "2.0.0"
  }};
  for (std::size_t i = 0; i < expected_strs.size(); ++i) {
    semver::version<> expected;
    REQUIRE(semver::parse(expected_strs[i], expected));
    CHECK(vs[i] == expected);
  }
}

TEST_CASE("std::set deduplication") {
  std::set<semver::version<>> s;
  semver::version<> v1, v2, v3, v4;
  REQUIRE(semver::parse("1.0.0",       v1));
  REQUIRE(semver::parse("2.0.0",       v2));
  REQUIRE(semver::parse("1.0.0",       v3));
  REQUIRE(semver::parse("1.0.0+build", v4));

  s.insert(v1);
  s.insert(v2);
  s.insert(v3);
  REQUIRE(s.size() == 2);

  s.insert(v4);
  REQUIRE(s.size() == 2);
}
TEST_CASE("is_prerelease and has_build_metadata") {
  SUBCASE("plain version has neither") {
    version<> v;
    REQUIRE(parse("1.2.3", v));
    REQUIRE_FALSE(v.is_prerelease());
    REQUIRE_FALSE(v.has_build_metadata());
  }

  SUBCASE("version with prerelease tag") {
    version<> v;
    REQUIRE(parse("1.2.3-alpha.1", v));
    REQUIRE(v.is_prerelease());
    REQUIRE_FALSE(v.has_build_metadata());
  }

  SUBCASE("version with build metadata") {
    version<> v;
    REQUIRE(parse("1.2.3+build.1", v));
    REQUIRE_FALSE(v.is_prerelease());
    REQUIRE(v.has_build_metadata());
  }

  SUBCASE("version with both") {
    version<> v;
    REQUIRE(parse("1.2.3-rc.1+sha.abc", v));
    REQUIRE(v.is_prerelease());
    REQUIRE(v.has_build_metadata());
  }
}

TEST_CASE("compare_with_build") {
  SUBCASE("identical versions with same build return 0") {
    version<> a, b;
    REQUIRE(parse("1.0.0+build.1", a));
    REQUIRE(parse("1.0.0+build.1", b));
    REQUIRE(compare_with_build(a, b) == 0);
  }

  SUBCASE("identical versions with different build are not equal") {
    version<> a, b;
    REQUIRE(parse("1.0.0+build.1", a));
    REQUIRE(parse("1.0.0+build.2", b));
    REQUIRE(compare_with_build(a, b) != 0);
  }

  SUBCASE("lower version is less even with large build metadata") {
    version<> a, b;
    REQUIRE(parse("1.0.0+build.99", a));
    REQUIRE(parse("2.0.0+build.1", b));
    REQUIRE(compare_with_build(a, b) < 0);
  }

  SUBCASE("no build metadata sorts before build metadata") {
    version<> a, b;
    REQUIRE(parse("1.0.0", a));
    REQUIRE(parse("1.0.0+build", b));
    REQUIRE(compare_with_build(a, b) < 0);
  }
}

TEST_CASE("compare_with_build includes build metadata") {
  SUBCASE("same base, different build metadata") {
    REQUIRE(compare_with_build(from_string("1.0.0+build.1"), from_string("1.0.0+build.2")) == -1);
    REQUIRE(compare_with_build(from_string("1.0.0+build.2"), from_string("1.0.0+build.1")) ==  1);
    REQUIRE(compare_with_build(from_string("1.0.0+build.1"), from_string("1.0.0+build.1")) ==  0);
    REQUIRE(compare_with_build(from_string("1.0.0+build.10"), from_string("1.0.0+build.2")) == -1);
  }

  SUBCASE("build metadata is compared as text") {
    struct row {
      const char* lhs;
      const char* rhs;
      int expected;
    };
    constexpr row cases[] = {
      {"1.2.3+10", "1.2.3+9", -1},
      {"1.2.3+a.10", "1.2.3+a.9", -1},
      {"1.2.3+1", "1.2.3+a", -1},
      {"1.2.3+a", "1.2.3+a.1", -1},
      {"1.2.3+1.a", "1.2.3+1", 1},
      {"1.2.3+b", "1.2.3+a.1", 1},
      {"1.2.3+99999999999999999999", "1.2.3+100000000000000000000", 1},
      {"1.2.3+0010", "1.2.3+9", -1},
      {"1.2.3+-1", "1.2.3+1", -1},
      {"1.2.3", "1.2.3+0", -1},
      {"1.2.3+007", "1.2.3+7", -1},
      {"1.2.3+0", "1.2.3+00", -1},
    };
    for (const auto& c : cases) {
      CAPTURE(c.lhs);
      CAPTURE(c.rhs);
      CHECK(compare_with_build(from_string(c.lhs), from_string(c.rhs)) == c.expected);
      CHECK(compare_with_build(from_string(c.rhs), from_string(c.lhs)) == -c.expected);
    }
  }

  SUBCASE("different versions override build metadata ordering") {
    REQUIRE(compare_with_build(from_string("2.0.0+zzz"), from_string("1.0.0+aaa")) == 1);
    REQUIRE(compare_with_build(from_string("1.0.0+zzz"), from_string("2.0.0+aaa")) == -1);
  }

  SUBCASE("no build metadata equals empty build metadata") {
    REQUIRE(compare_with_build(from_string("1.0.0"), from_string("1.0.0")) == 0);
    REQUIRE(compare_with_build(from_string("1.0.0+build"), from_string("1.0.0")) == 1);
    REQUIRE(compare_with_build(from_string("1.0.0"), from_string("1.0.0+build")) == -1);
  }
}

TEST_CASE("diff") {
  SUBCASE("same version returns none") {
    version<> a, b;
    REQUIRE(parse("1.2.3", a));
    REQUIRE(parse("1.2.3", b));
    REQUIRE(diff(a, b) == version_change::none);
  }

  SUBCASE("major differs") {
    version<> a, b;
    REQUIRE(parse("1.0.0", a));
    REQUIRE(parse("2.0.0", b));
    REQUIRE(diff(a, b) == version_change::major);
    REQUIRE(diff(b, a) == version_change::major);
  }

  SUBCASE("minor differs") {
    version<> a, b;
    REQUIRE(parse("1.1.0", a));
    REQUIRE(parse("1.2.0", b));
    REQUIRE(diff(a, b) == version_change::minor);
  }

  SUBCASE("patch differs") {
    version<> a, b;
    REQUIRE(parse("1.0.0", a));
    REQUIRE(parse("1.0.1", b));
    REQUIRE(diff(a, b) == version_change::patch);
  }

  SUBCASE("major differs, newer has prerelease yields premajor") {
    version<> a, b;
    REQUIRE(parse("1.0.0", a));
    REQUIRE(parse("2.0.0-alpha", b));
    REQUIRE(diff(a, b) == version_change::premajor);
  }

  SUBCASE("minor differs, newer has prerelease yields preminor") {
    version<> a, b;
    REQUIRE(parse("1.0.0", a));
    REQUIRE(parse("1.1.0-beta", b));
    REQUIRE(diff(a, b) == version_change::preminor);
  }

  SUBCASE("patch differs, newer has prerelease yields prepatch") {
    version<> a, b;
    REQUIRE(parse("1.0.0", a));
    REQUIRE(parse("1.0.1-rc.1", b));
    REQUIRE(diff(a, b) == version_change::prepatch);
  }

  SUBCASE("same release, only prerelease differs yields prerelease") {
    version<> a, b;
    REQUIRE(parse("1.0.0-alpha", a));
    REQUIRE(parse("1.0.0-beta", b));
    REQUIRE(diff(a, b) == version_change::prerelease);
  }

  SUBCASE("a prerelease and a release") {
    struct row {
      const char* lhs;
      const char* rhs;
      version_change expected;
    };
    constexpr row cases[] = {
      {"1.2.3-alpha", "1.2.3", version_change::prerelease},
      {"1.2.0-alpha", "1.2.0", version_change::prerelease},
      {"1.0.0-alpha", "1.0.0", version_change::prerelease},
      {"0.0.1-alpha", "0.0.1", version_change::prerelease},
      {"0.1.0-alpha", "0.1.0", version_change::prerelease},
      {"0.0.0-alpha", "0.0.0", version_change::prerelease},
      {"1.0.0-alpha", "1.1.1", version_change::minor},
      {"0.0.0-alpha", "0.0.5", version_change::patch},
      {"1.2.0-alpha", "1.3.0", version_change::minor},
      {"1.2.3-alpha", "1.2.4", version_change::patch},
      {"1.2.3-alpha", "2.0.0", version_change::major},
      {"1.2.3-alpha+b", "1.2.3+c", version_change::prerelease},
      {"1.2.3-alpha", "1.2.4-beta", version_change::prepatch},
      {"1.2.3-alpha", "1.2.3-beta", version_change::prerelease},
      {"1.2.3", "1.2.4-alpha", version_change::prepatch},
    };
    for (const auto& c : cases) {
      CAPTURE(c.lhs);
      CAPTURE(c.rhs);
      const auto a = from_string(c.lhs);
      const auto b = from_string(c.rhs);
      CHECK(diff(a, b) == c.expected);
      CHECK(diff(b, a) == c.expected);
    }
    const version<std::uint8_t> narrow{1, 0, 0, "rc"};
    CHECK(diff(narrow, version<std::uint64_t>{1, 0, 0}) == version_change::prerelease);
    CHECK(diff(version<std::uint64_t>{1, 2, 3}, version<std::uint8_t>{1, 2, 3, "rc"}) == version_change::prerelease);
  }

  SUBCASE("same version including prerelease returns none") {
    version<> a, b;
    REQUIRE(parse("1.0.0-alpha.1", a));
    REQUIRE(parse("1.0.0-alpha.1", b));
    REQUIRE(diff(a, b) == version_change::none);
  }

  SUBCASE("build metadata is ignored") {
    version<> a, b;
    REQUIRE(parse("1.0.0+build.1", a));
    REQUIRE(parse("1.0.0+build.2", b));
    REQUIRE(diff(a, b) == version_change::none);
  }

  SUBCASE("mixed component widths compare without narrowing") {
    const version<std::uint8_t> narrow{255, 1, 2};
    const version<std::uint64_t> equal{255, 1, 2};
    const version<std::uint64_t> greater{256, 1, 2};

    REQUIRE(diff(narrow, equal) == version_change::none);
    REQUIRE(diff(narrow, greater) == version_change::major);
  }
}

TEST_CASE("compare") {
  version<> v100, v110, v200, v100pre;
  REQUIRE(parse("1.0.0",       v100));
  REQUIRE(parse("1.1.0",       v110));
  REQUIRE(parse("2.0.0",       v200));
  REQUIRE(parse("1.0.0-alpha", v100pre));

  SUBCASE("compare: equal returns 0") {
    REQUIRE(compare(v100, v100) == 0);
  }

  SUBCASE("compare: lower < higher returns -1") {
    REQUIRE(compare(v100, v110) == -1);
    REQUIRE(compare(v110, v200) == -1);
  }

  SUBCASE("compare: higher > lower returns 1") {
    REQUIRE(compare(v200, v100) == 1);
  }

  SUBCASE("compare: pre-release < release") {
    REQUIRE(compare(v100pre, v100) == -1);
    REQUIRE(compare(v100, v100pre) == 1);
  }

}

TEST_CASE("compare returns -1, 0, or 1") {
  SUBCASE("less than") {
    REQUIRE(compare(from_string("1.0.0"), from_string("2.0.0")) == -1);
    REQUIRE(compare(from_string("1.0.0-alpha"), from_string("1.0.0")) == -1);
    REQUIRE(compare(from_string("0.9.0"), from_string("1.0.0")) == -1);
  }

  SUBCASE("equal") {
    REQUIRE(compare(from_string("1.0.0"), from_string("1.0.0")) == 0);
    REQUIRE(compare(from_string("1.2.3-alpha"), from_string("1.2.3-alpha")) == 0);
  }

  SUBCASE("greater than") {
    REQUIRE(compare(from_string("2.0.0"), from_string("1.0.0")) == 1);
    REQUIRE(compare(from_string("1.0.0"), from_string("1.0.0-alpha")) == 1);
  }

  SUBCASE("prerelease ordering") {
    REQUIRE(compare(from_string("1.0.0-alpha"), from_string("1.0.0-alpha.1")) == -1);
    REQUIRE(compare(from_string("1.0.0-alpha.1"), from_string("1.0.0-alpha.beta")) == -1);
    REQUIRE(compare(from_string("1.0.0-alpha.beta"), from_string("1.0.0-beta")) == -1);
    REQUIRE(compare(from_string("1.0.0-a"), from_string("1.0.0-z")) == -1);
    REQUIRE(compare(from_string("1.0.0-z"), from_string("1.0.0-a")) == 1);
  }
}

TEST_CASE("comparison and hash laws hold for representative versions") {
  constexpr std::array<std::string_view, 16> texts{{
    "0.0.0-0", "0.0.0-alpha", "0.0.0", "1.0.0-alpha",
    "1.0.0-alpha.1", "1.0.0-alpha.beta", "1.0.0-beta",
    "1.0.0-beta.2", "1.0.0-beta.11", "1.0.0-rc.1", "1.0.0",
    "1.0.0+build.1", "1.0.0+build.2", "1.0.1", "1.1.0", "2.0.0"
  }};

  std::array<semver::version<>, texts.size()> versions;
  for (std::size_t i = 0; i < texts.size(); ++i)
    REQUIRE(semver::parse(texts[i], versions[i]));

  for (std::size_t i = 0; i < versions.size(); ++i) {
    for (std::size_t j = 0; j < versions.size(); ++j) {
      const auto ij = semver::compare(versions[i], versions[j]);
      const auto ji = semver::compare(versions[j], versions[i]);
      CAPTURE(texts[i]);
      CAPTURE(texts[j]);
      CHECK(ij == -ji);
      CHECK((ij == 0) == (versions[i] == versions[j]));
      if (versions[i] == versions[j])
        CHECK(std::hash<semver::version<>>{}(versions[i]) == std::hash<semver::version<>>{}(versions[j]));

      for (std::size_t k = 0; k < versions.size(); ++k) {
        if (ij <= 0 && semver::compare(versions[j], versions[k]) <= 0) {
          CAPTURE(texts[k]);
          CHECK(semver::compare(versions[i], versions[k]) <= 0);
        }
      }
    }
  }
}

TEST_CASE("prerelease precedence at every identifier position") {
  using semver::version;
  const std::vector<std::string> base = {"alpha", "1", "beta", "10", "x-y"};
  // Each pair is (lower, higher) for one identifier, per SemVer 2.0.0 §11.4.
  const std::vector<std::pair<std::string, std::string>> steps = {
      {"1", "2"}, {"9", "10"}, {"10", "alpha"}, {"alpha", "beta"}, {"Beta", "alpha"}, {"a-", "a-b"}, {"0", "-"}};

  const auto make = [](const std::vector<std::string>& ids) {
    std::string tag;
    for (std::size_t i = 0; i < ids.size(); ++i)
      tag += (i == 0 ? "" : ".") + ids[i];
    return version<>{1, 0, 0, tag};
  };

  for (std::size_t pos = 0; pos < base.size(); ++pos) {
    for (const auto& step : steps) {
      auto lower = base;
      auto higher = base;
      lower[pos] = step.first;
      higher[pos] = step.second;
      INFO("position ", pos, ": ", step.first, " < ", step.second);
      CHECK(make(lower) < make(higher));
      CHECK(make(higher) > make(lower));
      CHECK(make(lower) != make(higher));
      CHECK(semver::compare_with_build(make(lower), make(higher)) < 0);
    }

    // A shorter identifier list sorts first when all earlier identifiers are equal.
    const std::vector<std::string> prefix(base.begin(), base.begin() + static_cast<std::ptrdiff_t>(pos + 1));
    if (prefix.size() < base.size())
      CHECK(make(prefix) < make(base));
  }
}

TEST_CASE("prerelease tag comparison correctness") {
  // The parser rejects leading zeros, so numeric identifiers of any length compare by size first.
  SUBCASE("numeric identifiers compared by value, not length") {
    // "9" vs "10": 9 < 10, i.e. shorter string is numerically less
    const auto v9  = from_string("1.0.0-9");
    const auto v10 = from_string("1.0.0-10");
    CHECK(v9 < v10);
    CHECK(compare(v9, v10) == -1);
    const auto v99  = from_string("1.0.0-99");
    const auto v100 = from_string("1.0.0-100");
    CHECK(v99 < v100);
  }

  SUBCASE("alphanumeric identifiers compared lexicographically") {
    const auto va = from_string("1.0.0-alpha");
    const auto vb = from_string("1.0.0-beta");
    CHECK(va < vb);
    CHECK(compare(va, vb) == -1);
  }

  SUBCASE("numeric < alphanumeric (spec §11.4.1)") {
    const auto vnum  = from_string("1.0.0-1");
    const auto valph = from_string("1.0.0-alpha");
    CHECK(vnum < valph);
    CHECK(compare(vnum, valph) == -1);
  }

  SUBCASE("4-arg constructor with valid tags produces correct comparisons") {
    const version<> v0{1, 0, 0, "0"};
    const version<> v1{1, 0, 0, "1"};
    const version<> va{1, 0, 0, "alpha"};
    const version<> rel{1, 0, 0};

    CHECK(v0 < v1);
    CHECK(v1 < va);
    CHECK(va < rel);
    CHECK(v0 == version<>{1, 0, 0, "0"});
  }

  SUBCASE("4-arg constructor: empty prerelease equals no-prerelease") {
    const version<> a{1, 2, 3, ""};
    const version<> b{1, 2, 3};
    CHECK(a == b);
    CHECK(compare(a, b) == 0);
  }
}

TEST_CASE("long numeric prerelease identifiers are not narrowed") {
  using semver::version;
  const auto v = [](std::string_view pre) { return version<>{1, 0, 0, pre}; };

  CHECK(v("18446744073709551615") < v("18446744073709551616"));
  CHECK(v("99999999999999999999") < v("100000000000000000000"));
  CHECK(v("340282366920938463463374607431768211456") > v("340282366920938463463374607431768211455"));
  CHECK(v("123456789012345678901234567890") == v("123456789012345678901234567890"));
  CHECK(v("1.99999999999999999999999") < v("1.100000000000000000000000"));
  CHECK(v("99999999999999999999999999") < v("0a"));
  CHECK(v("alpha.18446744073709551616") > v("alpha.18446744073709551615"));
}
