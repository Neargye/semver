// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.

#include <semver.hpp>

// Each case must fail to compile with the static_assert text registered in CMakeLists.txt.
#if SEMVER_COMPILE_FAIL_CASE == 1
semver::version<bool> v;
#elif SEMVER_COMPILE_FAIL_CASE == 2
semver::version<int> v;
#elif SEMVER_COMPILE_FAIL_CASE == 3
semver::version<const unsigned> v;
#elif SEMVER_COMPILE_FAIL_CASE == 4
semver::version<std::uint32_t, signed char> v;
#elif SEMVER_COMPILE_FAIL_CASE == 5
semver::version<std::uint32_t, std::uint32_t, double> v;
#elif SEMVER_COMPILE_FAIL_CASE == 6
const bool v = semver::valid<int>("1.2.3");
#elif SEMVER_COMPILE_FAIL_CASE == 7
const auto v = semver::diagnose<bool>("1.2.3");
#elif SEMVER_COMPILE_FAIL_CASE == 8
const auto v = semver::diagnose_range<std::uint32_t, int>("1.x");
#elif SEMVER_COMPILE_FAIL_CASE == 9
const bool v = semver::valid_range<int>("1.x");
#else
#  error "unknown SEMVER_COMPILE_FAIL_CASE"
#endif

int main() {}
