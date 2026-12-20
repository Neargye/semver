// Licensed under the MIT License <http://opensource.org/licenses/MIT>.
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Daniil Goncharov <neargye@gmail.com>.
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

#include <cstddef>
#include <iostream>
#include <string_view>
#include <system_error>
#include <semver.hpp>

namespace {
void print_error(std::string_view input, semver::from_chars_result result) {
  // Empty string_view may have a null data pointer; do not subtract null pointers.
  const auto offset = input.data() && result.ptr ? static_cast<std::size_t>(result.ptr - input.data()) : 0;
  std::cerr << '"' << input << "\": " << std::make_error_code(result.ec).message() << " at byte " << offset << '\n';
}

void print_diagnostic(std::string_view input, semver::parse_diagnostic diagnostic) {
  std::cerr << '"' << input << "\": " << diagnostic.message() << " at byte " << diagnostic.position;
  if (!diagnostic.hint_message().empty())
    std::cerr << " (" << diagnostic.hint_message() << ')';
  std::cerr << '\n';
}
} // namespace

int main() {
  semver::version<> version;
  constexpr std::string_view invalid_version = "1.2.x";
  const auto version_result = semver::parse(invalid_version, version);
  if (version_result)
    return 1;
  // std::errc::invalid_argument at byte 4. The message text depends on the standard library.
  print_error(invalid_version, version_result);

  semver::range_set<> range;
  constexpr std::string_view invalid_range = ">=1.0.0 ||";
  const auto invalid_result = semver::parse(invalid_range, range);
  if (invalid_result)
    return 1;
  print_error(invalid_range, invalid_result);

  // diagnose and diagnose_range report the same position with a specific reason and, when one helps, a hint.
  print_diagnostic(invalid_version, semver::diagnose(invalid_version)); // invalid character, byte 4 (try semver::coerce)
  print_diagnostic(invalid_range, semver::diagnose_range(invalid_range)); // unexpected end of input, byte 10
  print_diagnostic("v1.2.3", semver::diagnose("v1.2.3")); // invalid character, byte 0 (semver::clean accepts it)

  // from_string puts the input and the same diagnostic into its exception.
  try {
    (void)semver::from_string("01.2.3");
  } catch (const std::system_error& e) {
    std::cerr << e.what() << '\n'; // semver: invalid version "01.2.3" at 1: leading zero ... (try semver::coerce): ...
  }

  // Parse once: invalid syntax differs from no match, and satisfies would reparse for every version.
  constexpr std::string_view range_text = ">=1.0.0 <2.0.0";
  if (const auto result = semver::parse(range_text, range); !result) {
    print_error(range_text, result);
    return 1;
  }
  for (const auto text : {"1.5.0", "2.0.0", "1.5.0-alpha"}) {
    if (const auto result = semver::parse(text, version); !result) {
      print_error(text, result);
      return 1;
    }
    std::cout << text << (range.contains(version) ? " matches\n" : " does not match\n");
  }
}
