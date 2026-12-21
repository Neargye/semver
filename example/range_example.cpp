// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2020 - 2026 Daniil Goncharov <neargye@gmail.com>.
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
#include <iostream>
#include <string_view>
#include <system_error>
#include "semver.hpp"

int main() {
  std::cout << std::boolalpha;

  constexpr std::string_view raw_range = ">=1.2.9 <2.0.0";
  semver::range_set range;
  const auto [ptr, ec] = semver::parse(raw_range, range);
  if (ec == std::errc{}) {
    assert(ptr == (raw_range.data() + raw_range.size()));

    semver::version version;
    if (semver::parse("1.3.0", version)) {
      const auto result = range.contains(version);
      std::cout << result << '\n'; // true
    }
  }

  semver::range_set range2;
  if (semver::parse(">=1.0.0 <=2.0.0 || >=3.0.0", range2)) {
    semver::version version;
    if (semver::parse("3.5.0", version)) {
      const auto result = range2.contains(version);
      std::cout << result << '\n'; // true
    }
  }

  semver::range_set range3;
  if (semver::parse(">1.2.3-alpha.3", range3)) {
    semver::version version;
    if (semver::parse("1.2.3-alpha.7", version)) {
      const auto result = range3.contains(version);
      std::cout << result << '\n'; // true
    }

    if (semver::parse("3.4.5-alpha.9", version)) {
      auto result = range3.contains(version);
      std::cout << result << '\n'; // false

      result = range3.contains(version, semver::prerelease_policy::include);
      std::cout << result << '\n'; // true
    }
  }

  // Check text from a configuration file without keeping the range.
  std::cout << semver::valid_range(">=1.2 <2 || ^3.1") << '\n'; // true
  std::cout << semver::valid_range(">=1.2 ||") << '\n'; // false

  // Hyphen and caret ranges, written back as expanded comparators.
  if (const auto range4 = semver::try_parse_range("1.2 - 2 || ^3.1")) {
    std::cout << range4->to_string() << '\n'; // >=1.2 <3.0.0-0 || >=3.1 <4.0.0-0
    std::cout << semver::satisfies(semver::version<>{2, 9, 0}, "1.2 - 2") << '\n'; // true
  }

  return 0;
}
