// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <doctest.h>
#include <cstddef>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <vector>
#include <semver.hpp>

namespace {

// The numbered ECMAScript form of the regular expression from semver.org.
// Keep oracle inputs short: std::regex recursion depth grows with the input length.
const std::regex& semver_regex() {
  static const std::regex re{
      R"(^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*))"
      R"((?:-((?:0|[1-9]\d*|\d*[a-zA-Z-][0-9a-zA-Z-]*)(?:\.(?:0|[1-9]\d*|\d*[a-zA-Z-][0-9a-zA-Z-]*))*))?)"
      R"((?:\+([0-9a-zA-Z-]+(?:\.[0-9a-zA-Z-]+)*))?$)"};
  return re;
}

// Decimal digits without leading zeros, compared by length and then lexicographically.
template <typename Int>
bool fits(const std::string& digits) {
  const auto max = std::to_string((std::numeric_limits<Int>::max)());
  return digits.size() < max.size() || (digits.size() == max.size() && digits <= max);
}

struct expectation {
  bool syntax = false;
  bool fits = false;
};

// Matching dominates the run time, so the components of every matched input are cached across component types.
std::optional<std::array<std::string, 3>> match(const std::string& s) {
  static std::unordered_map<std::string, std::optional<std::array<std::string, 3>>> cache;
  if (const auto it = cache.find(s); it != cache.end())
    return it->second;

  std::smatch m;
  std::optional<std::array<std::string, 3>> components;
  if (std::regex_match(s, m, semver_regex()))
    components = std::array<std::string, 3>{m[1].str(), m[2].str(), m[3].str()};
  return cache.emplace(s, components).first->second;
}

template <typename I1, typename I2, typename I3>
expectation expect(const std::string& s) {
  const auto m = match(s);
  expectation e;
  e.syntax = m.has_value();
  e.fits = e.syntax && fits<I1>((*m)[0]) && fits<I2>((*m)[1]) && fits<I3>((*m)[2]);
  return e;
}

// Independent recognizer for diagnose(): written from the SemVer grammar and the documented positions, not from the scanner.
// Errors are reported in text order. A number is checked against its type when it ends.
template <typename I1, typename I2, typename I3>
semver::parse_diagnostic recognize(const std::string& s) {
  using semver::parse_error;
  if (s.size() > semver::max_input_length)
    return {0, parse_error::input_too_long};
  if (s.empty())
    return {0, parse_error::empty_input};

  const auto digit = [](char c) { return c >= '0' && c <= '9'; };
  const auto ident = [&](char c) { return digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-'; };
  const std::string maxima[3] = {std::to_string((std::numeric_limits<I1>::max)()), std::to_string((std::numeric_limits<I2>::max)()),
    std::to_string((std::numeric_limits<I3>::max)())};
  const std::string max64 = std::to_string((std::numeric_limits<std::uint64_t>::max)());
  const auto above = [](const std::string& digits, const std::string& max) {
    return digits.size() > max.size() || (digits.size() == max.size() && digits > max);
  };

  std::size_t i = 0;
  for (int component = 0; component < 3; ++component) {
    if (component > 0) {
      if (i == s.size())
        return {i, parse_error::unexpected_end};
      if (s[i] != '.')
        return {i, parse_error::invalid_character};
      ++i;
    }
    if (i == s.size())
      return {i, parse_error::unexpected_end};
    if (!digit(s[i]))
      return {i, parse_error::invalid_character};

    const auto start = i;
    while (i < s.size() && digit(s[i]))
      ++i;
    if (s[start] == '0' && i - start > 1)
      return {start + 1, parse_error::leading_zero};

    // Past uint64: the first digit that overflows. Past the type only: the last digit.
    const auto digits = s.substr(start, i - start);
    if (above(digits, max64))
      return {start + (above(digits.substr(0, 20), max64) ? 19 : 20), parse_error::overflow};
    if (above(digits, maxima[component]))
      return {i - 1, parse_error::overflow};
  }

  for (const char sign : {'-', '+'}) {
    if (i == s.size() || s[i] != sign)
      continue;
    do {
      const auto start = ++i;
      while (i < s.size() && ident(s[i]))
        ++i;
      if (i == start)
        return {i, parse_error::empty_identifier};
      const auto id = s.substr(start, i - start);
      if (sign == '-' && id.size() > 1 && id[0] == '0' && id.find_first_not_of("0123456789") == std::string::npos)
        return {start, parse_error::leading_zero};
    } while (i < s.size() && s[i] == '.');
  }

  if (i != s.size())
    return {i, parse_error::invalid_character};
  return {s.size(), parse_error::none};
}

template <typename I1, typename I2, typename I3>
bool unchanged(const semver::version<I1, I2, I3>& v) {
  return v.major() == 7 && v.minor() == 7 && v.patch() == 7 && v.prerelease_tag() == "sentinel" && v.build_metadata() == "keep";
}

// Checks parse, valid, try_parse, from_string and from_chars against the regex.
template <typename I1, typename I2, typename I3>
void check_against_oracle(const std::string& s) {
  using version = semver::version<I1, I2, I3>;
  INFO("input: \"", s, "\"");
  const auto e = expect<I1, I2, I3>(s);
  const bool ok = e.syntax && e.fits;

  // An exact-size heap copy without a terminator lets ASan catch reads past the end.
  const auto size = s.size();
  const auto buffer = std::make_unique<char[]>(size == 0 ? 1 : size);
  s.copy(buffer.get(), size);
  const auto first = buffer.get();
  const auto last = first + size;
  const auto input = std::string_view{first, size};

  version v{7, 7, 7, "sentinel", "keep"};
  const auto result = semver::parse(input, v);
  CHECK(static_cast<bool>(result) == ok);
  if (ok) {
    CHECK(result.ptr == last);
    CHECK(v.to_string() == s);
  } else {
    CHECK(unchanged(v));
    CHECK(result.ptr >= first);
    CHECK(result.ptr <= last);
    // With several defects in one input, the parser may report whichever it reaches first.
    if (e.syntax)
      CHECK(result.ec == std::errc::result_out_of_range);
    else
      CHECK((result.ec == std::errc::invalid_argument || result.ec == std::errc::result_out_of_range));
  }

  // diagnose agrees with the independent recognizer, whose acceptance agrees with the regex, and with parse.
  const auto expected = recognize<I1, I2, I3>(s);
  const auto diagnostic = semver::diagnose<I1, I2, I3>(input);
  CHECK((expected.reason == semver::parse_error::none) == ok);
  CHECK(diagnostic.reason == expected.reason);
  CHECK(diagnostic.position == expected.position);
  CHECK(static_cast<bool>(diagnostic) == ok);
  CHECK(diagnostic.code() == result.ec);
  if (!ok)
    CHECK(first + diagnostic.position == result.ptr);

  CHECK(semver::valid<I1, I2, I3>(input) == ok);
  CHECK(semver::try_parse<I1, I2, I3>(input).has_value() == ok);
  if (ok) {
    CHECK(semver::from_string<I1, I2, I3>(input).to_string() == s);
  } else {
    const auto from_string = [input] { return semver::from_string<I1, I2, I3>(input); };
    CHECK_THROWS_AS((void)from_string(), std::system_error);
  }

  // from_chars stops at the longest syntactic prefix and fails if its components do not fit.
  std::size_t prefix = 0;
  bool has_prefix = false;
  for (std::size_t n = size + 1; n-- > 0;) {
    if (expect<I1, I2, I3>(s.substr(0, n)).syntax) {
      prefix = n;
      has_prefix = true;
      break;
    }
  }

  version w{7, 7, 7, "sentinel", "keep"};
  const auto prefix_result = semver::from_chars(first, last, w);
  if (!has_prefix) {
    CHECK_FALSE(prefix_result);
    CHECK(prefix_result.ec == std::errc::invalid_argument);
    CHECK(prefix_result.ptr == first);
    CHECK(unchanged(w));
  } else if (expect<I1, I2, I3>(s.substr(0, prefix)).fits) {
    CHECK(prefix_result);
    CHECK(prefix_result.ptr == first + prefix);
    CHECK(w.to_string() == s.substr(0, prefix));
  } else {
    CHECK_FALSE(prefix_result);
    CHECK(prefix_result.ec == std::errc::result_out_of_range);
    CHECK(prefix_result.ptr == first + prefix);
    CHECK(unchanged(w));
  }
}

const std::vector<std::string> cores = {
    "", "0.0.0", "1.2.3", "10.20.30", "01.2.3", "1.02.3", "1.2.03", "1.2", "1", "1.2.3.4", "v1.2.3", "=1.2.3", " 1.2.3",
    "255.65535.0", "256.0.0", "0.65536.0", "4294967295.4294967295.4294967295", "4294967296.0.0", "0.0.4294967296",
    "18446744073709551615.0.0", "18446744073709551616.0.0",
};

// Suffixes of length <= 4 over these characters reach every grammar state after a core.
constexpr std::string_view alphabet = "01a-.+";

template <typename I1, typename I2, typename I3>
void enumerate() {
  std::string suffix;
  const auto visit = [&](const auto& self, std::size_t depth) -> void {
    for (const auto& core : cores)
      check_against_oracle<I1, I2, I3>(core + suffix);
    if (depth == 4)
      return;
    for (const char c : alphabet) {
      suffix.push_back(c);
      self(self, depth + 1);
      suffix.pop_back();
    }
  };
  visit(visit, 0);
}

} // namespace

TEST_CASE("parsing agrees with the semver.org regular expression") {
  enumerate<std::uint32_t, std::uint32_t, std::uint32_t>();
}

TEST_CASE("parsing agrees with the regular expression for mixed component types") {
  enumerate<std::uint8_t, std::uint16_t, std::uint64_t>();
}

TEST_CASE("long inputs follow the grammar and the input limit") {
  // Inputs are valid or invalid by construction, since std::regex cannot handle long inputs portably.
  std::uint32_t state = 12345;
  const auto next = [&state] {
    state = state * 1664525U + 1013904223U;
    return state >> 8;
  };
  constexpr std::string_view id_chars = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-";

  for (int i = 0; i < 400; ++i) {
    std::string s = "1.2.3-x";
    const auto target = std::size_t{1} + next() % (semver::max_input_length + 64);
    while (s.size() < target) {
      s.push_back(next() % 8 == 0 && s.back() != '.' ? '.' : id_chars[next() % id_chars.size()]);
    }
    if (s.back() == '.')
      s.back() = 'x';
    if (s.size() < 7)
      continue;
    INFO("length: ", s.size());

    // The construction avoids numeric identifiers with leading zeros only when they start with a letter.
    bool grammar_ok = true;
    std::size_t start = 6;
    for (std::size_t pos = 6; pos <= s.size(); ++pos) {
      if (pos == s.size() || s[pos] == '.') {
        const auto id = std::string_view{s}.substr(start, pos - start);
        const bool numeric = id.find_first_not_of("0123456789") == std::string_view::npos;
        if (id.empty() || (numeric && id.size() > 1 && id[0] == '0'))
          grammar_ok = false;
        start = pos + 1;
      }
    }

    semver::version<> v{7, 7, 7, "sentinel", "keep"};
    const auto result = semver::parse(s, v);
    const auto expected = recognize<std::uint32_t, std::uint32_t, std::uint32_t>(s);
    const auto diagnostic = semver::diagnose(s);
    CHECK(diagnostic.reason == expected.reason);
    CHECK(diagnostic.position == expected.position);
    if (s.size() > semver::max_input_length) {
      CHECK(result.ec == std::errc::value_too_large);
      CHECK(result.ptr == s.data());
      CHECK(unchanged(v));
    } else {
      CHECK(static_cast<bool>(result) == grammar_ok);
      if (grammar_ok)
        CHECK(v.prerelease_tag() == std::string_view{s}.substr(6));
    }

    auto broken = s;
    broken[6 + next() % (broken.size() - 6)] = '_';
    CHECK_FALSE(semver::valid(broken));
  }
}

TEST_CASE("text APIs read only the supplied characters") {
  // Exact-size heap copies without a terminator; ASan reports any read past the end.
  const auto with_exact_buffer = [](std::string_view text, const auto& check) {
    const auto buffer = std::make_unique<char[]>(text.empty() ? 1 : text.size());
    text.copy(buffer.get(), text.size());
    check(std::string_view{buffer.get(), text.size()});
  };

  const std::vector<std::string_view> versions = {"", "1", "1.", "1.2.", "1.2.3", "1.2.3-", "1.2.3-a.", "1.2.3+", "1.2.3+b.", "1.2.3-rc.1+b.5", "v1.2", " =v1.2.3 "};
  for (const auto text : versions) {
    INFO("version: \"", std::string{text}, "\"");
    with_exact_buffer(text, [](std::string_view s) {
      semver::version<> v;
      (void)semver::parse(s, v);
      (void)semver::from_chars(s.data(), s.data() + s.size(), v);
      (void)semver::valid(s);
      (void)semver::try_parse(s);
      (void)semver::clean(s);
      (void)semver::coerce(s);
      try {
        (void)semver::from_string(s);
      } catch (const std::system_error&) {
      }
    });
  }

  const std::vector<std::string_view> ranges = {"", ">", ">=", "1.x", "^1.2", "~1", "<2.0.0-", "1.2.3 ||", ">=1.0.0 <2", "!=1.2.3", "*"};
  for (const auto text : ranges) {
    INFO("range: \"", std::string{text}, "\"");
    with_exact_buffer(text, [](std::string_view s) {
      semver::range_set<> rs;
      (void)semver::parse(s, rs);
      (void)semver::try_parse_range(s);
      (void)semver::satisfies(semver::version<>{1, 2, 3}, s);
      (void)semver::satisfies(semver::version<>{1, 2, 3, "rc.1"}, s, semver::prerelease_policy::include);
    });
  }
}
