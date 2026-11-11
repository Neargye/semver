// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <semver.hpp>

// Each file in this directory is its own translation unit: the static_assert below must stay the first
// constant evaluation, because an earlier instantiation can hide first-use defects (Clang).
#if SEMVER_HAS_CONSTEVAL_LITERAL
using namespace semver::literals;

static_assert([] { return "1.2.3-rc.1+build"_semver.prerelease_tag() == "rc.1"; }());
static_assert([] { return "1.2.3-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"_semver.patch() == 3; }());
// MSVC 2019 in C++20 mode rejects any explicit literal operator call inside a lambda (C3678, then an internal error).
#  if !defined(_MSC_VER) || _MSC_VER >= 1930 || defined(__clang__)
static_assert([] { return semver::literals::operator""_semver("1.2.3", 5).major() == 1; }());
#  endif
#endif
