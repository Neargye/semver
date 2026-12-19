// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

// An unparenthesized expression must limit the whole input, not change the precedence of the checks.
#define SEMVER_MAX_INPUT_LENGTH 1 ? 16 : 8
// Qt and X11/X.h define these names, often before other headers.
#define emit
#define signals public
#define slots
#define Above 0
#define Below 1
#define None 0L
// <sys/reg.h> of glibc.
#define SS 20
#define DS 23
#include <semver.hpp>

#if defined(SEMVER_CONSTEXPR_CORE) || defined(SEMVER_CONSTEXPR_OPTIONAL) || defined(SEMVER_CONSTEXPR_RANGES) || defined(SEMVER_THREE_WAY_COMPARISON) || defined(SEMVER_DETAIL_RAISE) || defined(SEMVER_DETAIL_THROW) || defined(SEMVER_DETAIL_CONSTEXPR_MSVC2019)
#  error "semver internal implementation macro leaked from the public header."
#endif

#if !defined(SEMVER_HAS_CONSTEXPR_CORE) || !defined(SEMVER_HAS_CONSTEXPR_OPTIONAL) || !defined(SEMVER_HAS_CONSTEXPR_RANGES) || !defined(SEMVER_HAS_CONSTEXPR) || !defined(SEMVER_HAS_CONSTEVAL_LITERAL)
#  error "semver public feature flag is missing."
#endif

#if defined(SEMVER_TEST_VERSION_MAJOR)
static_assert(SEMVER_VERSION_MAJOR == SEMVER_TEST_VERSION_MAJOR && SEMVER_VERSION_MINOR == SEMVER_TEST_VERSION_MINOR && SEMVER_VERSION_PATCH == SEMVER_TEST_VERSION_PATCH,
              "semver.hpp version must match the CMake project version.");
#endif

#if defined(SEMVER_TEST_EXPECT_CONSTEXPR_CORE)
static_assert(SEMVER_HAS_CONSTEXPR_CORE == SEMVER_TEST_EXPECT_CONSTEXPR_CORE, "unexpected constexpr core support");
#endif
#if defined(SEMVER_TEST_EXPECT_CONSTEXPR_OPTIONAL)
static_assert(SEMVER_HAS_CONSTEXPR_OPTIONAL == SEMVER_TEST_EXPECT_CONSTEXPR_OPTIONAL, "unexpected constexpr optional support");
#endif
#if defined(SEMVER_TEST_EXPECT_CONSTEXPR_RANGES)
static_assert(SEMVER_HAS_CONSTEXPR_RANGES == SEMVER_TEST_EXPECT_CONSTEXPR_RANGES, "unexpected constexpr ranges support");
#endif
#if defined(SEMVER_TEST_EXPECT_CONSTEVAL_LITERAL)
static_assert(SEMVER_HAS_CONSTEVAL_LITERAL == SEMVER_TEST_EXPECT_CONSTEVAL_LITERAL, "unexpected consteval literal support");
#endif

static_assert(SEMVER_HAS_CONSTEXPR == SEMVER_HAS_CONSTEXPR_RANGES);
static_assert(SEMVER_HAS_CONSTEXPR_CORE || !SEMVER_HAS_CONSTEXPR_OPTIONAL);
static_assert(SEMVER_HAS_CONSTEXPR_OPTIONAL || !SEMVER_HAS_CONSTEXPR_RANGES);
static_assert(SEMVER_HAS_CONSTEXPR_CORE || !SEMVER_HAS_CONSTEVAL_LITERAL);

static_assert(semver::max_input_length == 16);

// Both stream operators must compile with semver.hpp as the only include.
template std::ostream& semver::operator<<(std::ostream&, const semver::version<>&);
template std::ostream& semver::operator<<(std::ostream&, const semver::range_set<>&);

int main() {
  semver::version<> v;
  const bool parsed = semver::parse("1.2.3", v) && v.major() == 1;
  const bool limited = semver::valid("1.2.3-aaaaaaaaaa") && !semver::valid("1.2.3-aaaaaaaaaaa") &&
                       semver::satisfies(v, "      >=1.0.0 <2") && !semver::satisfies(v, "       >=1.0.0 <2");
  return parsed && limited ? 0 : 1;
}
