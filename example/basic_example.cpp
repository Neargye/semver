// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2018 - 2026 Daniil Goncharov <neargye@gmail.com>.
// Copyright (c) 2020 - 2025 Alexander Gorbunov <naratzul@gmail.com>.
//
// Permission is hereby  granted, free of charge, to any  person obtaining a copy
// of this software and associated  documentation files (the "Software"), to deal
// in the Software  without restriction, including without  limitation the rights
// to  use, copy,  modify, merge,  publish, distribute,  sublicense, and/or  sell
// copies  of  the Software,  and  to  permit persons  to  whom  the Software  is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE  IS PROVIDED "AS  IS", WITHOUT WARRANTY  OF ANY KIND,  EXPRESS OR
// IMPLIED,  INCLUDING BUT  NOT  LIMITED TO  THE  WARRANTIES OF  MERCHANTABILITY,
// FITNESS FOR  A PARTICULAR PURPOSE AND  NONINFRINGEMENT. IN NO EVENT  SHALL THE
// AUTHORS  OR COPYRIGHT  HOLDERS  BE  LIABLE FOR  ANY  CLAIM,  DAMAGES OR  OTHER
// LIABILITY, WHETHER IN AN ACTION OF  CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE  OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include <cassert>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <system_error>
#include "semver.hpp"

int main() {
  constexpr std::string_view raw_version = "1.2.3";
  semver::version version;
  const auto [ptr, ec] = semver::parse(raw_version, version);
  if (ec == std::errc{}) {
    assert(ptr == (raw_version.data() + raw_version.size()));
    std::cout << version.major() << '\n'; // 1
    std::cout << version.minor() << '\n'; // 2
    std::cout << version.patch() << '\n'; // 3
  }

  semver::version version2;
  if (semver::parse("1.2.3-alpha0.1+build", version2)) {
    std::cout << version2.major() << '\n'; // 1
    std::cout << version2.minor() << '\n'; // 2
    std::cout << version2.patch() << '\n'; // 3
    std::cout << version2.prerelease_tag() << '\n'; // "alpha0.1"
    std::cout << version2.build_metadata() << '\n'; // "build"
  }

  assert(version > version2);
  assert(version2 < version);

  semver::version<std::uint64_t> version3;
  if (semver::parse("0.0.999999999999", version3)) {
    std::cout << version3.major() << '\n'; // 0
    std::cout << version3.minor() << '\n'; // 0
    std::cout << version3.patch() << '\n'; // 999999999999
  }

  const auto result = semver::valid("0.0.1-beta");
  std::cout << std::boolalpha << result << '\n'; // true

  // Git tags and user input: clean trims whitespace, "=", and "v", then parses strictly.
  if (const auto tag = semver::clean(" v1.4.0\n"))
    std::cout << *tag << '\n'; // 1.4.0

  // Partial or zero-padded versions.
  if (const auto loose = semver::coerce("01.7"))
    std::cout << *loose << '\n'; // 1.7.0

  // The next prerelease, or std::nullopt when the result would not be greater.
  const semver::version<> current{1, 2, 3, "rc.1"};
  if (const auto next = semver::inc(current, semver::version_change::prerelease, "rc"))
    std::cout << *next << '\n'; // 1.2.3-rc.2

  // Checked construction without exceptions.
  const auto small = semver::try_make<std::uint8_t>(1, 2, 300);
  std::cout << small.has_value() << '\n'; // false

  using namespace semver::literals;
  const auto literal = "2.0.0-beta"_semver;
  std::cout << literal.prerelease_tag() << '\n'; // "beta"
}
