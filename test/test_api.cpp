// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <algorithm>
#include <array>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
#include <semver.hpp>

using namespace semver;

static_assert(!std::is_convertible<from_chars_result, bool>::value);
static_assert(!std::is_convertible<to_chars_result, bool>::value);
static_assert(std::is_constructible<bool, from_chars_result>::value);
static_assert(std::is_constructible<bool, to_chars_result>::value);
static_assert(from_chars_result{nullptr, std::errc{}});
static_assert(!from_chars_result{nullptr, std::errc::invalid_argument});
static_assert(to_chars_result{nullptr, std::errc{}});
static_assert(!to_chars_result{nullptr, std::errc::value_too_large});
static_assert(noexcept(bool(from_chars_result{})));
static_assert(noexcept(bool(to_chars_result{})));
// libc++ does not declare string_view(const char*) noexcept, so the check passes a string_view.
static_assert(noexcept(diagnose(std::string_view{})));
// noexcept is part of a function type: adding it breaks explicit specializations and assignments to a deduced pointer.
static_assert(std::is_same_v<decltype(&valid<>), bool (*)(std::string_view)>);
static_assert(!noexcept(satisfies(version<>{}, std::string_view{})));

TEST_CASE("names of 1.0.x functions still work without a target type") {
  const std::array<std::string_view, 3> texts{"1.2", "v3", "x"};
  std::vector<std::optional<version<>>> out;
  std::transform(texts.begin(), texts.end(), std::back_inserter(out), coerce<>);
  REQUIRE(out.size() == 3);
  CHECK(out[0] == version<>{1, 2, 0});
  CHECK(out[1] == version<>{3, 0, 0});
  CHECK_FALSE(out[2]);
  const std::function<std::optional<version<>>(std::string_view)> by_function = coerce<>;
  CHECK(by_function("1.2") == version<>{1, 2, 0});

  using u32 = std::uint32_t;
  const auto print = &to_chars<u32, u32, u32>;
  char buffer[16];
  CHECK(std::string_view(buffer, static_cast<std::size_t>(print(buffer, buffer + 16, version<>{1, 2, 3}).ptr - buffer)) == "1.2.3");
  CHECK(std::string_view(buffer, static_cast<std::size_t>(to_chars<u32, u32, u32>(buffer, buffer + 16, {4, 5, 6}).ptr - buffer)) == "4.5.6");

  const auto stream = &semver::operator<< <std::char_traits<char>, u32, u32, u32>;
  std::ostringstream os;
  stream(os, version<>{1, 2, 3});
  CHECK(os.str() == "1.2.3");
}

TEST_CASE("full parse and format results convert to bool explicitly") {
  version<> v;
  const auto parse_ok = [&v](std::string_view text) -> bool { return static_cast<bool>(parse(text, v)); };
  REQUIRE(parse("1.2.3", v));
  REQUIRE_FALSE(parse("1.2.x", v));
  REQUIRE(parse_ok("1.2.3"));
  REQUIRE_FALSE(parse_ok("1.2.x"));

  constexpr char input[] = "1.2.3";
  REQUIRE(from_chars(input, input + sizeof(input) - 1, v));

  char buffer[16]{};
  const auto format_ok = [&v, &buffer](std::size_t size) -> bool {
    return static_cast<bool>(to_chars(buffer, buffer + size, v));
  };
  REQUIRE(to_chars(buffer, buffer + sizeof(buffer), v));
  REQUIRE_FALSE(to_chars(buffer, buffer + 1, v));
  REQUIRE(format_ok(sizeof(buffer)));
  REQUIRE_FALSE(format_ok(1));
}

TEST_CASE("inc preserves the documented increment rules") {
  struct row {
    std::string_view input;
    version_change change;
    std::string_view prerelease;
    std::string_view expected;
  };
  constexpr row cases[] = {
    {"1.0.0-alpha.9", version_change::prerelease, "", "1.0.0-alpha.10"},
    {"1.0.0-9", version_change::prerelease, "", "1.0.0-10"},
    {"1.0.0-alpha", version_change::prerelease, "", "1.0.0-alpha.0"},
    {"1.0.0-alpha.1", version_change::prerelease, "", "1.0.0-alpha.2"},
    {"1.0.0-18446744073709551616", version_change::prerelease, "", "1.0.0-18446744073709551617"},
    {"1.0.0-alpha.999999999999999999999999999999", version_change::prerelease, "", "1.0.0-alpha.1000000000000000000000000000000"},
    {"1.0.0", version_change::prerelease, "", "1.0.1-0"},
    {"1.0.0", version_change::premajor, "", "2.0.0-0"},
    {"1.0.0", version_change::preminor, "", "1.1.0-0"},
    {"1.0.0", version_change::prepatch, "", "1.0.1-0"},
    {"1.2.3", version_change::major, "", "2.0.0"},
    {"1.2.3", version_change::minor, "", "1.3.0"},
    {"1.2.3", version_change::patch, "", "1.2.4"},
    {"1.2.3", version_change::premajor, "", "2.0.0-0"},
    {"1.2.3", version_change::preminor, "", "1.3.0-0"},
    {"1.2.3", version_change::prerelease, "", "1.2.4-0"},
    {"1.2.3-alpha.1", version_change::prerelease, "", "1.2.3-alpha.2"},
    {"1.2.3-beta", version_change::prerelease, "", "1.2.3-beta.0"},
    {"1.2.3", version_change::premajor, "alpha", "2.0.0-alpha"},
    {"1.2.3", version_change::premajor, "beta", "2.0.0-beta"},
    {"1.2.3", version_change::preminor, "rc.1", "1.3.0-rc.1"},
    {"1.2.3", version_change::prepatch, "alpha", "1.2.4-alpha"},
    {"1.2.3", version_change::prerelease, "alpha", "1.2.4-alpha"},
    {"1.0.0-alpha.1", version_change::prerelease, "beta", "1.0.0-beta"},
    {"1.2.3-alpha", version_change::prerelease, "alpha.1", "1.2.3-alpha.1"},
    {"1.2.3-beta", version_change::prerelease, "alpha", "1.2.3-alpha"},
    {"1.2.3-alpha.5", version_change::prerelease, "alpha.1", "1.2.3-alpha.1"},
    {"1.2.3-alpha.1", version_change::prerelease, "alpha", "1.2.3-alpha"},
    {"1.2.3-alpha.9", version_change::prerelease, "alpha", "1.2.3-alpha"},
    {"1.2.3-alpha", version_change::prerelease, "alpha", "1.2.3-alpha"},
    {"1.2.3-alpha.1", version_change::prerelease, "alpha.1", "1.2.3-alpha.1"},
    {"1.2.3-1", version_change::prerelease, "1", "1.2.3-1"},
    {"1.2.3-alpha.1.beta", version_change::prerelease, "", "1.2.3-alpha.1.beta.0"},
    {"1.2.3-alpha.1.beta", version_change::prerelease, "alpha", "1.2.3-alpha"},
    {"1.2.3-alpha.beta.1", version_change::prerelease, "", "1.2.3-alpha.beta.2"},
    {"1.2.3-alpha.beta", version_change::prerelease, "", "1.2.3-alpha.beta.0"},
    {"1.2.3-alpha.9.beta", version_change::prerelease, "", "1.2.3-alpha.9.beta.0"},
    {"1.2.3-9.alpha", version_change::prerelease, "", "1.2.3-9.alpha.0"},
    {"1.2.3-a.999999999999999999999999999999.b", version_change::prerelease, "", "1.2.3-a.999999999999999999999999999999.b.0"},
    {"1.0.0-9007199254740991", version_change::prerelease, "", "1.0.0-9007199254740992"},
    {"1.2.3-alpha.beta.1", version_change::prerelease, "alpha.beta", "1.2.3-alpha.beta"},
    {"1.2.3-1.5", version_change::prerelease, "1", "1.2.3-1"},
    {"1.2.3-rc.1", version_change::preminor, "rc", "1.3.0-rc"},
    {"1.2.3-rc.1+build", version_change::prerelease, "rc", "1.2.3-rc"},
    {"1.2.3-rc.1+build", version_change::major, "", "2.0.0"},
    {"1.2.3-rc.1+build", version_change::minor, "", "1.3.0"},
    {"1.2.3-rc.1+build", version_change::patch, "", "1.2.4"},
    {"1.0.0-alpha", version_change::major, "", "2.0.0"},
    {"1.0.0-alpha", version_change::minor, "", "1.1.0"},
    {"1.0.0-alpha", version_change::patch, "", "1.0.1"},
    {"1.0.0-rc.1+build", version_change::major, "", "2.0.0"},
    {"1.1.0-alpha", version_change::major, "", "2.0.0"},
    {"1.0.1-alpha", version_change::major, "", "2.0.0"},
    {"1.2.0-alpha", version_change::minor, "", "1.3.0"},
    {"1.2.1-alpha", version_change::minor, "", "1.3.0"},
    {"0.0.0-0", version_change::major, "", "1.0.0"},
    {"1.0.0-alpha", version_change::premajor, "", "2.0.0-0"},
    {"1.2.0-alpha", version_change::preminor, "", "1.3.0-0"},
    {"1.2.3-alpha", version_change::prepatch, "", "1.2.4-0"},
  };
  for (const auto& c : cases) {
    CAPTURE(c.input);
    CAPTURE(c.change);
    CAPTURE(c.prerelease);
    const auto input = from_string(c.input);
    const auto result = c.prerelease.empty() ? inc(input, c.change) : inc(input, c.change, c.prerelease);
    REQUIRE(result);
    CHECK(result->to_string() == c.expected);
    CHECK(input.to_string() == c.input);
  }
}

TEST_CASE("inc rejects unsupported changes and invalid tags") {
  for (const auto text : {"1.0.0", "1.2.3"}) {
    CAPTURE(text);
    const auto v = from_string(text);
    CHECK_FALSE(inc(v, version_change::none));
    CHECK_FALSE(inc(v, static_cast<version_change>(255)));
    for (const auto tag : {"01", "alpha.", "alpha!", "bad pre!"}) {
      CAPTURE(tag);
      CHECK_FALSE(inc(v, version_change::premajor, tag));
    }
    CHECK_FALSE(inc(v, version_change::major, "beta"));
    CHECK_FALSE(inc(v, version_change::minor, "rc.1"));
    CHECK_FALSE(inc(v, version_change::patch, "0"));
  }
}

TEST_CASE("inc without a prerelease tag returns a version greater than its input") {
  constexpr std::string_view inputs[] = {"0.0.0", "1.2.3", "1.2.3-0", "1.2.3-1", "1.2.3-alpha", "1.2.3-alpha.1", "1.2.3-alpha.beta", "1.2.3-beta+b", "1.2.3-rc.1"};
  constexpr version_change changes[] = {version_change::major, version_change::minor, version_change::patch, version_change::premajor,
                                        version_change::preminor, version_change::prepatch, version_change::prerelease};
  for (const auto input : inputs) {
    const auto v = from_string(input);
    for (const auto change : changes) {
      CAPTURE(input);
      CAPTURE(change);
      const auto result = inc(v, change);
      REQUIRE(result);
      CHECK(v < *result);
    }
  }
}

TEST_CASE("inc() returns nullopt on integer overflow") {
  SUBCASE("major overflow with uint8_t") {
    const version<uint8_t> v{uint8_t{255}, uint8_t{0}, uint8_t{0}};
    CHECK_FALSE(inc(v, version_change::major).has_value());
    CHECK_FALSE(inc(v, version_change::premajor).has_value());
  }

  SUBCASE("minor overflow with uint8_t") {
    const version<uint8_t> v{uint8_t{1}, uint8_t{255}, uint8_t{0}};
    CHECK_FALSE(inc(v, version_change::minor).has_value());
    CHECK_FALSE(inc(v, version_change::preminor).has_value());
  }

  SUBCASE("patch overflow with uint8_t") {
    const version<uint8_t> v{uint8_t{1}, uint8_t{2}, uint8_t{255}};
    CHECK_FALSE(inc(v, version_change::patch).has_value());
    CHECK_FALSE(inc(v, version_change::prepatch).has_value());
  }

  SUBCASE("patch overflow for prerelease bump without existing tag") {
    const version<uint8_t> v{uint8_t{1}, uint8_t{2}, uint8_t{255}};
    CHECK_FALSE(inc(v, version_change::prerelease).has_value());
  }

  SUBCASE("prerelease with existing tag does not bump patch") {
    const version<uint8_t> v{uint8_t{1}, uint8_t{2}, uint8_t{255}, "alpha.1"};
    const auto r = inc(v, version_change::prerelease);
    REQUIRE(r.has_value());
    CHECK(r->to_string() == "1.2.255-alpha.2");
  }

  SUBCASE("prerelease with a tag at the maximum patch") {
    CHECK_FALSE(inc(version<uint8_t>{uint8_t{1}, uint8_t{2}, uint8_t{255}}, version_change::prerelease, "rc"));
    CHECK(inc(version<uint8_t>{uint8_t{1}, uint8_t{2}, uint8_t{255}, "rc"}, version_change::prerelease, "rc") == version<uint8_t>{uint8_t{1}, uint8_t{2}, uint8_t{255}, "rc"});
  }

  SUBCASE("a prerelease at the maximum overflows as a release does") {
    CHECK_FALSE(inc(version<uint8_t>{uint8_t{255}, uint8_t{0}, uint8_t{0}, "rc"}, version_change::major));
    CHECK_FALSE(inc(version<uint8_t>{uint8_t{1}, uint8_t{255}, uint8_t{0}, "rc"}, version_change::minor));
    CHECK_FALSE(inc(version<uint8_t>{uint8_t{1}, uint8_t{2}, uint8_t{255}, "rc"}, version_change::patch));
  }

  SUBCASE("uint64_t max major returns nullopt") {
    const version<uint64_t> v{std::numeric_limits<uint64_t>::max(), uint64_t{0}, uint64_t{0}};
    CHECK_FALSE(inc(v, version_change::major).has_value());
    CHECK_FALSE(inc(v, version_change::premajor).has_value());
  }
}

namespace {

TEST_CASE("bump versions") {
  SUBCASE("bump_major increments major, resets minor and patch to 0") {
    version<> v;
    REQUIRE(parse("1.2.3", v));
    const auto b = v.bump_major();
    REQUIRE(b.major() == 2);
    REQUIRE(b.minor() == 0);
    REQUIRE(b.patch() == 0);
  }

  SUBCASE("bump_minor increments minor, resets patch to 0, keeps major") {
    version<> v;
    REQUIRE(parse("1.2.3", v));
    const auto b = v.bump_minor();
    REQUIRE(b.major() == 1);
    REQUIRE(b.minor() == 3);
    REQUIRE(b.patch() == 0);
  }

  SUBCASE("bump_patch increments patch only") {
    version<> v;
    REQUIRE(parse("1.2.3", v));
    const auto b = v.bump_patch();
    REQUIRE(b.major() == 1);
    REQUIRE(b.minor() == 2);
    REQUIRE(b.patch() == 4);
  }

  SUBCASE("bump_major clears pre-release tag") {
    version<> v;
    REQUIRE(parse("1.2.3-alpha.1", v));
    REQUIRE(v.bump_major().prerelease_tag().empty());
  }

  SUBCASE("bump_minor clears pre-release tag and resets patch") {
    version<> v;
    REQUIRE(parse("1.2.3-rc.2", v));
    const auto b = v.bump_minor();
    REQUIRE(b.prerelease_tag().empty());
    REQUIRE(b.minor() == 3);
    REQUIRE(b.patch() == 0);
  }

  SUBCASE("bump_patch clears pre-release tag") {
    version<> v;
    REQUIRE(parse("1.2.3-beta", v));
    const auto b = v.bump_patch();
    REQUIRE(b.prerelease_tag().empty());
    REQUIRE(b.patch() == 4);
  }

  SUBCASE("bump_major clears build metadata") {
    version<> v;
    REQUIRE(parse("1.2.3+build.42", v));
    REQUIRE(v.bump_major().build_metadata().empty());
  }

  SUBCASE("bump_patch clears both prerelease and build metadata") {
    version<> v;
    REQUIRE(parse("1.2.3-alpha+build", v));
    const auto b = v.bump_patch();
    REQUIRE(b.prerelease_tag().empty());
    REQUIRE(b.build_metadata().empty());
    REQUIRE(b.patch() == 4);
  }

  SUBCASE("without_prerelease preserves the core and build metadata") {
    version<> v;
    REQUIRE(parse("1.2.3-rc.2+build.7", v));
    const auto release = v.without_prerelease();
    REQUIRE(release.to_string() == "1.2.3+build.7");
    REQUIRE(v.to_string() == "1.2.3-rc.2+build.7");
  }

  SUBCASE("without_prerelease leaves a release unchanged") {
    version<> v;
    REQUIRE(parse("1.2.3+build.7", v));
    REQUIRE(v.without_prerelease().to_string() == "1.2.3+build.7");
  }

  SUBCASE("without_build_metadata preserves the core and prerelease tag") {
    version<> v;
    REQUIRE(parse("1.2.3-rc.2+build.7", v));
    const auto reproducible = v.without_build_metadata();
    REQUIRE(reproducible.to_string() == "1.2.3-rc.2");
    REQUIRE(v.to_string() == "1.2.3-rc.2+build.7");
  }

  SUBCASE("without_build_metadata leaves a version without metadata unchanged") {
    version<> v;
    REQUIRE(parse("1.2.3-rc.2", v));
    REQUIRE(v.without_build_metadata().to_string() == "1.2.3-rc.2");
  }

  SUBCASE("original version is not modified (bump is const)") {
    version<> v;
    REQUIRE(parse("1.2.3-alpha", v));
    (void)v.bump_major();
    REQUIRE(v.major() == 1);
    REQUIRE(v.prerelease_tag() == "alpha");
  }

  SUBCASE("bump from default version 0.1.0") {
    const version<> v;
    REQUIRE(v.bump_major().major() == 1);
    REQUIRE(v.bump_major().minor() == 0);
    REQUIRE(v.bump_minor().minor() == 2);
    REQUIRE(v.bump_patch().patch() == 1);
  }

  SUBCASE("chaining: bump_major then bump_minor") {
    version<> v;
    REQUIRE(parse("1.2.3", v));
    const auto chain = v.bump_major().bump_minor();
    REQUIRE(chain.major() == 2);
    REQUIRE(chain.minor() == 1);
    REQUIRE(chain.patch() == 0);
  }

  SUBCASE("chaining: bump_minor then bump_patch") {
    version<> v;
    REQUIRE(parse("1.2.3", v));
    const auto chain = v.bump_minor().bump_patch();
    REQUIRE(chain.major() == 1);
    REQUIRE(chain.minor() == 3);
    REQUIRE(chain.patch() == 1);
  }

  SUBCASE("uint8_t type parameter works with bump") {
    version<uint8_t> v;
    REQUIRE(parse("1.2.3", v));
    const auto bm = v.bump_major();
    REQUIRE(bm.major() == 2);
    REQUIRE(bm.minor() == 0);
    REQUIRE(bm.patch() == 0);
  }

  SUBCASE("overflow throws instead of wrapping in release builds") {
    const version<uint8_t> max_major{uint8_t{255}, uint8_t{0}, uint8_t{0}};
    const version<uint8_t> max_minor{uint8_t{1}, uint8_t{255}, uint8_t{0}};
    const version<uint8_t> max_patch{uint8_t{1}, uint8_t{2}, uint8_t{255}};

    CHECK_THROWS_AS((void)max_major.bump_major(), std::overflow_error);
    CHECK_THROWS_AS((void)max_minor.bump_minor(), std::overflow_error);
    CHECK_THROWS_AS((void)max_patch.bump_patch(), std::overflow_error);
  }

  SUBCASE("bump_major on 0.x.x") {
    version<> v;
    REQUIRE(parse("0.9.0", v));
    const auto b = v.bump_major();
    REQUIRE(b.major() == 1);
    REQUIRE(b.minor() == 0);
    REQUIRE(b.patch() == 0);
  }
}

TEST_CASE("library version") {
  CHECK(library_version.major() == SEMVER_VERSION_MAJOR);
  CHECK(library_version.minor() == SEMVER_VERSION_MINOR);
  CHECK(library_version.patch() == SEMVER_VERSION_PATCH);
}

TEST_CASE("free functions accept a braced version") {
  // The default component types of from_chars, satisfies, and inc keep these calls working.
  CHECK(inc({1, 2, 3}, version_change::patch) == version<>{1, 2, 4});
  CHECK(satisfies({1, 2, 3}, ">=1.0.0"));
  CHECK(satisfies<>(version<>{1, 2, 3}, "1.x"));
  version<> v;
  const char text[] = "1.2.3";
  CHECK(from_chars<>(text, text + 5, v));
}

} // namespace
