// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <semver.hpp>

// Keep this static_assert the first constant evaluation: an earlier one can hide Clang first-use defects.
#if SEMVER_HAS_CONSTEVAL_LITERAL
using namespace semver::literals;

static_assert([] { return "1.2.3-rc.1+build"_semver.prerelease_tag() == "rc.1"; }());
static_assert([] { return "1.2.3-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"_semver.patch() == 3; }());
static_assert([] { return semver::literals::operator""_semver("1.2.3", 5).major() == 1; }());
#endif
