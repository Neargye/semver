// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <vector>
#include <semver.hpp>

using namespace semver;

TEST_CASE("parse") {
  SUBCASE("simple") {
    struct version {
      int major, minor, patch;
    };

    constexpr std::array<std::pair<std::string_view, version>, 8> versions = {{
      {"0.0.0", {0,0,0}},
      {"0.0.1", {0,0,1}},
      {"0.1.0", {0,1,0}},
      {"0.1.1", {0,1,1}},
      {"1.0.0", {1,0,0}},
      {"1.0.1", {1,0,1}},
      {"1.1.0", {1,1,0}},
      {"1.1.1", {1,1,1}}
    }};

    for (const auto& [version, expected] : versions) {
      semver::version result;
      REQUIRE(parse(version, result));
      REQUIRE(result.major() == expected.major);
      REQUIRE(result.minor() == expected.minor);
      REQUIRE(result.patch() == expected.patch);
    }
  }

  SUBCASE("negative") {
    constexpr std::array<std::string_view, 3> versions = {{
      {"0.0.-1"},
      {"0.-1.0"},
      {"-1.0.0"}
    }};

    for (auto version : versions) {
      semver::version result;
      REQUIRE_FALSE(parse(version, result));
    }
  }

  SUBCASE("leading zero") {
    constexpr std::array<std::string_view, 3> versions = {{
      {"0.0.01"},
      {"0.01.0"},
      {"01.0.0"}
    }};

    for (auto version : versions) {
      semver::version result;
      REQUIRE_FALSE(parse(version, result));
    }
  }

  SUBCASE("incomplete") {
    constexpr std::array<std::string_view, 7> versions = {{
      "",
      "1.",
      "1.*",
      "1.0",
      "1.0.",
      "1.0.*",
      "*"
    }};

    for (auto version : versions) {
      semver::version result;
      REQUIRE_FALSE(parse(version, result));
    }
  }

  SUBCASE("overflow") {
    constexpr std::string_view v = "0.0.256";

    semver::version<std::uint8_t, std::uint8_t, std::uint8_t> result;
    REQUIRE_FALSE(parse(v, result));

    semver::version<std::uint16_t, std::uint16_t, std::uint16_t> result2;
    REQUIRE(parse(v, result2));
    REQUIRE(result2.major() == 0);
    REQUIRE(result2.minor() == 0);
    REQUIRE(result2.patch() == 256);

    constexpr std::string_view v2 = "0.4294967296.0";
    semver::version<std::uint32_t, std::uint32_t, std::uint32_t> result3;
    REQUIRE_FALSE(parse(v2, result3));

    semver::version<std::uint64_t, std::uint64_t, std::uint64_t> result4;
    REQUIRE(parse(v2, result4));
    REQUIRE(result4.major() == 0);
    REQUIRE(result4.minor() == 4294967296);
    REQUIRE(result4.patch() == 0);
  }

  SUBCASE("prerelease") {
    struct version {
      int major, minor, patch;
      std::string_view prerelease_tag;
    };

    constexpr std::array<std::pair<std::string_view, version>, 4> versions = {{
      {"0.0.1-alpha.128", {0, 0, 1, "alpha.128"}},
      {"1.2.3-alpha.beta.rc-45.42", {1, 2, 3, "alpha.beta.rc-45.42"}},
      {"0.0.1-alpha-beta", {0, 0, 1, "alpha-beta"}},
      {"1.0.1-alpha.5-114-ga2f3905", {1, 0, 1, "alpha.5-114-ga2f3905"}}
    }};

    for (const auto& [version, expected] : versions) {
      semver::version result;
      REQUIRE(parse(version, result));
      REQUIRE(result.major() == expected.major);
      REQUIRE(result.minor() == expected.minor);
      REQUIRE(result.patch() == expected.patch);
      REQUIRE(result.prerelease_tag() == expected.prerelease_tag);
    }
  }

  SUBCASE("build-metadata") {
    struct version {
      int major, minor, patch;
      std::string_view build_metadata;
    };

    constexpr std::array<std::pair<std::string_view, version>, 3> versions = {{
      {"0.0.1+123", {0, 0, 1, "123"}},
      {"1.2.3+sha.42089", {1, 2, 3, "sha.42089"}},
      {"0.0.1+001-meta-info", {0, 0, 1, "001-meta-info"}}
    }};

    for (const auto& [version, expected] : versions) {
      semver::version result;
      REQUIRE(parse(version, result));
      REQUIRE(result.major() == expected.major);
      REQUIRE(result.minor() == expected.minor);
      REQUIRE(result.patch() == expected.patch);
      REQUIRE(result.prerelease_tag().empty());
      REQUIRE(result.build_metadata() == expected.build_metadata);
    }
  }

  SUBCASE("prerelease + build-metadata") {
    struct version {
      int major, minor, patch;
      std::string_view prerelease_tag, build_metadata;
    };

    constexpr std::array<std::pair<std::string_view, version>, 3> versions = {{
      {"0.0.1-alpha.128+123", {0, 0, 1, "alpha.128", "123"}},
      {"1.2.3-alpha.beta.rc-45.42+sha.42089", {1, 2, 3, "alpha.beta.rc-45.42", "sha.42089"}},
      {"0.0.1-alpha-beta+001-meta-info", {0, 0, 1, "alpha-beta", "001-meta-info"}}
    }};

    for (const auto& [version, expected] : versions) {
      semver::version result;
      REQUIRE(parse(version, result));
      REQUIRE(result.major() == expected.major);
      REQUIRE(result.minor() == expected.minor);
      REQUIRE(result.patch() == expected.patch);
      REQUIRE(result.prerelease_tag() == expected.prerelease_tag);
      REQUIRE(result.build_metadata() == expected.build_metadata);
    }
  }

  SUBCASE("alphanumeric prerelease with embedded digits") {
    // "PullRequest0434" is not a numeric identifier with a leading zero (spec §9).
    semver::version v;
    REQUIRE(parse("0.16.411-PullRequest0434.25+45cf6d2", v));
    REQUIRE(v.major() == 0);
    REQUIRE(v.minor() == 16);
    REQUIRE(v.patch() == 411);
    REQUIRE(v.prerelease_tag() == "PullRequest0434.25");
    REQUIRE(v.build_metadata() == "45cf6d2");
  }
}

TEST_CASE("construct") {
  SUBCASE("version(major, minor, patch) constructor") {
    const semver::version v{1, 2, 3};
    static_assert(std::is_same_v<std::remove_cv_t<decltype(v)>, semver::version<>>, "CTAD with integer literals must use the default component types");
    static_assert(std::is_same_v<decltype(v.major()), std::uint32_t> && std::is_same_v<decltype(v.minor()), std::uint32_t> && std::is_same_v<decltype(v.patch()), std::uint32_t>, "version<> components must default to uint32_t");
    REQUIRE(v.major() == 1);
    REQUIRE(v.minor() == 2);
    REQUIRE(v.patch() == 3);
    REQUIRE(v.prerelease_tag().empty());
    REQUIRE(v.build_metadata().empty());

    semver::version parsed;
    REQUIRE(semver::parse("1.2.3", parsed));
    REQUIRE(v == parsed);
  }

  SUBCASE("four-argument constructor uses default component types with CTAD") {
    const semver::version v{1, 2, 3, "alpha.1"};
    static_assert(std::is_same_v<std::remove_cv_t<decltype(v)>, semver::version<>>, "four-argument CTAD must use the default component types");
    REQUIRE(v.to_string() == "1.2.3-alpha.1");
  }

  SUBCASE("five-argument constructor validates prerelease and build metadata") {
    const semver::version v{1, 2, 3, "alpha.1", "build.01"};
    static_assert(std::is_same_v<std::remove_cv_t<decltype(v)>, semver::version<>>, "five-argument CTAD must use the default component types");
    REQUIRE(v.to_string() == "1.2.3-alpha.1+build.01");

    const semver::version build_only{1, 2, 3, "", "build.42"};
    REQUIRE(build_only.to_string() == "1.2.3+build.42");

    const semver::version empty_views{1, 2, 3, std::string_view{}, std::string_view{}};
    REQUIRE(empty_views.to_string() == "1.2.3");
  }

  SUBCASE("qualified constructor rejects invalid identifiers") {
    REQUIRE_THROWS_AS(semver::version<>(1, 2, 3, "01"), std::invalid_argument);
    REQUIRE_THROWS_AS(semver::version<>(1, 2, 3, "alpha."), std::invalid_argument);
    REQUIRE_THROWS_AS(semver::version<>(1, 2, 3, "alpha", "build..42"), std::invalid_argument);
    REQUIRE_THROWS_AS(semver::version<>(1, 2, 3, "", "build+42"), std::invalid_argument);
  }

  SUBCASE("single-type template version<uint32_t>") {
    semver::version<uint32_t> v{1u, 0u, 0u};
    REQUIRE(v.major() == 1u);
    REQUIRE(v.minor() == 0u);
    REQUIRE(v.patch() == 0u);

    semver::version<uint32_t> parsed;
    REQUIRE(semver::parse("1.0.0", parsed));
    REQUIRE(v == parsed);
  }
}

TEST_CASE("parse number overflow") {
  semver::version<> v;

  SUBCASE("20-digit major wraps uint64_t and must be rejected") {
    const auto result = semver::parse("18446744073709551616.0.0", v);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::result_out_of_range);
  }

  SUBCASE("all-nines 20-digit component") {
    const auto result = semver::parse("99999999999999999999.0.0", v);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::result_out_of_range);
  }

  SUBCASE("uint64_t max is still accepted for uint64_t version") {
    semver::version<uint64_t> big;
    REQUIRE(semver::parse("18446744073709551615.0.0", big));
    REQUIRE(big.major() == std::numeric_limits<uint64_t>::max());
  }
}

TEST_CASE("from_chars_result contract") {
  SUBCASE("ptr points past last consumed byte on success") {
    semver::version v;
    constexpr std::string_view sv = "1.2.3-alpha.1+build";
    const auto [ptr, ec] = semver::parse(sv, v);
    REQUIRE(ec == std::errc{});
    REQUIRE(ptr == sv.data() + sv.size());
  }

  SUBCASE("trailing garbage fails parse") {
    semver::version v;
    REQUIRE_FALSE(semver::parse("1.2.3garbage", v));
    REQUIRE_FALSE(semver::parse("1.2.3 ",        v));
    REQUIRE_FALSE(semver::parse("1.2.3.4",        v));
  }

  SUBCASE("errc::invalid_argument for structurally malformed input") {
    semver::version v;
    const auto result = semver::parse("not-a-version", v);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::invalid_argument);
  }

  SUBCASE("errc::result_out_of_range for typed component overflow") {
    semver::version<std::uint8_t> v;
    const auto result = semver::parse("256.0.0", v);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::result_out_of_range);
  }

  SUBCASE("ptr points to first invalid byte on malformed input") {
    semver::version v;
    constexpr std::string_view bad = "1.2.x";
    const auto [ptr, ec] = semver::parse(bad, v);
    REQUIRE(ec == std::errc::invalid_argument);
    REQUIRE(ptr == bad.data() + 4);
  }

  SUBCASE("ptr reports the earliest parse failure") {
    semver::version v;
    constexpr std::string_view structural = "1..2@";
    auto result = semver::parse(structural, v);
    REQUIRE(result.ec == std::errc::invalid_argument);
    REQUIRE(result.ptr == structural.data() + 2);

    constexpr std::string_view trailing = "1.2.3x@";
    result = semver::parse(trailing, v);
    REQUIRE(result.ec == std::errc::invalid_argument);
    REQUIRE(result.ptr == trailing.data() + 5);
  }

  SUBCASE("failed parse preserves the previous output object") {
    semver::version v;
    REQUIRE(semver::parse("2.3.4-alpha+meta", v));
    REQUIRE_FALSE(semver::parse("broken", v));
    REQUIRE(v.major() == 2);
    REQUIRE(v.minor() == 3);
    REQUIRE(v.patch() == 4);
    REQUIRE(v.prerelease_tag() == "alpha");
    REQUIRE(v.build_metadata() == "meta");
  }

  SUBCASE("lexer failure preserves the previous output object") {
    semver::version v;
    REQUIRE(semver::parse("2.3.4-alpha+meta", v));

    const auto result = semver::parse("1.2.3\t", v);
    REQUIRE_FALSE(result);
    REQUIRE(result.ec == std::errc::invalid_argument);
    REQUIRE(v.major() == 2);
    REQUIRE(v.minor() == 3);
    REQUIRE(v.patch() == 4);
    REQUIRE(v.prerelease_tag() == "alpha");
    REQUIRE(v.build_metadata() == "meta");
  }

  SUBCASE("trailing garbage leaves output unchanged") {
    semver::version v;
    REQUIRE(semver::parse("2.3.4-alpha+meta", v));
    REQUIRE_FALSE(semver::parse("2.3.4tail", v));
    REQUIRE(v.major() == 2);
    REQUIRE(v.minor() == 3);
    REQUIRE(v.patch() == 4);
    REQUIRE(v.prerelease_tag() == "alpha");
    REQUIRE(v.build_metadata() == "meta");
  }
}

TEST_CASE("parse malformed identifiers") {
  semver::version v;

  SUBCASE("reject empty prerelease identifiers") {
    REQUIRE_FALSE(semver::parse("1.0.0-.", v));
    REQUIRE_FALSE(semver::parse("1.0.0-alpha..1", v));
  }

  SUBCASE("reject empty build metadata identifiers") {
    REQUIRE_FALSE(semver::parse("1.0.0+.", v));
    REQUIRE_FALSE(semver::parse("1.0.0+meta..1", v));
  }

  SUBCASE("reject numeric prerelease leading zero but allow alphanumeric") {
    REQUIRE_FALSE(semver::parse("1.0.0-01", v));
    REQUIRE(semver::parse("1.0.0-01a", v));
  }

  SUBCASE("reject whitespace, non-ASCII identifiers, and embedded null") {
    constexpr std::array<std::string_view, 7> invalid = {{" 1.2.3", "1. 2.3", "1.2 .3", "1.2. 3", "1.2.3\n", "1.2.3-\xCE\xB2", "1.2.3+\xCE\xB2"}};
    for (const auto input : invalid)
      REQUIRE_FALSE(semver::parse(input, v));

    constexpr char embedded_null[] = "1.2.3\0tail";
    REQUIRE_FALSE(semver::parse(std::string_view{embedded_null, sizeof(embedded_null) - 1}, v));
  }
}

TEST_CASE("leading zero detection boundary") {
  SUBCASE("'0' alone is valid (single zero numeric identifier)") {
    CHECK(valid("1.0.0-0"));
    CHECK(valid("1.0.0-0.alpha.0"));
  }

  SUBCASE("'00' is invalid (leading zero in numeric identifier)") {
    CHECK_FALSE(valid("1.0.0-00"));
    CHECK_FALSE(valid("1.0.0-00.alpha"));
    CHECK_FALSE(valid("1.0.0-alpha.00"));
    CHECK_FALSE(valid("1.2.3-0123"));
    CHECK_FALSE(valid("1.2.3-0123.0123"));
  }

  SUBCASE("'0alpha' is valid (alphanumeric, leading zero rule does not apply)") {
    CHECK(valid("1.0.0-0alpha"));
    CHECK(valid("1.0.0-0alpha.1"));
  }

  SUBCASE("'01b' is valid (alphanumeric)") {
    CHECK(valid("1.2.3-01b"));
  }

  SUBCASE("long purely-numeric identifier with leading zero is rejected") {
    std::string s = "1.0.0-0";
    s.append(100, '1');
    CHECK_FALSE(valid(s));
  }

  SUBCASE("long alphanumeric identifier with leading '0' is valid") {
    std::string s = "1.0.0-0";
    s.append(100, 'a');
    CHECK(valid(s));
  }
}

TEST_CASE("validate_prerelease_tag contract via parse") {
  SUBCASE("empty dot-separated identifiers are invalid") {
    CHECK_FALSE(valid("1.0.0-.1"));
    CHECK_FALSE(valid("1.0.0-1."));
    CHECK_FALSE(valid("1.0.0-1..2"));
  }

  SUBCASE("invalid characters in prerelease are rejected") {
    CHECK_FALSE(valid("1.0.0-alpha!"));
    CHECK_FALSE(valid("1.0.0-alpha@beta"));
    CHECK_FALSE(valid("1.0.0-1.2.3.#"));
  }

  SUBCASE("hyphens inside identifier are valid (spec §9)") {
    CHECK(valid("1.0.0-alpha-beta"));
    CHECK(valid("1.0.0-a-b.c-d.1"));
    CHECK(valid("1.0.0----RC-SNAPSHOT.12.9.1--.12"));
  }

  SUBCASE("purely alphanumeric with digits only and no leading zero is valid") {
    CHECK(valid("1.0.0-1"));
    CHECK(valid("1.0.0-0"));
    CHECK(valid("1.0.0-10"));
    CHECK(valid("1.0.0-999"));
  }
}

TEST_CASE("prerelease precedence from semver spec §11") {
  SUBCASE("numeric identifiers compared as integers, not strings") {
    // Numeric identifiers compare by value, not lexicographically.
    semver::version v9, v10;
    REQUIRE(semver::parse("1.0.0-9",  v9));
    REQUIRE(semver::parse("1.0.0-10", v10));
    REQUIRE(v9 < v10);
  }

  SUBCASE("numeric identifier always less than alphanumeric (§11.4.1)") {
    semver::version vnum, valpha;
    REQUIRE(semver::parse("1.0.0-1",     vnum));
    REQUIRE(semver::parse("1.0.0-alpha", valpha));
    REQUIRE(vnum < valpha);
  }

  SUBCASE("fewer fields < more fields when prefix equal (§11.4.4)") {
    semver::version vfew, vmore;
    REQUIRE(semver::parse("1.0.0-alpha",   vfew));
    REQUIRE(semver::parse("1.0.0-alpha.1", vmore));
    REQUIRE(vfew < vmore);
  }

  SUBCASE("all-numeric prerelease fields valid and ordered numerically") {
    semver::version v0, v1, v10;
    REQUIRE(semver::parse("1.0.0-0",  v0));
    REQUIRE(semver::parse("1.0.0-1",  v1));
    REQUIRE(semver::parse("1.0.0-10", v10));
    REQUIRE(v0 < v1);
    REQUIRE(v1 < v10);
  }

  SUBCASE("alphanumeric identifiers compared lexically") {
    semver::version va, vb, vz;
    REQUIRE(semver::parse("1.0.0-alpha", va));
    REQUIRE(semver::parse("1.0.0-beta",  vb));
    REQUIRE(semver::parse("1.0.0-zeta",  vz));
    REQUIRE(va < vb);
    REQUIRE(vb < vz);
  }

  SUBCASE("spec example chain: alpha < alpha.1 < alpha.beta < \u2026 < 1.0.0") {
    // The ordering example from https://semver.org/#spec-item-11
    constexpr std::array<std::string_view, 8> chain = {{
      "1.0.0-alpha", "1.0.0-alpha.1", "1.0.0-alpha.beta",
      "1.0.0-beta",  "1.0.0-beta.2",  "1.0.0-beta.11",
      "1.0.0-rc.1",  "1.0.0"
    }};
    for (std::size_t i = 1; i < chain.size(); ++i) {
      semver::version lo, hi;
      REQUIRE(semver::parse(chain[i - 1], lo));
      REQUIRE(semver::parse(chain[i],     hi));
      REQUIRE(lo < hi);
      REQUIRE(hi > lo);
    }
  }
}

TEST_CASE("from_chars partial parse semantics") {
  SUBCASE("exact version string consumes entire input") {
    const char buf[] = "1.2.3";
    version<> v;
    const auto r = semver::from_chars(buf, buf + 5, v);
    REQUIRE(r);
    REQUIRE(v.major() == 1);
    REQUIRE(v.minor() == 2);
    REQUIRE(v.patch() == 3);
    REQUIRE(r.ptr == buf + 5);
  }

  SUBCASE("stops at space and ptr points to first trailing char") {
    const char buf[] = "1.2.3 extra";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(r.ptr == buf + 5);
    REQUIRE(*r.ptr == ' ');
    REQUIRE(v.major() == 1);
    REQUIRE(v.minor() == 2);
    REQUIRE(v.patch() == 3);
  }

  SUBCASE("stops at newline and ptr points to newline") {
    const char buf[] = "1.2.3\nmore";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(r.ptr == buf + 5);
    REQUIRE(*r.ptr == '\n');
  }

  SUBCASE("stops at comma") {
    const char buf[] = "2.0.0,other";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(*r.ptr == ',');
    REQUIRE(v.major() == 2);
    REQUIRE(v.minor() == 0);
    REQUIRE(v.patch() == 0);
  }

  SUBCASE("stops at @") {
    const char buf[] = "0.1.0@tag";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(*r.ptr == '@');
  }

  SUBCASE("stops at semicolon") {
    const char buf[] = "3.4.5;6.7.8";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(v.major() == 3);
    REQUIRE(v.minor() == 4);
    REQUIRE(v.patch() == 5);
    REQUIRE(*r.ptr == ';');
  }

  SUBCASE("prerelease tag parsed, stops at comma") {
    const char buf[] = "1.2.3-alpha.1,next";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(v.prerelease_tag() == "alpha.1");
    REQUIRE(*r.ptr == ',');
  }

  SUBCASE("build metadata parsed, stops at newline") {
    const char buf[] = "1.2.3+build.42\n";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(v.build_metadata() == "build.42");
    REQUIRE(*r.ptr == '\n');
  }

  SUBCASE("full prerelease+build, stops at tab") {
    const char buf[] = "1.0.0-rc.1+sha.abc\t";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(v.prerelease_tag() == "rc.1");
    REQUIRE(v.build_metadata() == "sha.abc");
    REQUIRE(*r.ptr == '\t');
  }

  SUBCASE("incomplete build suffix remains unconsumed") {
    const char buf[] = "1.2.3+";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(v.to_string() == "1.2.3");
    REQUIRE(r.ptr == buf + 5);
    REQUIRE(*r.ptr == '+');
    REQUIRE_FALSE(semver::valid(std::string_view{buf, sizeof(buf) - 1}));
  }

  SUBCASE("incomplete prerelease identifier remains unconsumed") {
    const char buf[] = "1.2.3-alpha.";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(v.to_string() == "1.2.3-alpha");
    REQUIRE(r.ptr == buf + sizeof(buf) - 2);
    REQUIRE(*r.ptr == '.');
  }

  SUBCASE("longest valid prefix may end inside a malformed prerelease") {
    const char buf[] = "1.2.3-01";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE(r);
    REQUIRE(v.to_string() == "1.2.3-0");
    REQUIRE(r.ptr == buf + sizeof(buf) - 2);
    REQUIRE(*r.ptr == '1');
    REQUIRE_FALSE(semver::valid(std::string_view{buf, sizeof(buf) - 1}));
  }

  SUBCASE("zero-length range returns failure") {
    const char buf[] = "";
    version<> v;
    const auto r = semver::from_chars(buf, buf, v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::invalid_argument);
    REQUIRE(r.ptr == buf);
  }

  SUBCASE("incomplete core is not a matching prefix") {
    const char buf[] = "1.2";
    version<> v{2, 3, 4, "alpha", "build"};
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::invalid_argument);
    REQUIRE(r.ptr == buf);
    REQUIRE(v.to_string() == "2.3.4-alpha+build");
  }

  SUBCASE("invalid pointer ranges fail without modifying output") {
    version<> v{2, 3, 4, "alpha", "build"};

    const auto null_result = semver::from_chars(nullptr, nullptr, v);
    REQUIRE_FALSE(null_result);
    REQUIRE(null_result.ec == std::errc::invalid_argument);
    REQUIRE(null_result.ptr == nullptr);
    REQUIRE(v.to_string() == "2.3.4-alpha+build");

    const char buf[] = "1.2.3";
    const auto null_first_result = semver::from_chars(nullptr, buf + 5, v);
    REQUIRE_FALSE(null_first_result);
    REQUIRE(null_first_result.ec == std::errc::invalid_argument);
    REQUIRE(null_first_result.ptr == nullptr);
    REQUIRE(v.to_string() == "2.3.4-alpha+build");

    const auto null_last_result = semver::from_chars(buf, nullptr, v);
    REQUIRE_FALSE(null_last_result);
    REQUIRE(null_last_result.ec == std::errc::invalid_argument);
    REQUIRE(null_last_result.ptr == buf);
    REQUIRE(v.to_string() == "2.3.4-alpha+build");

    const auto reversed_result = semver::from_chars(buf + 5, buf, v);
    REQUIRE_FALSE(reversed_result);
    REQUIRE(reversed_result.ec == std::errc::invalid_argument);
    REQUIRE(reversed_result.ptr == buf + 5);
    REQUIRE(v.to_string() == "2.3.4-alpha+build");
  }

  SUBCASE("invalid input (no dots) returns failure") {
    const char buf[] = "garbage";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::invalid_argument);
    REQUIRE(r.ptr == buf);
  }

  SUBCASE("uint8_t overflow returns result_out_of_range") {
    const char buf[] = "256.0.0";
    version<uint8_t> v{2, 3, 4, "alpha", "build"};
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::result_out_of_range);
    REQUIRE(r.ptr == buf + sizeof(buf) - 1);
    REQUIRE(v.to_string() == "2.3.4-alpha+build");
  }

  SUBCASE("overflow consumes the complete matching prefix") {
    const char buf[] = "1.256.0-alpha+build trailing";
    version<uint8_t> v{2, 3, 4};
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::result_out_of_range);
    REQUIRE(r.ptr == buf + 19);
    REQUIRE(*r.ptr == ' ');
    REQUIRE(v.to_string() == "2.3.4");
  }

  SUBCASE("overflow without a complete version is invalid_argument") {
    const char buf[] = "256.0 trailing";
    version<uint8_t> v{2, 3, 4};
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::invalid_argument);
    REQUIRE(r.ptr == buf);
    REQUIRE(v.to_string() == "2.3.4");
  }

  SUBCASE("uint64_t overflow still consumes the matching prefix") {
    const char buf[] = "18446744073709551616.0.0,next";
    version<std::uint64_t> v{2, 3, 4};
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::result_out_of_range);
    REQUIRE(r.ptr == buf + 24);
    REQUIRE(*r.ptr == ',');
    REQUIRE(v.to_string() == "2.3.4");
  }

  SUBCASE("leading zero in component returns failure") {
    const char buf[] = "01.0.0 rest";
    version<> v;
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::invalid_argument);
    REQUIRE(r.ptr == buf);
  }

  SUBCASE("result is same as parse() for clean version string") {
    const char buf[] = "5.6.7-pre.1+meta";
    version<> vfc, vp;
    const auto rfc = semver::from_chars(buf, buf + sizeof(buf) - 1, vfc);
    REQUIRE(rfc);
    REQUIRE(semver::parse(std::string_view{buf, sizeof(buf) - 1}, vp));
    REQUIRE(vfc == vp);
  }

  SUBCASE("failed parse leaves output unchanged") {
    const char buf[] = "garbage";
    version<> v;
    REQUIRE(semver::parse("2.3.4-alpha+meta", v));
    const auto r = semver::from_chars(buf, buf + sizeof(buf) - 1, v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::invalid_argument);
    REQUIRE(v.to_string() == "2.3.4-alpha+meta");
  }

  SUBCASE("input exceeding max length leaves output unchanged") {
    std::string input = "1.0.0+";
    input.append(SEMVER_MAX_INPUT_LENGTH - input.size() + 1, 'a');
    REQUIRE(input.size() == SEMVER_MAX_INPUT_LENGTH + 1);

    version<> v;
    REQUIRE(semver::parse("2.3.4", v));
    const auto r = semver::from_chars(input.data(), input.data() + input.size(), v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::value_too_large);
    REQUIRE(r.ptr == input.data());
    REQUIRE(v.to_string() == "2.3.4");
  }

  SUBCASE("the length limit applies to the whole buffer, not to the prefix") {
    std::string input = "1.2.3 ";
    input.resize(SEMVER_MAX_INPUT_LENGTH + 1, 'x');

    version<> v;
    REQUIRE(semver::parse("2.3.4", v));
    const auto r = semver::from_chars(input.data(), input.data() + input.size(), v);
    REQUIRE_FALSE(r);
    REQUIRE(r.ec == std::errc::value_too_large);
    REQUIRE(r.ptr == input.data());
    REQUIRE(v.to_string() == "2.3.4");

    const auto limited = semver::from_chars(input.data(), input.data() + semver::max_input_length, v);
    REQUIRE(limited);
    REQUIRE(limited.ptr == input.data() + 5);
    REQUIRE(v.to_string() == "1.2.3");
  }
}

TEST_CASE("from_chars agrees with strict parsing of the longest prefix") {
  const std::string_view cores[] = {"0.0.0", "1.2.3", "1.2.03", "01.2.3", "1.02.3", "256.0.0", "1.256.0", "1.2.256"};
  const std::string_view suffixes[] = {
    "", " ", ".", "+", "-", "-0", "-00", "-01.alpha", "-01a", "-01a.",
    "-alpha.01", "-alpha..beta", "-alpha.0+", "-alpha.0+build.01", "-alpha.0+build..1",
    "-alpha.+build", "+01", "+build.", "+build..1", "+build+meta", "-alpha_1"
  };
  for (const auto core : cores) {
    for (const auto suffix : suffixes) {
      auto input = std::string{core} + std::string{suffix};
      // Include embedded NUL and trailing garbage in the pointer range.
      input.push_back('\0');
      input += "trailing";
      CAPTURE(input);
      auto prefix_len = input.size();
      while (prefix_len > 0 && !semver::valid<std::uint64_t>(std::string_view{input}.substr(0, prefix_len)))
        --prefix_len;

      version<std::uint8_t> actual{7, 8, 9, "original", "metadata"};
      const auto result = semver::from_chars(input.data(), input.data() + input.size(), actual);
      CHECK(result.ptr == input.data() + prefix_len);
      if (prefix_len == 0) {
        CHECK(result.ec == std::errc::invalid_argument);
        CHECK(actual.to_string() == "7.8.9-original+metadata");
      } else {
        version<std::uint8_t> expected{7, 8, 9, "original", "metadata"};
        const auto strict = semver::parse(std::string_view{input}.substr(0, prefix_len), expected);
        CHECK(result.ec == strict.ec);
        CHECK(actual.to_string() == expected.to_string());
      }
    }
  }
}

TEST_CASE("from_chars handles a long malformed numeric prerelease") {
  constexpr std::string_view prefix = "1.2.3-alpha.0";
  std::string input{prefix};
  input.append(SEMVER_MAX_INPUT_LENGTH - input.size(), '1');
  version<> v;
  const auto result = semver::from_chars(input.data(), input.data() + input.size(), v);
  REQUIRE(result);
  CHECK(result.ptr == input.data() + prefix.size());
  CHECK(v.to_string() == prefix);
}

TEST_CASE("try_parse") {
  SUBCASE("valid string returns engaged optional with correct values") {
    const auto v = semver::try_parse("1.2.3");
    REQUIRE(v.has_value());
    REQUIRE(v->major() == 1);
    REQUIRE(v->minor() == 2);
    REQUIRE(v->patch() == 3);
  }

  SUBCASE("invalid strings return nullopt") {
    REQUIRE_FALSE(semver::try_parse("not-valid").has_value());
    REQUIRE_FALSE(semver::try_parse("").has_value());
    REQUIRE_FALSE(semver::try_parse("1.2").has_value());
    REQUIRE_FALSE(semver::try_parse("1.2.3garbage").has_value());
    REQUIRE_FALSE(semver::try_parse("01.0.0").has_value());
  }

  SUBCASE("prerelease and build metadata are preserved") {
    const auto v = semver::try_parse("1.0.0-rc.1+build.42");
    REQUIRE(v.has_value());
    REQUIRE(v->prerelease_tag() == "rc.1");
    REQUIRE(v->build_metadata() == "build.42");
  }

  SUBCASE("type parameter is forwarded") {
    const auto v8 = semver::try_parse<uint8_t>("255.255.255");
    REQUIRE(v8.has_value());
    REQUIRE(v8->patch() == 255);
    REQUIRE_FALSE(semver::try_parse<uint8_t>("256.0.0").has_value());
  }

  SUBCASE("try_parse result equals parse() result") {
    const auto opt = semver::try_parse("2.3.4-beta+meta");
    version<> parsed;
    REQUIRE(parse("2.3.4-beta+meta", parsed));
    REQUIRE(opt.has_value());
    REQUIRE(*opt == parsed);
  }
}

TEST_CASE("from_string") {
  SUBCASE("valid string returns version with correct values") {
    const auto v = semver::from_string("1.2.3-alpha+build");
    REQUIRE(v.major() == 1);
    REQUIRE(v.minor() == 2);
    REQUIRE(v.patch() == 3);
    REQUIRE(v.prerelease_tag() == "alpha");
    REQUIRE(v.build_metadata() == "build");
  }

  SUBCASE("invalid strings throw std::system_error") {
    REQUIRE_THROWS_AS((void)semver::from_string("not-a-version"), std::system_error);
    REQUIRE_THROWS_AS((void)semver::from_string(""),              std::system_error);
    REQUIRE_THROWS_AS((void)semver::from_string("1.2.3garbage"),  std::system_error);
  }

  SUBCASE("what() shows the input, position, reason, and hint") {
    const auto what_of = [](const auto& call) -> std::string {
      try {
        (void)call();
      } catch (const std::system_error& e) {
        return e.what();
      }
      return {};
    };
    // std::system_error appends the text of its code, so only the prefix is compared.
    const auto starts = [](const std::string& text, const std::string& prefix) { return text.compare(0, prefix.size(), prefix) == 0; };
    CHECK(starts(what_of([] { return semver::from_string("v1.2.3"); }), "semver: invalid version \"v1.2.3\" at 0: invalid character (semver::clean accepts it)"));
    CHECK(starts(what_of([] { return semver::from_string("1.2"); }), "semver: invalid version \"1.2\" at 3: unexpected end of input (try semver::coerce)"));
    CHECK(starts(what_of([] { return semver::from_string<std::uint8_t>("256.0.0"); }), "semver: invalid version \"256.0.0\" at 2: number or range bound does not fit the component type (use a wider component type)"));
    CHECK(starts(what_of([] { return semver::from_string("1.2.3-"); }), "semver: invalid version \"1.2.3-\" at 6: empty prerelease or build identifier:"));
    // No hint: coerce would drop the prerelease that whitespace follows.
    CHECK(starts(what_of([] { return semver::from_string("1.2-rc "); }), "semver: invalid version \"1.2-rc \" at 3: invalid character:"));
    // Escaped input. Outside the macro: MSVC 19.29 misreads a raw string literal in a macro argument.
    const std::string escaped = R"(semver: invalid version "1.2.3-\"\\\x0a\x7f\xc3" at 6:)";
    CHECK(starts(what_of([] { return semver::from_string("1.2.3-\"\\\n\x7f\xc3"); }), escaped));
    // At most 64 bytes of the input are shown.
    const std::string long_input = "1.2.3-" + std::string(100, 'a') + "!";
    CHECK(starts(what_of([&] { return semver::from_string(long_input); }), "semver: invalid version \"1.2.3-" + std::string(58, 'a') + "\"... at 106: invalid character:"));
    const std::string input_64 = "1.2.3-" + std::string(57, 'a') + "!";
    CHECK(starts(what_of([&] { return semver::from_string(input_64); }), "semver: invalid version \"" + input_64 + "\" at 63: invalid character:"));
    const std::string input_65 = "1.2.3-" + std::string(58, 'a') + "!";
    CHECK(starts(what_of([&] { return semver::from_string(input_65); }), "semver: invalid version \"" + input_65.substr(0, 64) + "\"... at 64: invalid character:"));
    CHECK(starts(what_of([] { return semver::from_string(std::string_view{"1.2.3\0", 6}); }), "semver: invalid version \"1.2.3\\x00\" at 5: invalid character:"));
    const std::string over_limit(semver::max_input_length + 1, '1');
    CHECK(starts(what_of([&] { return semver::from_string(over_limit); }), "semver: invalid version \"" + over_limit.substr(0, 64) + "\"... at 0: input longer than max_input_length (the limit is SEMVER_MAX_INPUT_LENGTH)"));
  }

  SUBCASE("error code is invalid_argument for malformed input") {
    bool caught = false;
    try {
      (void)semver::from_string("garbage");
    } catch (const std::system_error& e) {
      caught = true;
      REQUIRE(e.code() == std::make_error_code(std::errc::invalid_argument));
    }
    REQUIRE(caught);
  }

  SUBCASE("error code is result_out_of_range on overflow") {
    bool caught = false;
    try {
      (void)semver::from_string<uint8_t>("256.0.0");
    } catch (const std::system_error& e) {
      caught = true;
      REQUIRE(e.code() == std::make_error_code(std::errc::result_out_of_range));
    }
    REQUIRE(caught);
  }

  SUBCASE("from_string result equals parse() result") {
    const auto v = semver::from_string("3.4.5-rc.2+sha.abc");
    version<> parsed;
    REQUIRE(parse("3.4.5-rc.2+sha.abc", parsed));
    REQUIRE(v == parsed);
  }
}

TEST_CASE("coerce normalizes prefixes, components and qualifiers") {
  struct row { std::string_view input, expected; };
  constexpr row cases[] = {
    {"1.2.3", "1.2.3"}, {"1.2", "1.2.0"}, {"1", "1.0.0"},
    {"v1.2.3", "1.2.3"}, {"V2.0", "2.0.0"},
    {"1.2.3-beta.1", "1.2.3-beta.1"}, {"1.2.3+build.42", "1.2.3+build.42"},
    {"01.2.3", "1.2.3"}, {"1.02.3", "1.2.3"}, {"1.2.03", "1.2.3"},
    {"v01.2", "1.2.0"}, {"001", "1.0.0"}, {"1.02", "1.2.0"},
    {"1.", "1.0.0"}, {"1.2.", "1.2.0"}, {"1.2.3.4", "1.2.3"}, {"1.2.3garbage", "1.2.3"},
    {"01.02.03-alpha.1", "1.2.3-alpha.1"},
    {"=1.2.3", "1.2.3"}, {"= 1.2.3", "1.2.3"}, {"=v1.2.3", "1.2.3"},
    {"= v1.2.3", "1.2.3"}, {"  =1.2.3", "1.2.3"}, {"=01.02.03", "1.2.3"},
    {"=1", "1.0.0"}, {"=1.2", "1.2.0"}, {"=1.2.3-alpha.1", "1.2.3-alpha.1"},
    {"1.0.0-01", "1.0.0"}, {"1.2.3-0123", "1.2.3"},
    {"1.2.3-alpha.", "1.2.3"}, {"1.2.3-alpha..1", "1.2.3"},
    {"1.2.3-", "1.2.3"}, {"1.2.3+", "1.2.3"}, {"1.2.3-alpha+", "1.2.3"},
    {"1.2.3-alpha.1", "1.2.3-alpha.1"},
    {"\tv1.2", "1.2.0"}, {"\n=\tv1.2.3", "1.2.3"}, {"\r\n1.2.3\r\n", "1.2.3"},
  };
  for (const auto& c : cases) {
    CAPTURE(c.input);
    const auto v = coerce(c.input);
    REQUIRE(v);
    CHECK(v->to_string() == c.expected);
  }
}

TEST_CASE("coerce rejects invalid input and overflow") {
  for (const auto text : {"", "abc", "not-a-version", "==1.2.3", "=", "=abc",
      "18446744073709551616.0.0", "1.18446744073709551616.0", "1.2.18446744073709551616"}) {
    CAPTURE(text);
    CHECK_FALSE(coerce(text));
  }
  for (const auto text : {"256.0.0", "1.256.0", "1.2.256"}) {
    CAPTURE(text);
    CHECK_FALSE(coerce<std::uint8_t>(text));
  }
  CHECK_FALSE(coerce(std::string(SEMVER_MAX_INPUT_LENGTH + 1, '1')));
}

TEST_CASE("coerce limits the raw input before normalization") {
  SUBCASE("valid shorthand qualifiers at the raw input limit are preserved") {
    std::string prerelease{"1-"};
    prerelease.append(max_input_length - prerelease.size(), 'a');
    REQUIRE(prerelease.size() == max_input_length);
    const auto prerelease_version = coerce(prerelease);
    REQUIRE(prerelease_version.has_value());
    REQUIRE(prerelease_version->prerelease_tag().size() == max_input_length - 2);

    std::string build{"1+"};
    build.append(max_input_length - build.size(), 'b');
    REQUIRE(build.size() == max_input_length);
    const auto build_version = coerce(build);
    REQUIRE(build_version.has_value());
    REQUIRE(build_version->build_metadata().size() == max_input_length - 2);
  }
}

TEST_CASE("coerce search finds the first version that fits") {
  struct row { std::string_view input, expected; };
  constexpr row cases[] = {
    {"version 1.2", "1.2.0"}, {"refs/tags/v1.2.3", "1.2.3"}, {"pkg@1.2.3-rc.1", "1.2.3-rc.1"},
    {"abc1.2.3def", "1.2.3"}, {"release-2", "2.0.0"}, {"1.2.3", "1.2.3"}, {"  =v1.2", "1.2.0"},
    {"v1.2.3-rc.1 released", "1.2.3"}, {"x 01.02.03-alpha+b", "1.2.3-alpha+b"},
    {"18446744073709551616 then 4.5", "4.5.0"}, {"4294967296.1 or 3", "1.0.0"}, {"1.4294967296.0 7.8", "1.0.0"},
    {"1.2.18446744073709551616-rc", "1.2.0"},
  };
  for (const auto& c : cases) {
    CAPTURE(c.input);
    const auto v = coerce(c.input, coerce_mode::search);
    REQUIRE(v);
    CHECK(v->to_string() == c.expected);
  }

  SUBCASE("a major that does not fit is skipped, a minor or patch ends the version") {
    for (const auto& c : {row{"v256 and 9.9.9", "9.9.9"}, row{"256.1.1", "1.1.0"}, row{"1.300.2", "1.0.0"}, row{"1.2.300-rc", "1.2.0"}}) {
      CAPTURE(c.input);
      const auto v = coerce<std::uint8_t>(c.input, coerce_mode::search);
      REQUIRE(v);
      CHECK(v->to_string() == c.expected);
    }
    CHECK_FALSE(coerce<std::uint8_t>("1.300.2"));
    CHECK(coerce<std::uint8_t, std::uint64_t>("1.300.2", coerce_mode::search) == version<std::uint8_t, std::uint64_t>{1, 300, 2});
    CHECK(coerce<std::uint64_t, std::uint8_t>("1.300.2", coerce_mode::search) == version<std::uint64_t, std::uint8_t>{1, 0, 0});
    CHECK_FALSE(coerce<std::uint8_t>("000000000000000000000000256", coerce_mode::search));
    CHECK(coerce("000000000000000000000000256", coerce_mode::search) == version<>{256, 0, 0});
  }

  SUBCASE("search gives the start result whenever start succeeds") {
    for (const auto text : {"1.2.3", " v1.2", "=01.02.03-alpha+b", "1.2.3-rc.1 x", "1.2.3.4", "1.", "\r\n1.2.3\r\n"}) {
      CAPTURE(text);
      const auto start = coerce(text);
      REQUIRE(start);
      CHECK(coerce(text, coerce_mode::search) == start);
    }
    using namespace std::string_view_literals;
    CHECK(coerce("\0" "1.2"sv, coerce_mode::search) == version<>{1, 2, 0});
    CHECK_FALSE(coerce("\0" "1.2"sv));
    CHECK_FALSE(coerce("v1.2 then", static_cast<coerce_mode>(7)) != coerce("v1.2 then"));
    CHECK_FALSE(coerce("version 1.2", static_cast<coerce_mode>(7)));
  }

  SUBCASE("start mode and invalid input") {
    CHECK_FALSE(coerce("version 1.2", coerce_mode::start));
    CHECK(coerce("v1.2", coerce_mode::start) == coerce("v1.2"));
    for (const auto text : {"", "abc", "v.x", "18446744073709551616"}) {
      CAPTURE(text);
      CHECK_FALSE(coerce(text, coerce_mode::search));
    }
    CHECK_FALSE(coerce<std::uint8_t>("256 300", coerce_mode::search));
    std::string long_text(SEMVER_MAX_INPUT_LENGTH, 'a');
    long_text.back() = '1';
    CHECK(coerce(long_text, coerce_mode::search) == version<>{1, 0, 0});
    long_text += '2';
    CHECK_FALSE(coerce(long_text, coerce_mode::search));
  }
}

TEST_CASE("clean strips wrappers and parses strictly") {
  struct row { std::string_view input, expected; };
  constexpr row cases[] = {
    {"1.2.3", "1.2.3"}, {"=1.2.3", "1.2.3"}, {"=v1.2.3", "1.2.3"},
    {"v1.2.3-alpha", "1.2.3-alpha"}, {"  1.2.3  ", "1.2.3"},
    {"  =v1.2.3  ", "1.2.3"}, {"  = v1.2.3  ", "1.2.3"},
    {"v1.2.3+build.42", "1.2.3+build.42"}, {"1.2.3-alpha.1+build", "1.2.3-alpha.1+build"},
    // ASCII whitespace, as in ranges: tags read from files, command output, or CRLF lines.
    {"v1.2.3\n", "1.2.3"}, {"v1.2.3\r\n", "1.2.3"}, {"\tv1.2.3", "1.2.3"},
    {"\f\v=\tv1.2.3-rc.1 \t\r\n", "1.2.3-rc.1"},
  };
  for (const auto& c : cases) {
    CAPTURE(c.input);
    const auto v = clean(c.input);
    REQUIRE(v);
    CHECK(v->to_string() == c.expected);
  }
  for (const auto text : {"1", "1.2", "~1.2.3", ">=1.2.3", "==1.2.3"}) {
    CAPTURE(text);
    CHECK_FALSE(clean(text));
  }
  // Whitespace inside the version, other control bytes, and non-ASCII spaces stay invalid.
  for (const auto text : {"1.2.3\n-rc", "v 1\t.2.3", "1.2.3\x01", "\xC2\xA0" "1.2.3"}) {
    CAPTURE(text);
    CHECK_FALSE(clean(text));
  }
  CHECK_FALSE(clean(std::string_view{"1.2.3\0", 6}));
}

TEST_CASE("clean rejects over-limit input before trimming") {
  std::string input(SEMVER_MAX_INPUT_LENGTH + 1, ' ');
  input.replace(input.size() - 5, 5, "1.2.3");
  CHECK_FALSE(clean(input));
}

TEST_CASE("parse() leaves output unchanged on failure") {
  SUBCASE("failed parse after valid parse does not corrupt output") {
    version<> v;
    REQUIRE(parse("1.2.3-alpha", v));
    REQUIRE_FALSE(parse("not-a-version", v));
    REQUIRE(v.major() == 1);
    REQUIRE(v.minor() == 2);
    REQUIRE(v.patch() == 3);
    REQUIRE(v.prerelease_tag() == "alpha");
  }

  SUBCASE("default-constructed version (0.1.0) unchanged after failure") {
    version<> v;
    REQUIRE_FALSE(parse("", v));
    REQUIRE(v.major() == 0);
    REQUIRE(v.minor() == 1);
    REQUIRE(v.patch() == 0);
  }

  SUBCASE("integer overflow failure leaves previous value unchanged") {
    version<uint8_t> v;
    REQUIRE(parse("1.2.3", v));
    REQUIRE_FALSE(parse("256.0.0", v));
    REQUIRE(v.major() == 1);
    REQUIRE(v.minor() == 2);
    REQUIRE(v.patch() == 3);
  }
}

TEST_CASE("parse replaces every part of a filled output") {
  version<> v{7, 8, 9, "sentinel", "keep"};
  REQUIRE(parse("1.2.3", v));
  CHECK(v.to_string() == "1.2.3");
  REQUIRE(parse("1.2.3-rc.1+exp", v));
  CHECK(v.to_string() == "1.2.3-rc.1+exp");
  const std::string_view text = "4.5.6+b";
  REQUIRE(from_chars(text.data(), text.data() + text.size(), v));
  CHECK(v.to_string() == "4.5.6+b");
  REQUIRE(from_chars(text.data(), text.data() + 5, v));
  CHECK(v.to_string() == "4.5.6");
}

TEST_CASE("parse input may be a tag of the output") {
  // A prerelease or build tag is itself a valid input only when it looks like a version, as in these rows.
  struct row {
    std::string_view prerelease;
    std::string_view build;
    bool from_prerelease;
    std::string_view expected;
  };
  constexpr row cases[] = {
    {"1.2.3-a.b", "x", true, "1.2.3-a.b"},
    {"1.2.3-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "", true, "1.2.3-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"},
    {"rc", "1.2.3-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", false, "1.2.3-bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"},
    {"", "1.2.3", false, "1.2.3"},
  };
  for (const auto& c : cases) {
    CAPTURE(c.prerelease);
    CAPTURE(c.build);
    version<> strict{4, 5, 6, c.prerelease, c.build};
    const auto strict_text = c.from_prerelease ? strict.prerelease_tag() : strict.build_metadata();
    const auto parsed = parse(strict_text, strict);
    CHECK(parsed.ec == std::errc{});
    CHECK(parsed.ptr == strict_text.data() + strict_text.size());
    CHECK(strict.to_string() == c.expected);

    version<> prefix{4, 5, 6, c.prerelease, c.build};
    const auto prefix_text = c.from_prerelease ? prefix.prerelease_tag() : prefix.build_metadata();
    const auto result = from_chars(prefix_text.data(), prefix_text.data() + prefix_text.size(), prefix);
    CHECK(result.ec == std::errc{});
    CHECK(result.ptr == prefix_text.data() + prefix_text.size());
    CHECK(prefix.to_string() == c.expected);
  }

  SUBCASE("an invalid tag leaves the output unchanged") {
    version<> leading_zero{4, 5, 6, "rc", "01.2.3"};
    const auto zero_text = leading_zero.build_metadata();
    const auto parsed = parse(zero_text, leading_zero);
    CHECK(parsed.ec == std::errc::invalid_argument);
    CHECK(parsed.ptr == zero_text.data() + 1);
    CHECK(leading_zero.to_string() == "4.5.6-rc+01.2.3");
    const auto prefix = from_chars(zero_text.data(), zero_text.data() + zero_text.size(), leading_zero);
    CHECK(prefix.ec == std::errc::invalid_argument);
    CHECK(leading_zero.to_string() == "4.5.6-rc+01.2.3");

    version<> extra{4, 5, 6, "rc", "1.2.3.4"};
    const auto extra_text = extra.build_metadata();
    const auto strict = parse(extra_text, extra);
    CHECK(strict.ec == std::errc::invalid_argument);
    CHECK(strict.ptr == extra_text.data() + 5);
    CHECK(extra.to_string() == "4.5.6-rc+1.2.3.4");
    const auto longest = from_chars(extra_text.data(), extra_text.data() + extra_text.size(), extra);
    CHECK(longest.ec == std::errc{});
    CHECK(longest.ptr == extra_text.data() + 5);
    CHECK(extra.to_string() == "1.2.3");
  }
}

TEST_CASE("strict and prefix parsing keep their distinct error positions") {
  struct row {
    std::string_view input;
    std::errc parse_error;
    std::size_t parse_offset;
    std::errc prefix_error;
    std::size_t prefix_offset;
    std::string_view prefix_text;
  };
  constexpr row cases[] = {
    {"256.0.0", std::errc::result_out_of_range, 2, std::errc::result_out_of_range, 7, ""},
    {"1.2.3-alpha..1", std::errc::invalid_argument, 12, std::errc{}, 11, "1.2.3-alpha"},
  };
  for (const auto& c : cases) {
    CAPTURE(c.input);
    INFO("component types: uint8_t/uint8_t/uint8_t");
    semver::version<std::uint8_t> strict{7, 8, 9, "sentinel", "keep"};
    const auto parsed = semver::parse(c.input, strict);
    CHECK(parsed.ec == c.parse_error);
    CHECK(parsed.ptr == c.input.data() + c.parse_offset);
    CHECK(strict.to_string() == "7.8.9-sentinel+keep");

    semver::version<std::uint8_t> prefix{7, 8, 9, "sentinel", "keep"};
    const auto result = semver::from_chars(c.input.data(), c.input.data() + c.input.size(), prefix);
    CHECK(result.ec == c.prefix_error);
    CHECK(result.ptr == c.input.data() + c.prefix_offset);
    CHECK(prefix.to_string() == (c.prefix_error == std::errc{} ? c.prefix_text : "7.8.9-sentinel+keep"));
  }
}

TEST_CASE("diagnose reports the position and reason of parse errors") {
  struct row {
    std::string_view input;
    semver::parse_error reason;
    std::size_t position;
    semver::parse_hint hint;
  };
  using semver::parse_error;
  using semver::parse_hint;
  constexpr row cases[] = {
    {"", parse_error::empty_input, 0, parse_hint::none},
    {"1.2", parse_error::unexpected_end, 3, parse_hint::use_coerce},
    {"1.2.", parse_error::unexpected_end, 4, parse_hint::use_coerce},
    {"1.2.x", parse_error::invalid_character, 4, parse_hint::use_coerce},
    {"1.x.*", parse_error::invalid_character, 2, parse_hint::use_coerce},
    {"1.2.x.3", parse_error::invalid_character, 4, parse_hint::use_coerce},
    {"1.2.3.4", parse_error::invalid_character, 5, parse_hint::use_coerce},
    {"v1.2.3", parse_error::invalid_character, 0, parse_hint::use_clean},
    {"=v 1.2.3-rc", parse_error::invalid_character, 0, parse_hint::use_clean},
    {"1.2.3 ", parse_error::invalid_character, 5, parse_hint::use_clean},
    {"v1.2", parse_error::invalid_character, 0, parse_hint::use_coerce},
    {"1.2-rc", parse_error::invalid_character, 3, parse_hint::use_coerce},
    {"1.2-rc+b.1", parse_error::invalid_character, 3, parse_hint::use_coerce},
    {"v1.2+b", parse_error::invalid_character, 0, parse_hint::use_coerce},
    // coerce would drop text other than extra numbers, or fail on a number that does not fit.
    {"1.2.3rc1", parse_error::invalid_character, 5, parse_hint::none},
    {"1.0b2", parse_error::invalid_character, 3, parse_hint::none},
    {"1.2x", parse_error::invalid_character, 3, parse_hint::none},
    {"1.2.xyz", parse_error::invalid_character, 4, parse_hint::none},
    {"1.2.x86", parse_error::invalid_character, 4, parse_hint::none},
    {"1.2.*7", parse_error::invalid_character, 4, parse_hint::none},
    {"1.2.x-rc", parse_error::invalid_character, 4, parse_hint::none},
    {"1.2.3.beta", parse_error::invalid_character, 5, parse_hint::none},
    {"1.2.3 -rc.1", parse_error::invalid_character, 5, parse_hint::none},
    {"v1.2 beta", parse_error::invalid_character, 0, parse_hint::none},
    {"1.2.3_beta ", parse_error::invalid_character, 5, parse_hint::none},
    {" 1.2.3-01", parse_error::invalid_character, 0, parse_hint::none},
    {"v1.2.3+b..c", parse_error::invalid_character, 0, parse_hint::none},
    {"0500", parse_error::leading_zero, 1, parse_hint::none},
    {"v256.0.0", parse_error::invalid_character, 0, parse_hint::none},
    {"v1.2.99999999999999999999", parse_error::invalid_character, 0, parse_hint::none},
    {"x1.2.3", parse_error::invalid_character, 0, parse_hint::none},
    {"v", parse_error::invalid_character, 0, parse_hint::none},
    {"1.2-rc.01", parse_error::invalid_character, 3, parse_hint::none},
    {"v1.2-rc.01", parse_error::invalid_character, 0, parse_hint::none},
    {"1-rc..1", parse_error::invalid_character, 1, parse_hint::none},
    {"1.2-rc+", parse_error::invalid_character, 3, parse_hint::none},
    {"1.2.-rc", parse_error::invalid_character, 4, parse_hint::none},
    {"1.2.3.4-rc", parse_error::invalid_character, 5, parse_hint::none},
    {"1.2.3.4+b", parse_error::invalid_character, 5, parse_hint::none},
    {"1.2-rc ", parse_error::invalid_character, 3, parse_hint::none},
    {"v1.2-rc.1+b\t", parse_error::invalid_character, 0, parse_hint::none},
    {"01.2.3-rc\n", parse_error::leading_zero, 1, parse_hint::none},
    {"01.2.3+ci ", parse_error::leading_zero, 1, parse_hint::none},
    {" 01.2.3-rc", parse_error::invalid_character, 0, parse_hint::use_coerce},
    {"1.2 ", parse_error::invalid_character, 3, parse_hint::use_coerce},
    {"1.2.3-rc ", parse_error::invalid_character, 8, parse_hint::use_clean},
    {"01.2.3", parse_error::leading_zero, 1, parse_hint::use_coerce},
    {"1.2.03", parse_error::leading_zero, 5, parse_hint::use_coerce},
    {"1.2.3-01", parse_error::leading_zero, 6, parse_hint::none},
    {"1.2.3-", parse_error::empty_identifier, 6, parse_hint::none},
    {"1.2.3-a.", parse_error::empty_identifier, 8, parse_hint::none},
    {"1.2.3+b..c", parse_error::empty_identifier, 8, parse_hint::none},
    {"256.0.0", parse_error::overflow, 2, parse_hint::wider_type},
    {"1.65536.0", parse_error::overflow, 6, parse_hint::wider_type},
    {"1.2.18446744073709551616", parse_error::overflow, 23, parse_hint::none},
    {"256.0.0-01", parse_error::overflow, 2, parse_hint::none},
    {"256.0", parse_error::overflow, 2, parse_hint::none},
    {"1.2.3-rc.1+build.5", parse_error::none, 18, parse_hint::none},
  };
  for (const auto& c : cases) {
    CAPTURE(c.input);
    const auto diagnostic = semver::diagnose<std::uint8_t, std::uint16_t, std::uint64_t>(c.input);
    CHECK(diagnostic.reason == c.reason);
    CHECK(diagnostic.position == c.position);
    CHECK(diagnostic.hint == c.hint);

    semver::version<std::uint8_t, std::uint16_t, std::uint64_t> v;
    const auto result = semver::parse(c.input, v);
    CHECK(diagnostic.code() == result.ec);
    if (!result && !c.input.empty())
      CHECK(result.ptr == c.input.data() + diagnostic.position);
  }

  CHECK(semver::diagnose("256.0.0").reason == parse_error::none);
  const std::string long_version = "1.2.3-" + std::string(semver::max_input_length, 'a');
  CHECK(semver::diagnose(long_version).reason == parse_error::input_too_long);
  CHECK(semver::diagnose(long_version).position == 0);
  CHECK(semver::diagnose(long_version).hint == semver::parse_hint::input_limit);
  CHECK(semver::diagnose<std::uint8_t>("256.18446744073709551616.0").hint == semver::parse_hint::none);
  CHECK(semver::diagnose<std::uint64_t>("18446744073709551616.0.0").hint == semver::parse_hint::none);
  CHECK(semver::diagnose("1.2.4294967296").hint == semver::parse_hint::wider_type);
  CHECK(semver::diagnose("v1.2.4294967296").hint == semver::parse_hint::none);
  CHECK(semver::diagnose("01.2.4294967296").hint == semver::parse_hint::none);
}

TEST_CASE("parse_diagnostic messages and error codes") {
  using semver::parse_error;
  const parse_error reasons[] = {parse_error::none, parse_error::empty_input, parse_error::input_too_long, parse_error::unexpected_end,
    parse_error::invalid_character, parse_error::leading_zero, parse_error::empty_identifier, parse_error::overflow,
    parse_error::missing_whitespace, parse_error::unsupported_term, parse_error::invalid_hyphen_range};
  std::vector<std::string_view> messages;
  for (const auto reason : reasons) {
    const semver::parse_diagnostic diagnostic{0, reason};
    CAPTURE(diagnostic.message());
    CHECK_FALSE(diagnostic.message().empty());
    CHECK(std::find(messages.begin(), messages.end(), diagnostic.message()) == messages.end());
    messages.push_back(diagnostic.message());
    const auto expected = reason == parse_error::none ? std::errc{}
      : reason == parse_error::input_too_long ? std::errc::value_too_large
      : reason == parse_error::overflow ? std::errc::result_out_of_range
      : std::errc::invalid_argument;
    CHECK(diagnostic.code() == expected);
  }
  CHECK(semver::parse_diagnostic{}.message() == "valid");

  using semver::parse_hint;
  CHECK(semver::parse_diagnostic{}.hint_message().empty());
  std::vector<std::string_view> hints;
  for (const auto hint : {parse_hint::use_clean, parse_hint::use_coerce, parse_hint::wider_type, parse_hint::input_limit}) {
    const semver::parse_diagnostic diagnostic{0, parse_error::invalid_character, hint};
    CAPTURE(diagnostic.hint_message());
    CHECK_FALSE(diagnostic.hint_message().empty());
    CHECK(std::find(hints.begin(), hints.end(), diagnostic.hint_message()) == hints.end());
    hints.push_back(diagnostic.hint_message());
  }
}
