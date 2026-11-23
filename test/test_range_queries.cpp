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
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include <semver.hpp>

namespace {
template <typename Range>
void check_minimum(const Range& range, std::string_view expected,
    semver::prerelease_policy policy = semver::prerelease_policy::exclude) {
  CAPTURE(expected);
  INFO("policy: ", policy == semver::prerelease_policy::include ? "include" : "exclude");
  const auto minimum = semver::min_version(range, policy);
  REQUIRE(minimum);
  CHECK(minimum->to_string() == expected);
}
} // namespace

TEST_CASE("satisfies") {
  semver::version v;

  SUBCASE("version in range returns true") {
    REQUIRE(semver::parse("1.5.0", v));
    REQUIRE(semver::satisfies(v, ">=1.0.0 <2.0.0"));
  }

  SUBCASE("version outside range returns false") {
    REQUIRE(semver::parse("2.0.0", v));
    REQUIRE_FALSE(semver::satisfies(v, ">=1.0.0 <2.0.0"));
  }

  SUBCASE("prerelease excluded by default") {
    REQUIRE(semver::parse("1.5.0-alpha", v));
    REQUIRE_FALSE(semver::satisfies(v, ">=1.0.0 <2.0.0"));
  }

  SUBCASE("prerelease included with include policy") {
    REQUIRE(semver::parse("1.5.0-alpha", v));
    REQUIRE(semver::satisfies(v, ">=1.0.0-alpha <2.0.0", semver::prerelease_policy::include));
  }

  SUBCASE("invalid range string returns false") {
    REQUIRE(semver::parse("1.0.0", v));
    REQUIRE_FALSE(semver::satisfies(v, "not a range"));
  }

  SUBCASE("OR-separated ranges") {
    REQUIRE(semver::parse("2.5.0", v));
    REQUIRE(semver::satisfies(v, "<1.0.0 || >=2.0.0"));
  }
}

namespace {
using namespace semver;

TEST_CASE("range_set contains agrees with string satisfies") {
  range_set<> rs;
  REQUIRE(parse("^1.2.0", rs));

  const auto v_in   = from_string("1.5.0");
  const auto v_out  = from_string("2.0.0");
  const auto v_pre  = from_string("1.5.0-alpha");

  SUBCASE("matches version in range") {
    CHECK(rs.contains(v_in));
  }

  SUBCASE("rejects version out of range") {
    CHECK_FALSE(rs.contains(v_out));
  }

  SUBCASE("exclude policy blocks prereleases by default") {
    CHECK_FALSE(rs.contains(v_pre));
  }

  SUBCASE("include policy allows prerelease when range bounds are satisfied") {
    // Including prereleases bypasses the admission filter, not the range bounds.
    CHECK(rs.contains(v_pre, prerelease_policy::include));

    const auto v_above = from_string("2.0.0-alpha");
    CHECK_FALSE(rs.contains(v_above, prerelease_policy::include));
  }

  SUBCASE("string satisfies and pre-parsed contains agree") {
    for (const auto& s : {"1.2.0", "1.5.0", "2.0.0", "1.2.0-0"}) {
      const auto v = try_parse(s);
      REQUIRE(v.has_value());
      CHECK(rs.contains(*v) == satisfies(*v, "^1.2.0"));
    }
  }
}

TEST_CASE("satisfies with advanced range syntax") {
  SUBCASE("tilde via satisfies") {
    const auto v = from_string("1.2.5");
    CHECK(satisfies(v, "~1.2.3"));
    CHECK_FALSE(satisfies(v, "~1.3.0"));
  }

  SUBCASE("caret via satisfies") {
    const auto v = from_string("1.9.0");
    CHECK(satisfies(v, "^1.2.3"));
    CHECK_FALSE(satisfies(v, "^2.0.0"));
  }

  SUBCASE("partial range via satisfies") {
    const auto v = from_string("1.5.0");
    CHECK(satisfies(v, "1.*"));
    CHECK_FALSE(satisfies(v, "2.*"));
  }
}
} // namespace

namespace {
template <typename I1, typename I2, typename I3>
void check_satisfies_matches_contains(const version<I1, I2, I3>& v, std::string_view range) {
  CAPTURE(range);
  INFO("version: ", v.to_string());
  const auto parsed = try_parse_range<I1, I2, I3>(range);
  for (const auto policy : {prerelease_policy::exclude, prerelease_policy::include}) {
    INFO("policy: ", policy == prerelease_policy::include ? "include" : "exclude");
    CHECK(satisfies(v, range, policy) == (parsed && parsed->contains(v, policy)));
  }
}
} // namespace

TEST_CASE("satisfies checks the whole range without storing it") {
  SUBCASE("branches after a match are still validated") {
    const auto v = from_string("1.2.3");
    REQUIRE(satisfies(v, "1.2.3"));
    for (const auto range : {"1.2.3 || garbage", "1.2.3 || >=", "1.2.3 ||", "1.2.3 )", "1.2.3 || 1 - 2 3", "1.2.3 || !=1.2", "1.2.3 || 1.2+b", "1.2.3 || 1.2.3-"}) {
      CAPTURE(range);
      CHECK_FALSE(satisfies(v, range));
      CHECK_FALSE(satisfies(v, range, prerelease_policy::include));
    }
  }

  SUBCASE("a later bound outside the component types rejects the range") {
    const version<std::uint8_t, std::uint8_t, std::uint8_t> v{1, 2, 3};
    CHECK(satisfies(v, "1.2.3 || 255.255.255"));
    CHECK_FALSE(satisfies(v, "1.2.3 || 256.0.0"));
    CHECK_FALSE(satisfies(v, "1.2.3 || ^255"));
    CHECK_FALSE(satisfies(v, "1.2.3 || 0.0.0 - 255.255.256"));
  }

  SUBCASE("a prerelease bound anywhere in its branch admits prereleases") {
    const auto v = from_string("1.2.3-beta");
    CHECK(satisfies(v, ">=1.0.0 <=1.2.3-rc"));
    CHECK(satisfies(v, "<2 >=1.0.0 >=1.2.3-alpha"));
    CHECK_FALSE(satisfies(v, "<2 || >=1.2.3-gamma"));
    CHECK_FALSE(satisfies(v, "<2 !=1.2.3-x"));
    CHECK_FALSE(satisfies(v, "<2 >=1.2.4-alpha"));
    CHECK(satisfies(v, "<2 !=1.2.3-x", prerelease_policy::include));
  }

  SUBCASE("input limit, empty input, and embedded NUL") {
    const auto v = from_string("1.2.3");
    CHECK_FALSE(satisfies(v, ""));
    CHECK_FALSE(satisfies(v, "  "));
    CHECK(satisfies(v, std::string(SEMVER_MAX_INPUT_LENGTH - 1, ' ') + "*"));
    CHECK_FALSE(satisfies(v, std::string(SEMVER_MAX_INPUT_LENGTH, ' ') + "*"));
    CHECK_FALSE(satisfies(v, std::string_view{"1.2.3\0", 6}));
  }

  SUBCASE("agrees with parse and contains") {
    const char* const ranges[] = {
      "*", "1.2.3", "=1.2.3-alpha", "!=1.2.3", ">=1.2.3-alpha <2", "<1.2.3-0 || >=1.2.3", "^0.2.3", "^1.2.3-beta.2", "~1.2", "1.2",
      ">1.2", "<=1.2", "1.2.3 - 2", "1.2.3-alpha - 1.2.3", "1.2 - 2.3.4-rc", ">=1.2.3-rc <1.2.3 || 1.2.3-alpha", ">*", "<0.0.0-0",
      "^0.0.254", "255.255 - 255.255.255", ">=v1.2.3-alpha+build <v2", "1.2.3 || x.y", "1 2", "",
    };
    const char* const versions[] = {"0.0.0-0", "0.0.0", "0.0.254", "0.2.3-0", "0.2.3", "0.2.4-a", "1.2.2", "1.2.3-0", "1.2.3-alpha",
      "1.2.3-beta.2", "1.2.3-rc", "1.2.3", "1.2.4-0", "1.3.0-0", "1.9.9", "2.0.0-0", "2.3.4-rc", "2.3.4", "255.255.255-0", "255.255.255"};
    for (const auto range : ranges) {
      for (const auto text : versions) {
        check_satisfies_matches_contains(from_string(text), range);
        version<std::uint8_t, std::uint16_t, std::uint8_t> narrow;
        REQUIRE(parse(text, narrow));
        check_satisfies_matches_contains(narrow, range);
      }
    }
  }
}

TEST_CASE("prerelease_policy") {
  // Ranges exclude prereleases by default when no comparator targets a
  // prerelease with the same M.m.p tuple.
  semver::range_set<> rs;
  REQUIRE(semver::parse(">=1.0.0 <2.0.0", rs));

  semver::version v_pre, v_rel;
  REQUIRE(semver::parse("1.5.0-alpha", v_pre));
  REQUIRE(semver::parse("1.5.0", v_rel));

  SUBCASE("exclude policy excludes prerelease versions") {
    REQUIRE_FALSE(rs.contains(v_pre, semver::prerelease_policy::exclude));
    REQUIRE(rs.contains(v_rel, semver::prerelease_policy::exclude));
  }

  SUBCASE("include policy allows prerelease versions") {
    REQUIRE(rs.contains(v_pre, semver::prerelease_policy::include));
    REQUIRE(rs.contains(v_rel, semver::prerelease_policy::include));
  }

}

TEST_CASE("max_satisfying and min_satisfying") {
  using V = semver::version<std::uint64_t>;
  std::vector<V> vs;
  for (auto s : {"1.0.0", "1.2.0", "1.5.0", "2.0.0", "2.1.0"}) {
    V v;
    REQUIRE(semver::parse(s, v));
    vs.push_back(v);
  }

  semver::range_set<> rs;
  REQUIRE(semver::parse(">=1.0.0 <2.0.0", rs));

  SUBCASE("max_satisfying returns iterator to highest matching version") {
    const auto it = semver::max_satisfying(vs.begin(), vs.end(), rs);
    REQUIRE(it != vs.end());
    V expected;
    REQUIRE(semver::parse("1.5.0", expected));
    REQUIRE(*it == expected);
  }

  SUBCASE("min_satisfying returns iterator to lowest matching version") {
    const auto it = semver::min_satisfying(vs.begin(), vs.end(), rs);
    REQUIRE(it != vs.end());
    V expected;
    REQUIRE(semver::parse("1.0.0", expected));
    REQUIRE(*it == expected);
  }

  SUBCASE("max_satisfying returns last when nothing satisfies") {
    semver::range_set<> empty_match;
    REQUIRE(semver::parse(">9.0.0", empty_match));
    REQUIRE(semver::max_satisfying(vs.begin(), vs.end(), empty_match) == vs.end());
  }

  SUBCASE("min_satisfying returns last when nothing satisfies") {
    semver::range_set<> empty_match;
    REQUIRE(semver::parse(">9.0.0", empty_match));
    REQUIRE(semver::min_satisfying(vs.begin(), vs.end(), empty_match) == vs.end());
  }

  SUBCASE("empty range returns last") {
    REQUIRE(semver::max_satisfying(vs.end(), vs.end(), rs) == vs.end());
    REQUIRE(semver::min_satisfying(vs.end(), vs.end(), rs) == vs.end());
  }

  SUBCASE("the algorithms accept forward iterators") {
    std::forward_list<V> forward_versions{
      semver::from_string<std::uint64_t>("2.0.0"),
      semver::from_string<std::uint64_t>("1.5.0"),
      semver::from_string<std::uint64_t>("1.0.0")
    };

    const auto lowest = semver::min_satisfying(forward_versions.begin(), forward_versions.end(), rs);
    const auto highest = semver::max_satisfying(forward_versions.begin(), forward_versions.end(), rs);

    REQUIRE(lowest != forward_versions.end());
    REQUIRE(highest != forward_versions.end());
    CHECK(lowest->to_string() == "1.0.0");
    CHECK(highest->to_string() == "1.5.0");
  }
}

namespace {
using namespace semver;

TEST_CASE("min_satisfying and max_satisfying scan unsorted input") {
  const std::array<version<>, 4> vs = {from_string("1.0.0"), from_string("1.2.3"), from_string("2.0.0"), from_string("0.9.0")};
  struct row { std::string_view range, minimum, maximum; };
  constexpr row cases[] = {
    {">=1.0.0 <2.0.0", "1.0.0", "1.2.3"},
    {"=0.9.0", "0.9.0", "0.9.0"},
    {">=3.0.0", "", ""},
  };
  for (const auto& c : cases) {
    CAPTURE(c.range);
    const auto range = try_parse_range(c.range);
    REQUIRE(range);
    const auto low = min_satisfying(vs.begin(), vs.end(), *range);
    const auto high = max_satisfying(vs.begin(), vs.end(), *range);
    if (c.minimum.empty()) {
      CHECK(low == vs.end());
      CHECK(high == vs.end());
    } else {
      REQUIRE(low != vs.end());
      REQUIRE(high != vs.end());
      CHECK(low->to_string() == c.minimum);
      CHECK(high->to_string() == c.maximum);
    }
    CHECK(min_satisfying(vs.begin(), vs.begin(), *range) == vs.begin());
    CHECK(max_satisfying(vs.begin(), vs.begin(), *range) == vs.begin());
  }
}

TEST_CASE("max_satisfying and min_satisfying with prerelease policy") {
  std::array<version<>, 3> vs = {from_string("1.0.0-alpha"), from_string("1.0.0"), from_string("2.0.0-beta")};
  range_set<> rs;
  REQUIRE(parse(">=1.0.0-alpha <=2.0.0", rs));

  SUBCASE("exclude policy skips pre-releases") {
    const auto mx = max_satisfying(vs.begin(), vs.end(), rs, prerelease_policy::exclude);
    REQUIRE(mx != vs.end());
    REQUIRE(mx->to_string() == "1.0.0");
  }

  SUBCASE("include policy includes pre-releases") {
    const auto mx = max_satisfying(vs.begin(), vs.end(), rs, prerelease_policy::include);
    REQUIRE(mx != vs.end());
    REQUIRE(mx->to_string() == "2.0.0-beta");
  }

  SUBCASE("min_satisfying forwards the prerelease policy") {
    range_set<> any;
    REQUIRE(parse("*", any));

    const auto excluded = min_satisfying(vs.begin(), vs.end(), any);
    REQUIRE(excluded != vs.end());
    REQUIRE(excluded->to_string() == "1.0.0");

    const auto included = min_satisfying(vs.begin(), vs.end(), any, prerelease_policy::include);
    REQUIRE(included != vs.end());
    REQUIRE(included->to_string() == "1.0.0-alpha");
  }
}

TEST_CASE("max_satisfying and min_satisfying with advanced ranges") {
  const std::array<version<>, 5> pool = {
    from_string("1.0.0"), from_string("1.2.0"), from_string("1.3.0"),
    from_string("2.0.0"), from_string("2.5.0")
  };

  SUBCASE("tilde") {
    range_set<> rs; REQUIRE(parse("~1.2", rs));
    const auto hi = max_satisfying(pool.begin(), pool.end(), rs);
    const auto lo = min_satisfying(pool.begin(), pool.end(), rs);
    REQUIRE(hi != pool.end());
    REQUIRE(lo != pool.end());
    CHECK(hi->to_string() == "1.2.0");
    CHECK(lo->to_string() == "1.2.0");
  }

  SUBCASE("caret") {
    range_set<> rs; REQUIRE(parse("^1.0.0", rs));
    const auto hi = max_satisfying(pool.begin(), pool.end(), rs);
    const auto lo = min_satisfying(pool.begin(), pool.end(), rs);
    REQUIRE(hi != pool.end());
    REQUIRE(lo != pool.end());
    CHECK(hi->to_string() == "1.3.0");
    CHECK(lo->to_string() == "1.0.0");
  }

  SUBCASE("partial range") {
    range_set<> rs; REQUIRE(parse("2.*", rs));
    const auto hi = max_satisfying(pool.begin(), pool.end(), rs);
    const auto lo = min_satisfying(pool.begin(), pool.end(), rs);
    REQUIRE(hi != pool.end());
    REQUIRE(lo != pool.end());
    CHECK(hi->to_string() == "2.5.0");
    CHECK(lo->to_string() == "2.0.0");
  }

  SUBCASE("no match returns end iterator") {
    range_set<> rs; REQUIRE(parse("~9.0.0", rs));
    CHECK(max_satisfying(pool.begin(), pool.end(), rs) == pool.end());
    CHECK(min_satisfying(pool.begin(), pool.end(), rs) == pool.end());
  }
}
} // namespace

TEST_CASE("range matching supports mixed component types") {
  SUBCASE("candidate components are never narrowed to range storage") {
    semver::range_set<> rs;
    REQUIRE(semver::parse(">=1", rs));

    const semver::version<std::uint64_t> wide{
      static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max()) + 1, 0, 0};
    REQUIRE(rs.contains(wide));
  }

  SUBCASE("wide range storage accepts a narrow candidate") {
    semver::range_set<std::uint64_t> rs;
    REQUIRE(semver::parse(">=1 <2", rs));

    const semver::version<std::uint8_t> narrow{1, 2, 3};
    REQUIRE(rs.contains(narrow));
  }

  SUBCASE("mixed prerelease matching keeps the same-core filter") {
    semver::range_set<std::uint8_t> rs;
    REQUIRE(semver::parse(">=1.2.3-alpha <2", rs));

    const semver::version<std::uint64_t> same_core{1, 2, 3, "beta"};
    const semver::version<std::uint64_t> other_core{1, 2, 4, "beta"};
    REQUIRE(rs.contains(same_core));
    REQUIRE_FALSE(rs.contains(other_core));
    REQUIRE(rs.contains(other_core, semver::prerelease_policy::include));
  }

  SUBCASE("heterogeneous component storage preserves each boundary") {
    using mixed_version = semver::version<std::uint8_t, std::uint16_t, std::uint32_t>;
    using mixed_range = semver::range_set<std::uint8_t, std::uint16_t, std::uint32_t>;

    mixed_version boundary;
    REQUIRE(semver::parse("255.65535.4294967295", boundary));
    CHECK(boundary.major() == std::numeric_limits<std::uint8_t>::max());
    CHECK(boundary.minor() == std::numeric_limits<std::uint16_t>::max());
    CHECK(boundary.patch() == std::numeric_limits<std::uint32_t>::max());

    for (const auto overflow : {"256.0.0", "1.65536.0", "1.2.4294967296"}) {
      const auto result = semver::parse(overflow, boundary);
      CHECK_FALSE(result);
      CHECK(result.ec == std::errc::result_out_of_range);
    }

    mixed_range strict;
    REQUIRE(semver::parse(">1.65535.4294967295", strict));
    const auto minimum = semver::min_version(strict);
    REQUIRE(minimum.has_value());
    CHECK(minimum->to_string() == "2.0.0");
  }

  SUBCASE("intersects widens each component independently") {
    semver::range_set<std::uint16_t, std::uint8_t, std::uint8_t> wide_major;
    semver::range_set<std::uint8_t, std::uint16_t, std::uint8_t> wide_minor;
    REQUIRE(semver::parse(">=256.1.0 <300", wide_major));
    REQUIRE(semver::parse(">=200.300.0", wide_minor));
    CHECK(semver::intersects(wide_major, wide_minor));
    CHECK(semver::intersects(wide_minor, wide_major));
  }
}

TEST_CASE("min_version returns the lowest representable match") {
  SUBCASE("union branches retain their own prerelease filters") {
    for (const auto text : {
      "* || >=0.0.0-alpha <0.0.0",
      ">=0.0.0-alpha <0.0.0 || *",
      ">3.0.0 <2 || * || >=0.0.0-alpha <0.0.0"
    }) {
      CAPTURE(text);
      const auto rs = semver::try_parse_range(text);
      REQUIRE(rs);
      const auto excluded = semver::min_version(*rs);
      const auto included = semver::min_version(*rs, semver::prerelease_policy::include);
      REQUIRE(excluded);
      REQUIRE(included);
      CHECK(excluded->to_string() == "0.0.0-alpha");
      CHECK(included->to_string() == "0.0.0-0");
    }
  }

  SUBCASE("any range follows prerelease policy") {
    semver::range_set<> rs;
    REQUIRE(semver::parse("*", rs));
    check_minimum(rs, "0.0.0");
    check_minimum(rs, "0.0.0-0", semver::prerelease_policy::include);
  }

  SUBCASE("strict and excluded lower bounds advance to the next candidate") {
    semver::range_set<> rs;
    REQUIRE(semver::parse(">=1 <2 !=1.0.0 !=1.0.1", rs));
    check_minimum(rs, "1.0.2");
    check_minimum(rs, "1.0.0-0", semver::prerelease_policy::include);

    REQUIRE(semver::parse("!=0.0.0", rs));
    check_minimum(rs, "0.0.1");
    check_minimum(rs, "0.0.0-0", semver::prerelease_policy::include);

    REQUIRE(semver::parse(">1.2.3 <2", rs));
    check_minimum(rs, "1.2.4");
    check_minimum(rs, "1.2.4-0", semver::prerelease_policy::include);
  }

  SUBCASE("strict lower bounds carry across component limits") {
    semver::range_set<std::uint8_t> rs;
    REQUIRE(semver::parse(">1.2.255", rs));
    check_minimum(rs, "1.3.0");

    REQUIRE(semver::parse(">1.255.255", rs));
    check_minimum(rs, "2.0.0");
  }

  SUBCASE("explicit prerelease boundary has an exact successor") {
    semver::range_set<> rs;
    REQUIRE(semver::parse(">1.2.3-alpha <1.2.3", rs));
    check_minimum(rs, "1.2.3-alpha.0");

    REQUIRE(semver::parse(">0.0.0-0 <0.0.0-0.0", rs));
    REQUIRE_FALSE(semver::min_version(rs).has_value());
  }

  SUBCASE("OR branches choose the global minimum") {
    semver::range_set<> rs;
    REQUIRE(semver::parse(">=3 || >=1.2 <2", rs));
    check_minimum(rs, "1.2.0");
  }

  SUBCASE("empty and unrepresentable sets return nullopt") {
    semver::range_set<> empty;
    REQUIRE_FALSE(semver::min_version(empty).has_value());

    semver::range_set<std::uint8_t> above_max;
    REQUIRE(semver::parse(">255.255.255", above_max));
    REQUIRE_FALSE(semver::min_version(above_max).has_value());
  }
}

TEST_CASE("intersects checks whether two range sets share a version") {
  SUBCASE("overlapping, touching, and disjoint bounds") {
    semver::range_set<> lhs, rhs;
    REQUIRE(semver::parse(">=1 <2", lhs));
    REQUIRE(semver::parse(">=1.5 <3", rhs));
    REQUIRE(semver::intersects(lhs, rhs));

    REQUIRE(semver::parse("<=1.0.0", lhs));
    REQUIRE(semver::parse(">=1.0.0", rhs));
    REQUIRE(semver::intersects(lhs, rhs));

    REQUIRE(semver::parse("<1.0.0", lhs));
    REQUIRE_FALSE(semver::intersects(lhs, rhs));
  }

  SUBCASE("OR branches and exclusions are respected") {
    semver::range_set<> lhs, rhs;
    REQUIRE(semver::parse("<1 || >=3 <4", lhs));
    REQUIRE(semver::parse(">=2 <3.5", rhs));
    REQUIRE(semver::intersects(lhs, rhs));

    REQUIRE(semver::parse("1.2.3", lhs));
    REQUIRE(semver::parse("!=1.2.3", rhs));
    REQUIRE_FALSE(semver::intersects(lhs, rhs));
  }

  SUBCASE("prerelease filters apply independently") {
    semver::range_set<> lhs, rhs;
    REQUIRE(semver::parse(">=1.0.0-alpha <1.0.0", lhs));
    REQUIRE(semver::parse("<1.0.0", rhs));
    REQUIRE_FALSE(semver::intersects(lhs, rhs));
    REQUIRE(semver::intersects(lhs, rhs, semver::prerelease_policy::include));

    REQUIRE(semver::parse(">1.0.0-beta <1.0.0", rhs));
    REQUIRE(semver::intersects(lhs, rhs));
  }

  SUBCASE("a generated prerelease floor can be the only overlap") {
    semver::range_set<> lhs, rhs;
    REQUIRE(semver::parse(">=1", lhs));
    REQUIRE(semver::parse("<1.0.0", rhs));
    REQUIRE_FALSE(semver::intersects(lhs, rhs));
    REQUIRE(semver::intersects(lhs, rhs, semver::prerelease_policy::include));
  }

  SUBCASE("strict lower bound witnesses carry across component limits") {
    semver::range_set<std::uint8_t> lhs, rhs;
    REQUIRE(semver::parse(">1.2.255 <2", lhs));
    REQUIRE(semver::parse(">=1.3.0 <2", rhs));
    REQUIRE(semver::intersects(lhs, rhs));
  }

  SUBCASE("bounded intersections can require a patch wider than stored bounds") {
    semver::range_set<std::uint8_t> lhs, rhs;
    REQUIRE(semver::parse(">1.2.255 <1.3.0-0", lhs));
    REQUIRE(semver::parse("*", rhs));
    const semver::version<> witness{1, 2, 256};
    REQUIRE(lhs.contains(witness));
    REQUIRE(rhs.contains(witness));
    REQUIRE_FALSE(semver::min_version(lhs).has_value());
    for (const auto policy : {semver::prerelease_policy::exclude, semver::prerelease_policy::include}) {
      CHECK(semver::intersects(lhs, rhs, policy));
      CHECK(semver::intersects(rhs, lhs, policy));
    }

    REQUIRE(semver::parse("<1.2.255 || >=1.3.0-0", rhs));
    CHECK_FALSE(semver::intersects(lhs, rhs, semver::prerelease_policy::include));
  }

  SUBCASE("bounded intersections do not require materializing a uint64 successor") {
    semver::range_set<std::uint64_t> lhs, rhs;
    REQUIRE(semver::parse(">1.2.18446744073709551615 <1.3.0-0", lhs));
    REQUIRE(semver::parse("*", rhs));
    REQUIRE_FALSE(semver::min_version(lhs).has_value());
    CHECK(semver::intersects(lhs, rhs));
    CHECK(semver::intersects(rhs, lhs));

    REQUIRE(semver::parse("<=1.2.18446744073709551615", rhs));
    CHECK_FALSE(semver::intersects(lhs, rhs));
    REQUIRE(semver::parse("1.2.18446744073709551615", rhs));
    CHECK_FALSE(semver::intersects(lhs, rhs));
    REQUIRE(semver::parse("!=1.2.18446744073709551615", rhs));
    CHECK(semver::intersects(lhs, rhs));
  }

  SUBCASE("adjacent versions leave no hidden value") {
    semver::range_set<> lhs, rhs;
    REQUIRE(semver::parse(">1.0.0-alpha", lhs));
    REQUIRE(semver::parse("<1.0.0-alpha.0", rhs));
    REQUIRE_FALSE(semver::intersects(lhs, rhs));

    REQUIRE(semver::parse(">1.0.0", lhs));
    REQUIRE(semver::parse("<1.0.1-0", rhs));
    REQUIRE_FALSE(semver::intersects(lhs, rhs, semver::prerelease_policy::include));
  }

  SUBCASE("an any range does not opt into prereleases by default") {
    semver::range_set<> prereleases, any;
    REQUIRE(semver::parse("<0.0.0", prereleases));
    REQUIRE(semver::parse("*", any));
    REQUIRE_FALSE(semver::intersects(prereleases, any));
    REQUIRE(semver::intersects(prereleases, any, semver::prerelease_policy::include));
  }

  SUBCASE("mixed storage types and unbounded tails") {
    semver::range_set<std::uint8_t> narrow;
    semver::range_set<std::uint16_t> wide;
    REQUIRE(semver::parse(">255.255.255", narrow));
    REQUIRE(semver::parse(">=256", wide));
    REQUIRE(semver::intersects(narrow, wide));
  }

  SUBCASE("unbounded narrow ranges intersect beyond their storage types") {
    semver::range_set<std::uint8_t> lhs, rhs;
    REQUIRE(semver::parse(">255.255.255", lhs));
    REQUIRE(semver::parse(">255.255.255", rhs));
    REQUIRE_FALSE(semver::min_version(lhs).has_value());
    REQUIRE_FALSE(semver::min_version(rhs).has_value());
    CHECK(semver::intersects(lhs, rhs));
  }

  SUBCASE("default-constructed range intersects nothing") {
    semver::range_set<> empty, any;
    REQUIRE(semver::parse("*", any));
    REQUIRE_FALSE(semver::intersects(empty, any));
  }

  SUBCASE("representative ranges are symmetric") {
    constexpr std::array<std::string_view, 12> cases = {{
      "*", "<1", ">=1 <2", "1.2", "~1.2", "^0.2.3",
      ">=1.0.0-alpha <1.0.0", "!=1.2.3", "<1 || >=3", "1.2.3",
      ">=1 <2 !=1.5.0", "^0.0.3 || 2.x"
    }};
    constexpr std::array policies = {
      semver::prerelease_policy::exclude,
      semver::prerelease_policy::include
    };

    std::array<semver::range_set<>, cases.size()> ranges;
    for (std::size_t i = 0; i < cases.size(); ++i)
      REQUIRE(semver::parse(cases[i], ranges[i]));

    for (std::size_t i = 0; i < ranges.size(); ++i) {
      for (std::size_t j = 0; j < ranges.size(); ++j) {
        for (const auto policy : policies) {
          const auto include_prereleases = policy == semver::prerelease_policy::include;
          CAPTURE(cases[i]);
          CAPTURE(cases[j]);
          CAPTURE(include_prereleases);
          CHECK(semver::intersects(ranges[i], ranges[j], policy) == semver::intersects(ranges[j], ranges[i], policy));
        }
      }
    }
  }
}

TEST_CASE("gtr and ltr compare a version with every version a range admits") {
  using semver::prerelease_policy;
  const auto range = [](std::string_view text) {
    const auto rs = semver::try_parse_range(text);
    REQUIRE(rs);
    return *rs;
  };
  const auto version = [](std::string_view text) {
    const auto v = semver::try_parse(text);
    REQUIRE(v);
    return *v;
  };
  struct row {
    std::string_view version;
    std::string_view range;
    bool gtr_exclude, gtr_include, ltr_exclude, ltr_include;
  };
  // Rows that differ from node-semver 7.8.5 are marked. node-semver outside() is exact only for non-empty ranges
  // and versions that are not prereleases between admitted releases.
  constexpr row rows[] = {
    {"2.0.0", "^1", true, true, false, false},
    {"1.9.9", "^1", false, false, false, false},
    {"2.0.0-0", "^1", true, true, false, false},
    {"2.0.0-0", "<2.0.0", true, false, false, false},
    {"2.0.0-0", "<=2.0.0-0", false, false, false, false},
    {"1.0.0", "<1.0.0-rc", true, true, false, false},
    {"1.0.0-rc.1", "<1.0.0-rc", true, true, false, false},
    {"0.5.0", ">=1.0.0", false, false, true, true},
    {"1.0.0-rc", ">=1.0.0", false, false, true, true},
    {"9.0.0", ">=1.0.0", false, false, false, false},
    {"5.0.0", "<2 || >=3 <4", true, true, false, false},
    {"3.5.0", "<2 || >=3 <4", false, false, false, false},
    {"1.2.3", "1.2.3", false, false, false, false},
    {"1.2.3+build", "<1.2.3", true, true, false, false},
    {"1.2.3+build", "<=1.2.3", false, false, false, false},
    {"1.2.4", "1.2.3", true, true, false, false},
    {"1.2.3-alpha", "1.2.3", false, false, true, true},
    {"0.0.0", "!=1.0.0", false, false, false, false},
    {"2.0.0", "<=1.5.0 !=1.5.0", true, true, false, false},
    // node-semver: true for both by default. 1.5.0 is admitted and above the prerelease.
    {"1.2.3-beta", ">1.0.0 <2.0.0", false, false, false, false},
    {"1.2.3-beta", "1.x", false, false, false, false},
    // node-semver: true for both by default. It compares only with the >=0.0.1 lower bound.
    {"1.0.0", "~1.2.3 >=0.0.1", false, false, true, true},
    // node-semver: gtr false. The empty branch admits nothing.
    {"3.0.0", ">=1.0.0 <2.0.0 || >=3.0.0 <3.0.0", true, true, false, false},
    // node-semver: gtr true for <0.0.0-0 and ltr true for >=1.2.3 <1.2.3. An empty range gives false.
    {"0.0.0", "<0.0.0-0", false, false, false, false},
    {"1.2.3", ">=1.2.3 <1.2.3", false, false, false, false},
    {"0.0.0", ">2 <1", false, false, false, false},
  };
  for (const auto& r : rows) {
    CAPTURE(r.version);
    CAPTURE(r.range);
    const auto v = version(r.version);
    const auto rs = range(r.range);
    CHECK(semver::gtr(v, rs) == r.gtr_exclude);
    CHECK(semver::gtr(v, rs, prerelease_policy::include) == r.gtr_include);
    CHECK(semver::ltr(v, rs) == r.ltr_exclude);
    CHECK(semver::ltr(v, rs, prerelease_policy::include) == r.ltr_include);
  }

  SUBCASE("a default-constructed range admits nothing") {
    const semver::range_set<> empty;
    for (const auto policy : {prerelease_policy::exclude, prerelease_policy::include}) {
      CHECK_FALSE(semver::gtr(semver::version<>{1, 2, 3}, empty, policy));
      CHECK_FALSE(semver::ltr(semver::version<>{1, 2, 3}, empty, policy));
    }
  }

  SUBCASE("versions beyond the component types count") {
    // Only 1.2.256 and above fit, as in intersects.
    const auto gap = semver::try_parse_range<std::uint8_t>(">1.2.255 <1.3.0");
    REQUIRE(gap);
    CHECK(semver::gtr(semver::version<std::uint8_t>{2, 0, 0}, *gap));
    CHECK_FALSE(semver::ltr(semver::version<std::uint8_t>{2, 0, 0}, *gap));
    CHECK(semver::ltr(semver::version<std::uint8_t>{1, 2, 255}, *gap));
    CHECK_FALSE(semver::gtr(semver::version<std::uint8_t>{1, 2, 255}, *gap));
    CHECK(semver::ltr(semver::version<std::uint8_t>{1, 2, 255, "rc"}, *gap));
    // A range with no upper bound admits versions above any stored one.
    const auto top = semver::try_parse_range<std::uint8_t>(">=255.255.255");
    REQUIRE(top);
    CHECK_FALSE(semver::gtr(semver::version<std::uint8_t>{255, 255, 255}, *top));
    CHECK_FALSE(semver::gtr(semver::version<std::uint64_t>{256, 0, 0}, *top));
    CHECK(semver::ltr(semver::version<std::uint8_t>{255, 255, 254}, *top));
  }

  SUBCASE("mixed component types compare by value") {
    const auto narrow = semver::try_parse_range<std::uint8_t>("<=255.0.0");
    REQUIRE(narrow);
    CHECK(semver::gtr(semver::version<std::uint64_t>{255, 0, 1}, *narrow));
    CHECK_FALSE(semver::gtr(semver::version<std::uint64_t>{255, 0, 0}, *narrow));
    const auto wide = semver::try_parse_range<std::uint64_t>(">=4294967296.0.0");
    REQUIRE(wide);
    CHECK(semver::ltr(semver::version<std::uint8_t>{255, 255, 255}, *wide));
    CHECK_FALSE(semver::gtr(semver::version<std::uint8_t>{255, 255, 255}, *wide));
  }
}

TEST_CASE("subset checks that one range matches every version another range matches") {
  using semver::prerelease_policy;
  const auto range = [](std::string_view text) {
    const auto rs = semver::try_parse_range(text);
    REQUIRE(rs);
    return *rs;
  };
  struct row {
    std::string_view sub;
    std::string_view dom;
    bool exclude, include;
  };
  // Rows that differ from node-semver 7.8.5 are marked.
  constexpr row rows[] = {
    {"~1.2.3", "^1", true, true},
    {"^1", "~1.2.3", false, false},
    {"1.x", "<2 || >3", true, true},
    {"*", "*", true, true},
    {"*", ">=0.0.0", true, false},
    {"1.2.3-pre", "1.x", false, true},
    {"^1.2.3-pre", "^1.0.0-0", false, true},
    {">=1.0.0-0 <1.0.0", "*", false, true},
    {">=1 <3", ">=1 <2 || >2 <3", false, false},
    {">=1", ">=0.5 !=2.0.0", false, false},
    {">=1 !=2.0.0", ">=0.5", true, true},
    {">=1", "<5", false, false},
    {"1.2.3 || 1.2.5", ">=1.2.3 <=1.2.5", true, true},
    // node-semver: false. dom matches the versions of sub with its two branches together.
    {">=1 <3", ">=1 <2 || >=2 <3", true, true},
    // node-semver: false. sub matches no prerelease under the default policy, so 0.0.0 is its lowest version.
    {"<1", ">=0.0.0", true, false},
    // node-semver: false. A range that matches nothing is a subset of any range.
    {"<0.0.0-0", "1.x", true, true},
    {">2 <1", ">2 <1", true, true},
    {"1.x", "<0.0.0-0", false, false},
    // node-semver: true by default. 1.2.3-0 matches sub because a comparator of its tuple has a prerelease.
    {"1.2.3-0 1.x", "1.2.3", false, false},
  };
  for (const auto& r : rows) {
    CAPTURE(r.sub);
    CAPTURE(r.dom);
    const auto sub = range(r.sub);
    const auto dom = range(r.dom);
    CHECK(semver::subset(sub, dom) == r.exclude);
    CHECK(semver::subset(sub, dom, prerelease_policy::include) == r.include);
  }

  SUBCASE("a default-constructed range is a subset and has none") {
    const semver::range_set<> empty;
    const auto any = range("*");
    for (const auto policy : {prerelease_policy::exclude, prerelease_policy::include}) {
      CHECK(semver::subset(empty, any, policy));
      CHECK(semver::subset(empty, empty, policy));
      CHECK_FALSE(semver::subset(any, empty, policy));
    }
  }

  SUBCASE("versions beyond the component types count") {
    const auto narrow = [](std::string_view text) {
      const auto rs = semver::try_parse_range<std::uint8_t>(text);
      REQUIRE(rs);
      return *rs;
    };
    // Only 1.2.256 and above fit, as in intersects.
    CHECK_FALSE(semver::subset(narrow(">1.2.255 <1.3.0"), narrow("<=1.2.255")));
    CHECK(semver::subset(narrow(">1.2.255 <1.3.0"), narrow("~1.2")));
    CHECK_FALSE(semver::subset(narrow("~1.2"), narrow("<=1.2.255")));
    CHECK_FALSE(semver::subset(narrow(">=255.255.255"), narrow("255.255.255")));
    CHECK(semver::subset(narrow(">=255.255.255"), narrow(">=255.0.0 !=255.0.1")));
    // Mixed component types compare by value.
    CHECK(semver::subset(narrow("~1.2"), range(">=1.2.0 <1.2.4294967295 || ~1.2.4294967295")));
    CHECK_FALSE(semver::subset(range("~1.2"), narrow("<=1.2.254 || >1.2.255 <1.3.0")));
  }
}

TEST_CASE("range utility candidates agree with bounded exhaustive search") {
  const std::vector<std::string_view> range_texts{
    "*", "0", "1", "2", "3", "0.0", "0.1", "1.0", "1.2", "2.0",
    "0.0.0", "0.0.0-0", "0.0.0-alpha", "1.2.3", "1.2.3-alpha",
    ">0.0.0", ">0.0.0-0", ">0.0.0-alpha", ">1.2.3", ">1.2.3-alpha",
    ">=0.0.0", ">=0.0.0-alpha", ">=1.2.3", ">=1.2.3-alpha",
    "<0.0.0", "<0.0.0-alpha", "<1", "<1.2", "<1.2.3", "<1.2.3-alpha",
    "<=0.0.0", "<=0.0.0-alpha", "<=1.2.3", "<=1.2.3-alpha",
    "!=0.0.0", "!=0.0.0-0", "!=0.0.0-alpha", "!=1.2.3",
    ">=0 <1", ">=1 <2", ">=1.2 <1.3", ">=1.2.3 <2",
    ">0.0.0 <0.0.1", ">0.0.0-0 <0.0.0", ">0.0.0-alpha <0.0.0-beta",
    ">=0.0.0 !=0.0.0 <0.0.2", ">=1 <3 !=2.0.0",
    "~0", "~1", "~1.2", "~1.2.3", "^0", "^0.0.3", "^0.2.3", "^1.2.3",
    "0 || 2", ">=0 <1 || >=2 <3", ">4.4.4",
    "1.x.x", ">=1.x", "<2.*", ">*", "<*", "<=*", "^*", "^0.x", "~1.2.x",
    ">0", ">1", ">1.2", ">4.4", "<=0", "<=1", "<=1.2", "=0", "=1.2", ">1.x <=3",
    "1.2.3 - 2", "0 - 0.0.0", "1 - 1.2.3-alpha", "0.0.0-alpha - 1", "* - 1.2", "4.4.4 - *", "2 - 1", "0 - 1 || 3 - 3.1",
    "v1.2.3", ">=1.2.3-alpha+b", "v0 - v1.2.3+b"
  };
  constexpr std::array<std::string_view, 15> prereleases{{
    "", "0", "0.0", "0.0.0", "1", "1.0",
    "alpha", "alpha.0", "alpha.0.0", "alpha.1", "alpha.1.0",
    "beta", "beta.0", "z", "z.0"
  }};

  std::vector<semver::range_set<std::uint8_t>> ranges;
  ranges.reserve(range_texts.size());
  for (const auto text : range_texts) {
    const auto range = semver::try_parse_range<std::uint8_t>(text);
    CAPTURE(text);
    REQUIRE(range.has_value());
    ranges.push_back(*range);
  }

  std::vector<semver::version<std::uint8_t>> versions;
  for (std::uint8_t major = 0; major <= 6; ++major) {
    for (std::uint8_t minor = 0; minor <= 6; ++minor) {
      for (std::uint8_t patch = 0; patch <= 6; ++patch) {
        for (const auto prerelease : prereleases)
          versions.emplace_back(major, minor, patch, prerelease);
      }
    }
  }
  std::sort(versions.begin(), versions.end());
  versions.erase(std::unique(versions.begin(), versions.end()), versions.end());

  constexpr std::array policies{
    semver::prerelease_policy::exclude,
    semver::prerelease_policy::include
  };
  for (const auto policy : policies) {
    const auto include_prereleases = policy == semver::prerelease_policy::include;
    std::vector<std::vector<char>> matches(ranges.size());
    for (std::size_t i = 0; i < ranges.size(); ++i) {
      matches[i].reserve(versions.size());
      for (const auto& version : versions)
        matches[i].push_back(ranges[i].contains(version, policy));
    }
    for (std::size_t i = 0; i < ranges.size(); ++i) {
      const auto first = std::find(matches[i].begin(), matches[i].end(), 1);
      const auto last = std::find(matches[i].rbegin(), matches[i].rend(), 1);
      const auto actual_min = semver::min_version(ranges[i], policy);

      CAPTURE(range_texts[i]);
      CAPTURE(include_prereleases);
      CHECK(actual_min.has_value() == (first != matches[i].end()));
      if (actual_min && first != matches[i].end())
        CHECK(*actual_min == versions[static_cast<std::size_t>(first - matches[i].begin())]);

      for (std::size_t j = 0; j < ranges.size(); ++j) {
        bool brute_intersects = false;
        bool brute_subset = true;
        for (std::size_t k = 0; k < versions.size(); ++k) {
          brute_intersects = brute_intersects || (matches[i][k] && matches[j][k]);
          brute_subset = brute_subset && !(matches[i][k] && !matches[j][k]);
        }

        CAPTURE(range_texts[j]);
        CHECK(semver::intersects(ranges[i], ranges[j], policy) == brute_intersects);
        CHECK(semver::subset(ranges[i], ranges[j], policy) == brute_subset);
      }

      // gtr and ltr against the lowest and highest admitted versions. Versions up to 4.x.x stay below 6.6.6, so a
      // range without an upper bound admits a version above each of them. Every second version keeps the run time
      // close to the other checks.
      for (std::size_t k = 0; k < versions.size(); ++k) {
        const auto& version = versions[k];
        if (version.major() > 4)
          break;
        if (version.minor() > 4 || version.patch() > 4 || k % 2 != 0)
          continue;
        CAPTURE(version);
        const auto any = first != matches[i].end();
        CHECK(semver::gtr(version, ranges[i], policy) == (any && versions[versions.size() - 1 - static_cast<std::size_t>(last - matches[i].rbegin())] < version));
        CHECK(semver::ltr(version, ranges[i], policy) == (any && version < versions[static_cast<std::size_t>(first - matches[i].begin())]));
      }
    }
  }
}

static_assert(noexcept(std::declval<const semver::range_set<>&>().contains(
  std::declval<const semver::version<std::uint64_t>&>())));
// libc++ does not declare string_view(const char*) noexcept, so the checks pass a string_view.
static_assert(noexcept(semver::satisfies(std::declval<const semver::version<std::uint8_t>&>(), std::string_view{})));
static_assert(noexcept(semver::diagnose_range(std::string_view{})));

namespace {

// Deterministic generator for documented range identities.
struct range_generator {
  std::uint32_t state = 2026;

  std::uint32_t next() {
    state = state * 1664525U + 1013904223U;
    return state >> 8;
  }

  std::string comparator() {
    static constexpr std::array<std::string_view, 9> ops = {{"", "=", ">", ">=", "<", "<=", "^", "~", "!="}};
    static constexpr std::array<std::string_view, 12> operands = {{"0.0.0", "1.0.0", "1.2.3", "1.2.3-alpha", "1.2.3-alpha.1", "2.0.0-0", "3.1.0", "1", "1.2", "1.x", "2.*", "*"}};
    // Separate statements: the evaluation order of operands is unspecified and differs between compilers.
    const auto op = ops[next() % ops.size()];
    const auto operand = operands[next() % operands.size()];
    return std::string{op} + std::string{operand};
  }

  std::vector<std::string> branch() {
    std::vector<std::string> comparators(1 + next() % 3);
    for (auto& c : comparators)
      c = comparator();
    return comparators;
  }
};

std::string join(const std::vector<std::string>& parts, std::string_view separator) {
  std::string result;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    if (i != 0)
      result += separator;
    result += parts[i];
  }
  return result;
}

std::vector<semver::version<>> property_universe() {
  std::vector<semver::version<>> universe;
  for (unsigned major = 0; major <= 3; ++major) {
    for (unsigned minor = 0; minor <= 3; ++minor) {
      for (unsigned patch = 0; patch <= 3; ++patch) {
        for (const auto pre : {"", "0", "alpha", "alpha.1", "beta"}) {
          universe.emplace_back(major, minor, patch, pre);
          universe.emplace_back(major, minor, patch, pre, "build.1");
        }
      }
    }
  }
  return universe;
}

constexpr std::array<semver::prerelease_policy, 2> policies = {{semver::prerelease_policy::exclude, semver::prerelease_policy::include}};

} // namespace

TEST_CASE("range identities hold for generated ranges") {
  const auto universe = property_universe();
  range_generator gen;
  int checked = 0;

  for (int i = 0; i < 600; ++i) {
    const auto a = gen.branch();
    const auto b = gen.branch();
    const auto a_str = join(a, " ");
    const auto b_str = join(b, " ");
    const auto ra = semver::try_parse_range(a_str);
    const auto rb = semver::try_parse_range(b_str);
    if (!ra || !rb)
      continue;
    ++checked;
    INFO("A: \"", a_str, "\"  B: \"", b_str, "\"");

    const auto either = semver::try_parse_range(a_str + " || " + b_str);
    REQUIRE(either);
    auto reordered = a;
    std::reverse(reordered.begin(), reordered.end());
    reordered.push_back(a.front());
    const auto same = semver::try_parse_range("\t " + join(reordered, " \n ") + "  ");
    REQUIRE(same);
    const auto spaced_union = semver::try_parse_range(a_str + "\t||\t" + b_str);
    REQUIRE(spaced_union);

    for (const auto policy : policies) {
      for (const auto& v : universe) {
        INFO("version: ", v.to_string());
        const bool in_a = ra->contains(v, policy);
        const bool in_b = rb->contains(v, policy);
        CHECK(either->contains(v, policy) == (in_a || in_b));
        CHECK(spaced_union->contains(v, policy) == (in_a || in_b));
        CHECK(same->contains(v, policy) == in_a);
        CHECK(in_a == ra->contains(v.without_build_metadata(), policy));
        CHECK(semver::satisfies(v, a_str, policy) == in_a);
      }

      // min_version is a member of the range and no member of the universe is lower.
      if (const auto lowest = semver::min_version(*ra, policy)) {
        INFO("min_version: ", lowest->to_string());
        CHECK(ra->contains(*lowest, policy));
        for (const auto& v : universe) {
          if (ra->contains(v, policy))
            CHECK(*lowest <= v);
        }
      }

      // A shared member of the universe proves the ranges intersect; the converse is not checked.
      for (const auto& v : universe) {
        if (ra->contains(v, policy) && rb->contains(v, policy)) {
          CHECK(semver::intersects(*ra, *rb, policy));
          break;
        }
      }
    }

    // include admits everything exclude does, and both agree on releases.
    for (const auto& v : universe) {
      if (ra->contains(v, semver::prerelease_policy::exclude))
        CHECK(ra->contains(v, semver::prerelease_policy::include));
      if (!v.is_prerelease())
        CHECK(ra->contains(v, semver::prerelease_policy::exclude) == ra->contains(v, semver::prerelease_policy::include));
    }
  }

  // Guards against a generator that silently produces only rejected ranges.
  CHECK(checked > 100);
}

// node-semver 7.8.5 answers each check below differently; see "Differences from node-semver" in doc/reference.md.
TEST_CASE("documented differences from node-semver") {
  constexpr auto include = semver::prerelease_policy::include;
  const auto range = [](std::string_view text) {
    const auto rs = semver::try_parse_range(text);
    REQUIRE(rs);
    return *rs;
  };
  const auto ver = [](std::string_view text) {
    semver::version<> v;
    REQUIRE(semver::parse(text, v));
    return v;
  };

  SUBCASE("forms that node-semver accepts are rejected") {
    semver::range_set<> rs;
    REQUIRE(semver::parse("1.2.3", rs));
    for (const auto text : {"", " ", "1.2.3 ||", "~>=1.2", "> =1.2.3", "~1.x.3", "1.x.x-alpha", "1.2+b", "1.x+b", "vx", "vv1.2.3"}) {
      CAPTURE(text);
      CHECK(semver::parse(text, rs).ec == std::errc::invalid_argument);
    }
    for (const auto text : {"4294967295", "^4294967295.0.0", "~4294967295"}) {
      CAPTURE(text);
      CHECK(semver::parse(text, rs).ec == std::errc::result_out_of_range);
    }
    CHECK(rs.contains(ver("1.2.3")));
  }

  SUBCASE("caret and tilde include lower bounds follow node-semver 7.8.5") {
    CHECK_FALSE(range("^0.2.3").contains(ver("0.2.3-alpha"), include));
    CHECK_FALSE(range("^0.0.1").contains(ver("0.0.1-alpha"), include));
    CHECK(range("~1.2").contains(ver("1.2.0-alpha"), include));
    CHECK(range("~1").contains(ver("1.0.0-alpha"), include));
    CHECK(range("~1.2.x").contains(ver("1.2.0-alpha"), include));
    // The default policy is unchanged.
    CHECK_FALSE(range("~1.2").contains(ver("1.2.0-alpha")));
    CHECK(range("^0.2.3").contains(ver("0.2.3")));
    CHECK(semver::min_version(range("~1.2"), include) == ver("1.2.0-0"));
    CHECK(semver::min_version(range("^0.2.3"), include) == ver("0.2.3"));
    CHECK(range("~0").contains(ver("0.0.0-alpha"), include));
    CHECK(range("~0.0").contains(ver("0.0.0-alpha"), include));
    CHECK(range("~v1.2").contains(ver("1.2.0-alpha"), include));
    CHECK_FALSE(range("^v0.2.3+build").contains(ver("0.2.3-alpha"), include));
    // intersects follows the same bounds.
    CHECK_FALSE(semver::intersects(range("^0.2.3"), range("<0.2.3"), include));
    CHECK(semver::intersects(range("~1.2"), range("<1.2.0"), include));
    CHECK_FALSE(semver::intersects(range("~1.2"), range("<1.2.0")));
    // The old meaning of ^0.2.3 under both policies.
    CHECK(range("0.2.3 - 0.2").contains(ver("0.2.3-alpha"), include));
    CHECK_FALSE(range("0.2.3 - 0.2").contains(ver("0.2.3-alpha")));
  }

  SUBCASE("a wildcard branch does not absorb other branches") {
    CHECK(range("~1.2.3-alpha || *").contains(ver("1.2.3-alpha")));
    CHECK(range("~1.2.3-alpha || X").contains(ver("1.2.3-beta")));
    CHECK(range("* || >=0.0.1 >0.2.3-beta").contains(ver("0.2.3-rc.1")));
    CHECK(range(">1.2.3-0 || >=0").contains(ver("1.2.3-alpha")));
  }

  SUBCASE("a zero lower bound is kept by the default policy") {
    for (const auto text : {">=0.0.0 >=0.0.0-alpha", "0 >=0.0.0-alpha", "0.x >=0.0.0-alpha", "~0 >=0.0.0-alpha", "^0.0 >=0.0.0-alpha"}) {
      CAPTURE(text);
      CHECK_FALSE(range(text).contains(ver("0.0.0-beta")));
      CHECK(range(text).contains(ver("0.0.0")));
    }
  }

  SUBCASE("min_version returns the exact minimum") {
    check_minimum(range("*"), "0.0.0-0", include);
    check_minimum(range(">0.0.0-0"), "0.0.0-0.0");
    check_minimum(range("^0.0.0-0"), "0.0.0-0", include);

    const auto unsatisfiable_branch = range(">=2 || 1 0.2.3");
    check_minimum(unsatisfiable_branch, "2.0.0");
    check_minimum(unsatisfiable_branch, "2.0.0-0", include);
  }

  SUBCASE("intersects requires a common version") {
    CHECK(semver::intersects(range("=2.0.0-rc.1"), range("^2.0.0-rc.1 || ^2 <=0.2.3-beta")));
    CHECK_FALSE(semver::intersects(range("<=0.0.0-0"), range("<1.0.0")));
    CHECK_FALSE(semver::intersects(range("<=0.0.0-0"), range("<1.0.0 || <1.2.3-alpha")));
    CHECK(semver::intersects(range("<=0.0.0-0"), range("<1.0.0"), include));
  }
}

TEST_CASE("range bounds own long prereleases after parsing and relocation") {
  const std::string tag(80, 'a');
  const auto lower = "1.2.3-" + tag;
  const auto equal = "2.0.0-" + tag;
  std::string input = ">=" + lower + " <1.2.3 || =" + equal + " !=" + equal + ".1";
  semver::range_set<> range;
  REQUIRE(semver::parse(input, range));
  input.assign(input.size(), 'x');

  const auto check = [&](const semver::range_set<>& rs) {
    for (const auto policy : {semver::prerelease_policy::exclude, semver::prerelease_policy::include}) {
      CHECK(rs.contains(semver::from_string(lower), policy));
      CHECK(rs.contains(semver::from_string(lower + ".0"), policy));
      CHECK(rs.contains(semver::from_string(equal), policy));
      CHECK_FALSE(rs.contains(semver::from_string(equal + ".1"), policy));
      CHECK_FALSE(rs.contains(semver::version<>{1, 2, 3}, policy));
    }
    const auto minimum = semver::min_version(rs);
    REQUIRE(minimum);
    CHECK(minimum->to_string() == lower);
  };

  check(range);
  const auto copy = range;
  check(copy);
  const auto moved = std::move(range);
  check(moved);
}

#if defined(__SIZEOF_INT128__)
// Text forms are limited to 64-bit numbers also for a wider component type, so every answer equals the std::uint64_t one.
// A template: strict GCC modes before 16 and the MSVC STL do not treat the type as unsigned, there the body is skipped.
template <typename Wide>
static void check_wide_component_type() {
  if constexpr (std::is_unsigned_v<Wide>) {
    for (const std::string_view text : {"18446744073709551615", "18446744073709551615.x", "1.18446744073709551615", "^18446744073709551615.1.2",
           "~1.18446744073709551615.3", ">18446744073709551615", "<=18446744073709551615.18446744073709551615", "1.2.18446744073709551615 - 2",
           "18446744073709551614", "1 - 18446744073709551615", "18446744073709551616", "^1.2.3 || 2.x"}) {
      CAPTURE(text);
      const auto wide = semver::try_parse_range<Wide>(text);
      const auto narrow = semver::try_parse_range<std::uint64_t>(text);
      REQUIRE(wide.has_value() == narrow.has_value());
      CHECK(semver::diagnose_range<Wide>(text).reason == semver::diagnose_range<std::uint64_t>(text).reason);
      CHECK(semver::diagnose_range<Wide>(text).position == semver::diagnose_range<std::uint64_t>(text).position);
      if (wide) {
        CHECK(wide->to_string() == narrow->to_string());
        const auto max = (std::numeric_limits<std::uint64_t>::max)();
        for (const auto major : {std::uint64_t{1}, max - 1, max})
          CHECK(wide->contains(semver::version<Wide>{major, 0u, 0u}) == narrow->contains(semver::version<std::uint64_t>{major, 0u, 0u}));
      }
    }
  }
}

TEST_CASE("a component type wider than 64 bits has the 64-bit limits of range text") {
  check_wide_component_type<__uint128_t>();
}
#endif
