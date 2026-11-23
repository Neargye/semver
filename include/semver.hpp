//          _____                            _   _
//         / ____|                          | | (_)
//        | (___   ___ _ __ ___   __ _ _ __ | |_ _  ___
//         \___ \ / _ \ '_ ` _ \ / _` | '_ \| __| |/ __|
//         ____) |  __/ | | | | | (_| | | | | |_| | (__
//        |_____/ \___|_| |_| |_|\__,_|_| |_|\__|_|\___|
// __      __           _             _                _____
// \ \    / /          (_)           (_)              / ____|_     _
//  \ \  / /__ _ __ ___ _  ___  _ __  _ _ __   __ _  | |   _| |_ _| |_
//   \ \/ / _ \ '__/ __| |/ _ \| '_ \| | '_ \ / _` | | |  |_   _|_   _|
//    \  /  __/ |  \__ \ | (_) | | | | | | | | (_| | | |____|_|   |_|
//     \/ \___|_|  |___/_|\___/|_| |_|_|_| |_|\__, |  \_____|
// https://github.com/Neargye/semver           __/ |
// version 1.0.1                              |___/
//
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

#ifndef NEARGYE_SEMANTIC_VERSIONING_HPP
#define NEARGYE_SEMANTIC_VERSIONING_HPP

#define SEMVER_VERSION_MAJOR 1
#define SEMVER_VERSION_MINOR 0
#define SEMVER_VERSION_PATCH 1

#if defined(SEMVER_CONFIG_FILE)
#  include SEMVER_CONFIG_FILE
#endif

#ifndef SEMVER_MAX_INPUT_LENGTH
#  define SEMVER_MAX_INPUT_LENGTH 512
#endif

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <ostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#if __has_include(<version>)
#  include <version>
#endif

#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L
#  include <format>
#endif

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wstringop-overflow"
#endif

// Clang with libstdc++ 9 or older supports operator<=> but has no <compare>.
#if defined(__cpp_impl_three_way_comparison) && __cpp_impl_three_way_comparison >= 201907L && __has_include(<compare>)
#  include <compare>
#  define SEMVER_THREE_WAY_COMPARISON 1
#else
#  define SEMVER_THREE_WAY_COMPARISON 0
#endif

// Clang requires libstdc++ 13+ for constexpr string.
#if defined(__cpp_lib_constexpr_string) && __cpp_lib_constexpr_string >= 201907L && !(defined(__clang__) && defined(__GLIBCXX__) && (!defined(_GLIBCXX_RELEASE) || _GLIBCXX_RELEASE < 13))
#  define SEMVER_HAS_CONSTEXPR_CORE 1
#  define SEMVER_CONSTEXPR_CORE constexpr
#else
#  define SEMVER_HAS_CONSTEXPR_CORE 0
#  define SEMVER_CONSTEXPR_CORE inline
#endif

// MSVC 2019 C++20 cannot constant-evaluate version assignment or range_comparator destruction in templates.
// Its flags are 0, but the keyword stays, as in 1.0.x: calls that need neither still evaluate.
#if SEMVER_HAS_CONSTEXPR_CORE && defined(_MSC_VER) && _MSC_VER < 1930 && !defined(__clang__) && defined(__cpp_lib_optional) && __cpp_lib_optional >= 202106L
#  define SEMVER_DETAIL_CONSTEXPR_MSVC2019 1
#else
#  define SEMVER_DETAIL_CONSTEXPR_MSVC2019 0
#endif

// clang-cl: MSVC STL overstates constexpr optional support.
#if SEMVER_HAS_CONSTEXPR_CORE && defined(__cpp_lib_optional) && __cpp_lib_optional >= 202106L && !(defined(__clang__) && defined(_MSVC_STL_VERSION)) && !(defined(_MSC_VER) && !defined(__clang__) && _MSC_VER < 1930)
#  define SEMVER_HAS_CONSTEXPR_OPTIONAL 1
#  define SEMVER_CONSTEXPR_OPTIONAL constexpr
#else
#  define SEMVER_HAS_CONSTEXPR_OPTIONAL 0
#  if SEMVER_DETAIL_CONSTEXPR_MSVC2019
#    define SEMVER_CONSTEXPR_OPTIONAL constexpr
#  else
#    define SEMVER_CONSTEXPR_OPTIONAL inline
#  endif
#endif

// libstdc++ < 14 debug mode advertises constexpr vector but cannot evaluate it.
#if SEMVER_HAS_CONSTEXPR_OPTIONAL && defined(__cpp_lib_constexpr_vector) && __cpp_lib_constexpr_vector >= 201907L && !(defined(__GLIBCXX__) && defined(_GLIBCXX_DEBUG) && (!defined(_GLIBCXX_RELEASE) || _GLIBCXX_RELEASE < 14))
#  define SEMVER_HAS_CONSTEXPR_RANGES 1
#  define SEMVER_CONSTEXPR_RANGES constexpr
#else
#  define SEMVER_HAS_CONSTEXPR_RANGES 0
// MSVC 2019 and libstdc++ debug mode keep the keyword, so constexpr callers still compile.
#  if (SEMVER_DETAIL_CONSTEXPR_MSVC2019 || (SEMVER_HAS_CONSTEXPR_OPTIONAL && defined(__GLIBCXX__) && defined(_GLIBCXX_DEBUG))) && defined(__cpp_lib_constexpr_vector) && __cpp_lib_constexpr_vector >= 201907L
#    define SEMVER_CONSTEXPR_RANGES constexpr
#  else
#    define SEMVER_CONSTEXPR_RANGES inline
#  endif
#endif

#define SEMVER_HAS_CONSTEXPR SEMVER_HAS_CONSTEXPR_RANGES

// The _semver literal always exists. The flag tells whether it works in constant evaluation.
#define SEMVER_HAS_CONSTEVAL_LITERAL SEMVER_HAS_CONSTEXPR_CORE

// SEMVER_THROW(msg) replaces throw. It expands in constexpr functions and must not return (the caller would go on
// with an invalid value): use one [[noreturn]] call. Without exceptions or with SEMVER_NOEXCEPTION: std::abort().
#if defined(SEMVER_THROW)
#  define SEMVER_DETAIL_RAISE(exception, msg) do { SEMVER_THROW(msg); } while (false)
#elif (defined(__cpp_exceptions) || defined(_CPPUNWIND)) && !defined(SEMVER_NOEXCEPTION)
#  define SEMVER_DETAIL_RAISE(exception, msg) throw exception
#else
#  define SEMVER_DETAIL_RAISE(exception, msg) std::abort()
#endif
#define SEMVER_DETAIL_THROW(type, msg) SEMVER_DETAIL_RAISE(type{msg}, msg)

// Avoid system major/minor macros.
#ifdef major
#  undef major
#endif
#ifdef minor
#  undef minor
#endif

namespace semver {

  static_assert((SEMVER_MAX_INPUT_LENGTH) > 0, "semver: SEMVER_MAX_INPUT_LENGTH must be a positive integer");
  // Braces reject values beyond size_t. Later checks use this constant, so an unparenthesized macro is safe.
  inline constexpr std::size_t max_input_length{SEMVER_MAX_INPUT_LENGTH};

  // Why a version or range text is invalid (diagnose, diagnose_range).
  enum class parse_error : std::uint8_t {
    none,                // the text is valid
    empty_input,         // empty text, or a range of whitespace only
    input_too_long,      // longer than max_input_length
    unexpected_end,      // the text ends where a component or term is required
    invalid_character,   // a character that cannot appear at this position
    leading_zero,        // a numeric component or numeric prerelease identifier with a leading zero
    empty_identifier,    // an empty prerelease or build identifier
    overflow,            // a number or range bound does not fit the component type
    missing_whitespace,  // two range terms without whitespace between them
    unsupported_term,    // != with a partial or wildcard version
    // A hyphen range with a non-= operator on an end (>=1 - 2) or another term in its branch (1 2 - 3, 1 - 2 - 3).
    invalid_hyphen_range
  };

  // What may help with an invalid text.
  enum class parse_hint : std::uint8_t {
    none,
    use_clean,        // semver::clean accepts the version (a v or = prefix, surrounding whitespace)
    use_coerce,       // coerce reads the version core and the error is not past it (1.2, 01.2.3, 1.2.3.4)
    wider_type,       // the text is valid with std::uint64_t components
    input_limit       // the text is longer than SEMVER_MAX_INPUT_LENGTH
  };

  // Byte offset, reason, and hint of the first parse error.
  struct parse_diagnostic {
    std::size_t position = 0; // past the text when valid
    parse_error reason = parse_error::none;
    parse_hint hint = parse_hint::none;

    // True when the text is valid (unlike std::error_code, like a successful parse).
    [[nodiscard]] explicit constexpr operator bool() const noexcept { return reason == parse_error::none; }

    // The std::errc that parse() reports for this text.
    [[nodiscard]] constexpr std::errc code() const noexcept {
      switch (reason) {
      case parse_error::none:
        return std::errc{};
      case parse_error::input_too_long:
        return std::errc::value_too_large;
      case parse_error::overflow:
        return std::errc::result_out_of_range;
      default:
        return std::errc::invalid_argument;
      }
    }

    [[nodiscard]] constexpr std::string_view message() const noexcept {
      switch (reason) {
      case parse_error::none:
        return "valid";
      case parse_error::empty_input:
        return "empty input";
      case parse_error::input_too_long:
        return "input longer than max_input_length";
      case parse_error::unexpected_end:
        return "unexpected end of input";
      case parse_error::invalid_character:
        return "invalid character";
      case parse_error::leading_zero:
        return "leading zero in a numeric component or identifier";
      case parse_error::empty_identifier:
        return "empty prerelease or build identifier";
      case parse_error::overflow:
        return "number or range bound does not fit the component type";
      case parse_error::missing_whitespace:
        return "range terms must be separated by whitespace";
      case parse_error::unsupported_term:
        return "!= needs a complete version";
      case parse_error::invalid_hyphen_range:
        return "a hyphen range needs two versions, each optionally after =, and forms a whole || branch";
      default:
        return "unknown error";
      }
    }

    // A short suggestion, empty when there is none.
    [[nodiscard]] constexpr std::string_view hint_message() const noexcept {
      switch (hint) {
      case parse_hint::use_clean:
        return "semver::clean accepts it";
      case parse_hint::use_coerce:
        return "try semver::coerce";
      case parse_hint::wider_type:
        return "use a wider component type";
      case parse_hint::input_limit:
        return "the limit is SEMVER_MAX_INPUT_LENGTH";
      default:
        return {};
      }
    }
  };

  namespace detail {

    // Exception text: what, escaped input (64 bytes at most), position, reason, and hint (none for a literal).
    SEMVER_CONSTEXPR_CORE std::string error_text(std::string_view what, std::string_view input, const parse_diagnostic& d) {
      constexpr std::size_t max_shown = 64;
      constexpr std::string_view hex = "0123456789abcdef";
      std::string text;
      text.assign(what);
      text += " \"";
      for (std::size_t i = 0; i < input.size() && i < max_shown; ++i) {
        const auto c = static_cast<unsigned char>(input[i]);
        if (c == '"' || c == '\\') {
          text += '\\';
          text += input[i];
        } else if (c >= 0x20 && c < 0x7f) {
          text += input[i];
        } else {
          text += "\\x";
          text += hex[static_cast<std::size_t>(c) >> 4];
          text += hex[static_cast<std::size_t>(c) & 0xf];
        }
      }
      text += input.size() > max_shown ? "\"... at " : "\" at ";
      char digits[20]{};
      std::size_t first = sizeof(digits);
      auto position = d.position;
      do {
        digits[--first] = static_cast<char>('0' + position % 10);
        position /= 10;
      } while (position != 0 && first != 0);
      text.append(digits + first, sizeof(digits) - first);
      text += ": ";
      text += d.message();
      if (const auto hint = d.hint_message(); !hint.empty()) {
        text += " (";
        text += hint;
        text += ')';
      }
      return text;
    }

    constexpr bool is_digit(char c) noexcept {
      return c >= '0' && c <= '9';
    }

    constexpr bool is_letter(char c) noexcept {
      return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    }

    constexpr bool is_identifier_char(char c) noexcept {
      return is_digit(c) || is_letter(c) || c == '-';
    }

    constexpr bool is_numeric_identifier(std::string_view id) noexcept {
      if (id.empty())
        return false;

      for (char c : id) {
        if (!is_digit(c))
          return false;
      }
      return true;
    }

    template <typename Int>
    constexpr std::size_t length(Int n) noexcept {
      std::size_t digits = 0;
      do { ++digits; n /= 10; } while (n != 0);
      return digits;
    }

    template <typename OutputIt, typename Int>
    constexpr void uint_write_backward(OutputIt dest, Int n) noexcept {
      do {
        *(--dest) = static_cast<char>('0' + (n % 10));
        n /= 10;
      } while (n != 0);
    }

    template <typename I1, typename I2, typename I3>
    constexpr std::size_t serialized_length(I1 major, I2 minor, I3 patch, std::string_view prerelease, std::string_view build) noexcept {
      return length(major) + length(minor) + length(patch) + 2 + (prerelease.empty() ? 0 : prerelease.size() + 1) + (build.empty() ? 0 : build.size() + 1);
    }

    // Version grammar shared by parse, from_chars, valid, and tag validation. Positions are offsets into the text.
    inline constexpr std::size_t npos = std::string_view::npos;

    struct text_span {
      std::size_t first = 0;
      std::size_t last = 0;
    };

    constexpr std::string_view slice(std::string_view text, text_span s) noexcept {
      return text.substr(s.first, s.last - s.first);
    }

    struct number_scan {
      std::size_t end = 0;         // position after the digits, the start position when there is none
      std::uint64_t value = 0;
      std::size_t overflow = npos; // first digit that does not fit std::uint64_t
    };

    // A numeric component: 0 alone, or digits without a leading zero.
    constexpr number_scan scan_number(std::string_view text, std::size_t pos) noexcept {
      number_scan result{pos, 0, npos};
      if (pos >= text.size() || !is_digit(text[pos]))
        return result;

      if (text[pos] == '0') {
        result.end = pos + 1;
        return result;
      }

      for (; pos < text.size() && is_digit(text[pos]); ++pos) {
        const auto d = static_cast<std::uint8_t>(text[pos] - '0');
        if (result.value > ((std::numeric_limits<std::uint64_t>::max)() - d) / 10) {
          result.overflow = pos;
          break;
        }
        result.value = result.value * 10 + d;
      }
      while (pos < text.size() && is_digit(text[pos]))
        ++pos;
      result.end = pos;
      return result;
    }

    struct tag_scan {
      std::size_t valid_end = 0; // end of the longest valid prefix of the tag
      std::size_t error = npos;  // first invalid identifier, npos if the tag ends at valid_end
      parse_error reason = parse_error::none;
    };

    // Dot-separated identifiers starting at pos.
    constexpr tag_scan scan_tag(std::string_view text, std::size_t pos, bool reject_numeric_leading_zero) noexcept {
      tag_scan result{pos, npos};
      for (;;) {
        const auto start = pos;
        while (pos < text.size() && is_identifier_char(text[pos]))
          ++pos;
        if (pos == start) {
          result.error = start; // empty identifier (leading/trailing/double dot)
          result.reason = parse_error::empty_identifier;
          return result;
        }

        if (reject_numeric_leading_zero && pos - start > 1 && text[start] == '0' && is_numeric_identifier(text.substr(start, pos - start))) {
          result.valid_end = start + 1; // Only the leading zero is a valid prefix.
          result.error = start;
          result.reason = parse_error::leading_zero;
          return result;
        }

        result.valid_end = pos;
        if (pos >= text.size() || text[pos] != '.')
          return result;
        ++pos;
      }
    }

    constexpr bool validate_identifiers(std::string_view tag, bool reject_numeric_leading_zero) noexcept {
      if (tag.empty())
        return true;

      const auto scan = scan_tag(tag, 0, reject_numeric_leading_zero);
      return scan.error == npos && scan.valid_end == tag.size();
    }

    constexpr bool validate_prerelease_tag(std::string_view tag) noexcept {
      return validate_identifiers(tag, true);
    }

    // Unlike prerelease, leading zeros are allowed.
    constexpr bool validate_build_metadata(std::string_view tag) noexcept {
      return validate_identifiers(tag, false);
    }

    struct version_scan {
      number_scan core[3] = {};
      std::size_t components = 0; // complete numeric components, numeric range not checked
      text_span prerelease = {};  // valid part, without '-'
      text_span build = {};       // valid part, without '+'
      std::size_t prefix_end = 0; // longest valid version prefix, 0 if none
      std::size_t error = npos;   // first syntax error, npos if the version ends at prefix_end
      parse_error reason = parse_error::none;
    };

    // A digit can follow a number only after a single 0, which ends the number.
    constexpr parse_error unexpected_at(std::string_view text, std::size_t pos) noexcept {
      if (pos >= text.size())
        return parse_error::unexpected_end;
      return is_digit(text[pos]) ? parse_error::leading_zero : parse_error::invalid_character;
    }

    constexpr version_scan scan_version(std::string_view text) noexcept {
      version_scan result;
      std::size_t pos = 0;
      for (std::size_t i = 0; i < 3; ++i) {
        if (i > 0) {
          if (pos >= text.size() || text[pos] != '.') {
            result.error = pos; // also a digit after a leading zero
            result.reason = unexpected_at(text, pos);
            return result;
          }
          ++pos;
        }

        result.core[i] = scan_number(text, pos);
        if (result.core[i].end == pos) {
          result.error = pos;
          result.reason = unexpected_at(text, pos);
          return result;
        }
        result.components = i + 1;
        pos = result.core[i].end;
      }

      result.prefix_end = pos;
      if (pos < text.size() && text[pos] == '-') {
        const auto tag = scan_tag(text, pos + 1, true);
        if (tag.valid_end > pos + 1) {
          result.prerelease = text_span{pos + 1, tag.valid_end};
          result.prefix_end = tag.valid_end;
        }
        if (tag.error != npos) {
          result.error = tag.error;
          result.reason = tag.reason;
          return result;
        }
        pos = tag.valid_end;
      }

      if (pos < text.size() && text[pos] == '+') {
        const auto tag = scan_tag(text, pos + 1, false);
        if (tag.valid_end > pos + 1) {
          result.build = text_span{pos + 1, tag.valid_end};
          result.prefix_end = tag.valid_end;
        }
        result.error = tag.error;
        result.reason = tag.reason;
      }

      return result;
    }

    template<class T, class U>
    constexpr bool cmp_less(T t, U u) noexcept {
      if constexpr (std::is_signed_v<T> == std::is_signed_v<U>)
        return t < u;
      else if constexpr (std::is_signed_v<T>)
        return t < 0 || std::make_unsigned_t<T>(t) < u;
      else
        return u >= 0 && t < std::make_unsigned_t<U>(u);
    }

    template<class T, class U>
    constexpr int compare_numbers(T lhs, U rhs) noexcept {
      return cmp_less(lhs, rhs) ? -1 : cmp_less(rhs, lhs) ? 1 : 0;
    }

    template<typename R, typename T>
    constexpr bool number_in_range(T t) noexcept {
      return !cmp_less(t, (std::numeric_limits<R>::min)()) && !cmp_less((std::numeric_limits<R>::max)(), t);
    }

    template <typename R1, typename R2, typename R3, typename T1, typename T2, typename T3>
    constexpr bool version_components_in_range(T1 major, T2 minor, T3 patch) noexcept {
      return number_in_range<R1>(major) && number_in_range<R2>(minor) && number_in_range<R3>(patch);
    }

    // Returns npos, or the error position: the digit that overflows uint64, or the last digit of a value outside Int.
    template <typename Int>
    constexpr std::size_t convert_number(const number_scan& number, Int& out) noexcept {
      if (number.overflow != npos)
        return number.overflow;
      if (!number_in_range<Int>(number.value))
        return number.end - 1;

      out = static_cast<Int>(number.value);
      return npos;
    }

    template <typename T>
    inline constexpr bool is_component_source_v = std::is_integral_v<T> && !std::is_same_v<std::remove_cv_t<T>, bool>;

    template <typename... T>
    using enable_if_component_sources_t = std::enable_if_t<(is_component_source_v<T> && ...), int>;

    template <typename T>
    using deduced_component_t = std::make_unsigned_t<std::common_type_t<std::uint32_t, std::remove_cv_t<T>>>;

    template <typename T>
    inline constexpr bool is_component_type_v = is_component_source_v<T> && std::is_unsigned_v<T> && std::is_same_v<T, std::remove_cv_t<T>>;

    template <typename... T>
    inline constexpr bool are_component_types_v = (is_component_type_v<T> && ...);

    template <typename R, typename T>
    inline constexpr bool is_nothrow_component_cast_v = std::is_unsigned_v<std::remove_cv_t<T>> && std::numeric_limits<std::remove_cv_t<T>>::digits <= std::numeric_limits<std::remove_cv_t<R>>::digits;

    template <typename R1, typename R2, typename R3, typename T1, typename T2, typename T3>
    inline constexpr bool are_nothrow_component_casts_v = is_nothrow_component_cast_v<R1, T1> && is_nothrow_component_cast_v<R2, T2> && is_nothrow_component_cast_v<R3, T3>;

    // Index 0, 1, 2 names major, minor, patch in the exception.
    template <typename R, std::size_t Index, typename T>
    constexpr R component_cast(T value) noexcept(is_nothrow_component_cast_v<R, T>) {
      if constexpr (!is_nothrow_component_cast_v<R, T>) {
        if (!number_in_range<R>(value)) {
          if constexpr (Index == 0)
            SEMVER_DETAIL_THROW(std::out_of_range, "semver: major out of range");
          else if constexpr (Index == 1)
            SEMVER_DETAIL_THROW(std::out_of_range, "semver: minor out of range");
          else
            SEMVER_DETAIL_THROW(std::out_of_range, "semver: patch out of range");
        }
      }
      return static_cast<R>(value);
    }

    class version_parser;
  }

  template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
#if defined(__cpp_concepts) && __cpp_concepts >= 201907L
    requires detail::are_component_types_v<I1, I2, I3>
#endif
  class version {
    static_assert(detail::is_component_type_v<I1>, "semver: I1 must be an unsigned integral type");
    static_assert(detail::is_component_type_v<I2>, "semver: I2 must be an unsigned integral type");
    static_assert(detail::is_component_type_v<I3>, "semver: I3 must be an unsigned integral type");

    friend class detail::version_parser;

  public:
    version() noexcept = default; // default is 0.1.0, see semver.org FAQ §4

    template <typename T1, typename T2, typename T3, detail::enable_if_component_sources_t<T1, T2, T3> = 0>
    SEMVER_CONSTEXPR_CORE version(T1 major, T2 minor, T3 patch) noexcept(detail::are_nothrow_component_casts_v<I1, I2, I3, T1, T2, T3>) : major_(detail::component_cast<I1, 0>(major)), minor_(detail::component_cast<I2, 1>(minor)), patch_(detail::component_cast<I3, 2>(patch)) {}

    template <typename T1, typename T2, typename T3, detail::enable_if_component_sources_t<T1, T2, T3> = 0>
    SEMVER_CONSTEXPR_CORE version(T1 major, T2 minor, T3 patch, std::string_view prerelease, std::string_view build = {}) : version(major, minor, patch) {
      if (!detail::validate_prerelease_tag(prerelease))
        SEMVER_DETAIL_THROW(std::invalid_argument, "semver: invalid prerelease identifier");
      if (!detail::validate_build_metadata(build))
        SEMVER_DETAIL_THROW(std::invalid_argument, "semver: invalid build metadata");

      prerelease_tag_.assign(prerelease);
      build_metadata_.assign(build);
    }

    SEMVER_CONSTEXPR_CORE friend void swap(version& a, version& b) noexcept {
      using std::swap;
      swap(a.major_, b.major_);
      swap(a.minor_, b.minor_);
      swap(a.patch_, b.patch_);
      swap(a.prerelease_tag_, b.prerelease_tag_);
      swap(a.build_metadata_, b.build_metadata_);
    }

    [[nodiscard]] SEMVER_CONSTEXPR_CORE I1 major() const noexcept { return major_; }
    [[nodiscard]] SEMVER_CONSTEXPR_CORE I2 minor() const noexcept { return minor_; }
    [[nodiscard]] SEMVER_CONSTEXPR_CORE I3 patch() const noexcept { return patch_; }

    // Returns (major+1).0.0, clears qualifiers, and throws on overflow.
    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> bump_major() const {
      if (major_ == (std::numeric_limits<I1>::max)()) {
        SEMVER_DETAIL_THROW(std::overflow_error, "semver: bump_major overflow");
      }
      return version<I1, I2, I3>{static_cast<I1>(major_ + I1{1}), I2{}, I3{}};
    }
    // Returns major.(minor+1).0, clears qualifiers, and throws on overflow.
    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> bump_minor() const {
      if (minor_ == (std::numeric_limits<I2>::max)()) {
        SEMVER_DETAIL_THROW(std::overflow_error, "semver: bump_minor overflow");
      }
      return version<I1, I2, I3>{major_, static_cast<I2>(minor_ + I2{1}), I3{}};
    }
    // Returns major.minor.(patch+1), clears qualifiers, and throws on overflow.
    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> bump_patch() const {
      if (patch_ == (std::numeric_limits<I3>::max)()) {
        SEMVER_DETAIL_THROW(std::overflow_error, "semver: bump_patch overflow");
      }
      return version<I1, I2, I3>{major_, minor_, static_cast<I3>(patch_ + I3{1})};
    }

    // Removes the prerelease tag and keeps build metadata.
    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> without_prerelease() const {
      return version<I1, I2, I3>{major_, minor_, patch_, {}, build_metadata_};
    }

    // Removes build metadata and keeps the prerelease tag.
    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> without_build_metadata() const {
      return version<I1, I2, I3>{major_, minor_, patch_, prerelease_tag_};
    }

    // Prerelease identifiers (e.g. "alpha.1"). Empty if absent.
    [[nodiscard]] SEMVER_CONSTEXPR_CORE std::string_view prerelease_tag() const noexcept { return prerelease_tag_; }
    // Build metadata (e.g. "build.42"). Empty if absent. Ignored by comparison and hash (spec §10).
    [[nodiscard]] SEMVER_CONSTEXPR_CORE std::string_view build_metadata() const noexcept { return build_metadata_; }

    [[nodiscard]] SEMVER_CONSTEXPR_CORE bool is_prerelease()      const noexcept { return !prerelease_tag_.empty(); }
    [[nodiscard]] SEMVER_CONSTEXPR_CORE bool has_build_metadata() const noexcept { return !build_metadata_.empty(); }

    // Serializes to "MAJOR.MINOR.PATCH[-prerelease][+build]".
    [[nodiscard]] SEMVER_CONSTEXPR_CORE std::string to_string() const {
      std::string result;
      result.resize(detail::serialized_length(major_, minor_, patch_, prerelease_tag_, build_metadata_));
      (void)to_chars(result.data(), result.data() + result.size(), *this);
      return result;
    }

  private:
    I1 major_ = 0;
    I2 minor_ = 1;
    I3 patch_ = 0;
    std::string prerelease_tag_;
    std::string build_metadata_;
  };

  template <typename T1, typename T2, typename T3, detail::enable_if_component_sources_t<T1, T2, T3> = 0>
  version(T1, T2, T3) -> version<detail::deduced_component_t<T1>, detail::deduced_component_t<T2>, detail::deduced_component_t<T3>>;

  template <typename T1, typename T2, typename T3, detail::enable_if_component_sources_t<T1, T2, T3> = 0>
  version(T1, T2, T3, std::string_view) -> version<detail::deduced_component_t<T1>, detail::deduced_component_t<T2>, detail::deduced_component_t<T3>>;

  template <typename T1, typename T2, typename T3, detail::enable_if_component_sources_t<T1, T2, T3> = 0>
  version(T1, T2, T3, std::string_view, std::string_view) -> version<detail::deduced_component_t<T1>, detail::deduced_component_t<T2>, detail::deduced_component_t<T3>>;

  // Like the constructor, but nullopt instead of throwing. I1, I2, I3 are explicit, T1, T2, T3 are deduced.
  template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1, typename T1, typename T2, typename T3, detail::enable_if_component_sources_t<T1, T2, T3> = 0>
  [[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> try_make(T1 major, T2 minor, T3 patch, std::string_view prerelease = {}, std::string_view build = {}) {
    if (!detail::version_components_in_range<I1, I2, I3>(major, minor, patch) || !detail::validate_prerelease_tag(prerelease) || !detail::validate_build_metadata(build))
      return std::nullopt;

    return version<I1, I2, I3>{static_cast<I1>(major), static_cast<I2>(minor), static_cast<I3>(patch), prerelease, build};
  }

  // Follows std::from_chars conventions.
  struct from_chars_result {
    const char* ptr;
    std::errc ec;

    [[nodiscard]] explicit constexpr operator bool() const noexcept { return ec == std::errc{}; }
  };

  // Follows std::to_chars conventions.
  struct to_chars_result {
    char* ptr;
    std::errc ec;

    [[nodiscard]] explicit constexpr operator bool() const noexcept { return ec == std::errc{}; }
  };

  // Controls prerelease filtering in range matching.
  enum class prerelease_policy : std::uint8_t {
    exclude, // a prerelease matches only a comparator with a prerelease on the same M.m.p
    include  // disables the prerelease filter
  };

  // Controls where coerce() looks for a version.
  enum class coerce_mode : std::uint8_t {
    start, // at the start of the text, after whitespace and = or v prefixes
    search // at each number in the text, until one gives a version that fits the component types
  };

  // A version change: returned by diff() and accepted by inc().
  enum class version_change : std::uint8_t {
    none,
    major,
    minor,
    patch,
    premajor,    // major differs, newer version is a prerelease
    preminor,    // minor differs, newer version is a prerelease
    prepatch,    // patch differs, newer version is a prerelease
    prerelease   // same major.minor.patch, both are prereleases
  };

namespace detail {

constexpr from_chars_result success(const char* ptr) noexcept {
  return from_chars_result{ ptr, std::errc{} };
}

constexpr from_chars_result failure(const char* ptr, std::errc error_code = std::errc::invalid_argument) noexcept {
  return from_chars_result{ ptr, error_code };
}

constexpr to_chars_result success(char* ptr) noexcept {
  return to_chars_result{ ptr, std::errc{} };
}

constexpr to_chars_result failure(char* ptr, std::errc error_code = std::errc::value_too_large) noexcept {
  return to_chars_result{ ptr, error_code };
}

constexpr bool is_space(char c) noexcept {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

// ASCII whitespace, as in ranges.
constexpr void trim_leading_spaces(std::string_view& str) noexcept {
  while (!str.empty() && is_space(str.front()))
    str.remove_prefix(1);
}

constexpr void strip_version_prefixes(std::string_view& str) noexcept {
  trim_leading_spaces(str);
  if (!str.empty() && str.front() == '=') {
    str.remove_prefix(1);
    trim_leading_spaces(str);
  }
  if (!str.empty() && (str.front() == 'v' || str.front() == 'V')) {
    str.remove_prefix(1);
    trim_leading_spaces(str);
  }
}

constexpr int compare_lexicographically(std::string_view lhs, std::string_view rhs) noexcept {
  const auto result = lhs.compare(rhs);
  return result < 0 ? -1 : result > 0 ? 1 : 0;
}

constexpr int compare_numerically(std::string_view lhs, std::string_view rhs) noexcept {
  // Callers pass numbers without leading zeros.
  if (lhs.size() != rhs.size())
    return lhs.size() < rhs.size() ? -1 : 1;

  return compare_lexicographically(lhs, rhs);
}

enum class range_operator : std::uint8_t {
  less,
  less_or_equal,
  greater,
  greater_or_equal,
  equal,
  not_equal
};

class cursor {
public:
  explicit SEMVER_CONSTEXPR_CORE cursor(std::string_view text) noexcept : text_{text} {}

  [[nodiscard]] SEMVER_CONSTEXPR_CORE bool at_end() const noexcept { return current_ == text_.size(); }

  [[nodiscard]] SEMVER_CONSTEXPR_CORE bool has(std::size_t offset = 0) const noexcept {
    return offset < text_.size() - current_;
  }

  [[nodiscard]] SEMVER_CONSTEXPR_CORE char peek(std::size_t offset = 0) const noexcept {
    assert(has(offset) && "semver parser cursor read past end of input");
    return text_[current_ + offset];
  }

  [[nodiscard]] SEMVER_CONSTEXPR_CORE const char* ptr() const noexcept {
    return ptr_at(current_);
  }

  [[nodiscard]] SEMVER_CONSTEXPR_CORE const char* ptr_at(std::size_t position) const noexcept {
    assert(position <= text_.size() && "semver parser cursor position past end of input");
    return position == 0 ? text_.data() : text_.data() + position;
  }

  [[nodiscard]] SEMVER_CONSTEXPR_CORE std::size_t position() const noexcept { return current_; }

  [[nodiscard]] SEMVER_CONSTEXPR_CORE std::string_view rest() const noexcept { return text_.substr(current_); }

  SEMVER_CONSTEXPR_CORE void skip(std::size_t count) noexcept {
    assert(count <= text_.size() - current_ && "semver parser cursor skip past end of input");
    current_ += count;
  }

  SEMVER_CONSTEXPR_CORE bool consume(char c) noexcept {
    if (!has() || peek() != c)
      return false;

    ++current_;
    return true;
  }

  SEMVER_CONSTEXPR_CORE bool consume(std::string_view text) noexcept {
    if (text_.size() - current_ < text.size() || text_.substr(current_, text.size()) != text)
      return false;

    current_ += text.size();
    return true;
  }

private:
  std::string_view text_;
  std::size_t current_ = 0;
};

constexpr bool is_wildcard(char c) noexcept {
  return c == '*' || c == 'x' || c == 'X';
}

constexpr std::string_view next_identifier(std::string_view& tag) noexcept {
#if defined(__GNUC__) && !defined(__clang__) && __GNUC__ >= 12 && __GNUC__ < 16
  // GCC 12 to 15 cannot evaluate find on the tag of a temporary version in a constant expression.
  if (__builtin_is_constant_evaluated()) {
    std::size_t end = 0;
    while (end < tag.size() && tag[end] != '.')
      ++end;
    const auto id = tag.substr(0, end);
    tag.remove_prefix(end == tag.size() ? end : end + 1);
    return id;
  }
#endif
  const auto dot = tag.find('.');
  const auto id = tag.substr(0, dot);
  tag.remove_prefix(dot == std::string_view::npos ? tag.size() : dot + 1);
  return id;
}

SEMVER_CONSTEXPR_CORE int compare_prerelease_tags(std::string_view lhs, std::string_view rhs) noexcept {
  while (!lhs.empty() && !rhs.empty()) {
    const auto lhs_id = next_identifier(lhs);
    const auto rhs_id = next_identifier(rhs);

    const auto lhs_numeric = is_numeric_identifier(lhs_id);
    const auto rhs_numeric = is_numeric_identifier(rhs_id);

    int cmp = 0;
    if (lhs_numeric && rhs_numeric) {
      cmp = compare_numerically(lhs_id, rhs_id);
    } else if (!lhs_numeric && !rhs_numeric) {
      cmp = compare_lexicographically(lhs_id, rhs_id);
    } else {
      return lhs_numeric ? -1 : 1;
    }

    if (cmp != 0)
      return cmp;
  }

  if (lhs.empty() && rhs.empty())
    return 0;

  return lhs.empty() ? -1 : 1;
}

// As node-semver compareBuild: prerelease precedence, missing metadata first, numbers by value (leading zeros are
// allowed here), then text, so only identical metadata compares equal.
SEMVER_CONSTEXPR_CORE int compare_build_metadata(std::string_view lhs, std::string_view rhs) noexcept {
  const auto skip_zeros = [](std::string_view id) {
    while (id.size() > 1 && id.front() == '0')
      id.remove_prefix(1);
    return id;
  };

  auto lhs_rest = lhs;
  auto rhs_rest = rhs;
  while (!lhs_rest.empty() && !rhs_rest.empty()) {
    const auto lhs_id = next_identifier(lhs_rest);
    const auto rhs_id = next_identifier(rhs_rest);

    const auto lhs_numeric = is_numeric_identifier(lhs_id);
    const auto rhs_numeric = is_numeric_identifier(rhs_id);
    if (lhs_numeric != rhs_numeric)
      return lhs_numeric ? -1 : 1;

    const auto cmp = lhs_numeric ? compare_numerically(skip_zeros(lhs_id), skip_zeros(rhs_id)) : compare_lexicographically(lhs_id, rhs_id);
    if (cmp != 0)
      return cmp;
  }

  if (lhs_rest.empty() != rhs_rest.empty())
    return lhs_rest.empty() ? -1 : 1;

  return compare_lexicographically(lhs, rhs);
}

// Range operand. nullopt marks an omitted or wildcard component.
struct partial_version {
  std::optional<std::uint64_t> major, minor, patch;
  std::string_view prerelease; // empty if absent

  SEMVER_CONSTEXPR_CORE bool is_partial() const noexcept {
    return !major.has_value() || !minor.has_value() || !patch.has_value();
  }
};

class version_parser {
  // Converts complete core components. Returns npos, or the position of the first out-of-range digit.
  template <typename I1, typename I2, typename I3>
  static SEMVER_CONSTEXPR_CORE std::size_t convert_core(const version_scan& scan, I1& major, I2& minor, I3& patch) noexcept {
    std::size_t at = npos;
    if (scan.components > 0 && (at = convert_number(scan.core[0], major)) != npos)
      return at;
    if (scan.components > 1 && (at = convert_number(scan.core[1], minor)) != npos)
      return at;
    if (scan.components > 2)
      at = convert_number(scan.core[2], patch);
    return at;
  }

  // Writes out without a temporary. Only the reserves throw, so out is unchanged on bad_alloc. Relies on assign
  // within capacity not reallocating (libstdc++, libc++, MSVC STL, see test_allocation_failure.cpp). text may alias
  // a tag of out: no reserve reallocates it then, and build is empty because a tag cannot contain '+'.
  template <typename I1, typename I2, typename I3>
  static SEMVER_CONSTEXPR_CORE void commit(std::string_view text, const version_scan& scan, I1 major, I2 minor, I3 patch, version<I1, I2, I3>& out) {
    const auto prerelease = slice(text, scan.prerelease);
    const auto build = slice(text, scan.build);
    if (out.prerelease_tag_.capacity() < prerelease.size())
      out.prerelease_tag_.reserve(prerelease.size());
    if (out.build_metadata_.capacity() < build.size())
      out.build_metadata_.reserve(build.size());
    if (prerelease.empty())
      out.prerelease_tag_.clear();
    else
      out.prerelease_tag_.assign(prerelease.data(), prerelease.size());
    if (build.empty())
      out.build_metadata_.clear();
    else
      out.build_metadata_.assign(build.data(), build.size());
    out.major_ = major;
    out.minor_ = minor;
    out.patch_ = patch;
  }

  SEMVER_CONSTEXPR_CORE from_chars_result fail(std::size_t offset, parse_error why) noexcept {
    reason = why;
    return failure(stream.ptr_at(stream.position() + offset), why == parse_error::overflow ? std::errc::result_out_of_range : std::errc::invalid_argument);
  }

  // Defined before its callers: Clang cannot constant-evaluate a function template defined after its first use.
  template <typename Int>
  SEMVER_CONSTEXPR_CORE from_chars_result parse_number(Int& out) {
    const auto rest = stream.rest();
    const auto number = scan_number(rest, 0);
    if (number.end == 0)
      return fail(0, unexpected_at(rest, 0));
    if (number.end < rest.size() && is_digit(rest[number.end]))
      return fail(number.end, parse_error::leading_zero);

    if (const auto at = convert_number(number, out); at != npos)
      return fail(at, parse_error::overflow);

    stream.skip(number.end);
    return success(stream.ptr());
  }

public:
  explicit SEMVER_CONSTEXPR_CORE version_parser(cursor& input) noexcept : stream{input} {}

  // Why the last failed parse_partial failed.
  parse_error reason = parse_error::none;

  // Same result as a full parse, without building a version.
  template <typename I1, typename I2, typename I3>
  static SEMVER_CONSTEXPR_CORE bool valid(std::string_view text) noexcept {
    const auto scan = scan_version(text);
    I1 major{};
    I2 minor{};
    I3 patch{};
    return scan.error == npos && scan.prefix_end == text.size() && convert_core(scan, major, minor, patch) == npos;
  }

  // Error of a full parse without a hint: same checks in the same order, so the same position as parse.
  // Defined before semver::diagnose for Clang, like parse_number.
  template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
  static SEMVER_CONSTEXPR_CORE parse_diagnostic error_of(std::string_view text) noexcept {
    if (text.size() > max_input_length)
      return {0, parse_error::input_too_long};
    if (text.empty())
      return {0, parse_error::empty_input};

    const auto scan = scan_version(text);
    I1 major{};
    I2 minor{};
    I3 patch{};
    if (const auto at = convert_core(scan, major, minor, patch); at != npos)
      return {at, parse_error::overflow};
    if (scan.error != npos)
      return {scan.error, scan.reason};
    if (scan.prefix_end != text.size())
      return {scan.prefix_end, unexpected_at(text, scan.prefix_end)};

    return {text.size(), parse_error::none};
  }

  // End of the MAJOR[.MINOR[.PATCH]] that coerce reads at the start of text, npos if a number does not fit its type.
  template <typename I1, typename I2, typename I3>
  static constexpr std::size_t coerce_end(std::string_view text) noexcept {
    std::uint64_t values[3] = {};
    std::size_t pos = 0;
    for (std::size_t i = 0; i < 3; ++i) {
      if (i > 0) {
        if (pos + 1 >= text.size() || text[pos] != '.' || !is_digit(text[pos + 1]))
          break;
        ++pos;
      }
      for (; pos < text.size() && is_digit(text[pos]); ++pos) {
        const auto d = static_cast<std::uint64_t>(text[pos] - '0');
        if (values[i] > ((std::numeric_limits<std::uint64_t>::max)() - d) / 10)
          return npos;
        values[i] = values[i] * 10 + d;
      }
    }
    return version_components_in_range<I1, I2, I3>(values[0], values[1], values[2]) ? pos : npos;
  }

  // wider_type if valid with uint64_t, use_clean if clean accepts it, use_coerce if coerce reads the core, the error
  // is not past it, and coerce keeps what follows.
  template <typename I1, typename I2, typename I3>
  static SEMVER_CONSTEXPR_CORE parse_hint hint_for(std::string_view text, const parse_diagnostic& error) noexcept {
    if (error.reason == parse_error::input_too_long)
      return parse_hint::input_limit;
    if (error.reason == parse_error::overflow)
      return valid<std::uint64_t, std::uint64_t, std::uint64_t>(text) ? parse_hint::wider_type : parse_hint::none;

    auto rest = text;
    strip_version_prefixes(rest);
    const auto untrimmed_size = rest.size();
    while (!rest.empty() && is_space(rest.back()))
      rest.remove_suffix(1);
    const bool trailing_space = rest.size() != untrimmed_size;
    auto rest_error = error;
    if (rest.size() != text.size()) {
      rest_error = error_of<I1, I2, I3>(rest);
      if (rest_error)
        return parse_hint::use_clean;
    }
    if (rest.empty() || !is_digit(rest.front()) || rest_error.reason == parse_error::overflow)
      return parse_hint::none;
    const auto read_end = coerce_end<I1, I2, I3>(rest);
    if (read_end == npos)
      return parse_hint::none;

    std::size_t core_end = 0;
    while (core_end < rest.size() && (is_digit(rest[core_end]) || rest[core_end] == '.'))
      ++core_end;
    if (rest_error.position > core_end)
      return parse_hint::none;

    // coerce keeps a tag only right after the core it reads, when it is valid and nothing follows, not even whitespace.
    auto tag = rest.substr(core_end);
    if (tag.empty() || (tag.front() != '-' && tag.front() != '+'))
      return parse_hint::use_coerce;
    if (read_end != core_end || trailing_space)
      return parse_hint::none;
    if (tag.front() == '-') {
      // GCC 12 to 15 cannot constant-evaluate string_view::find on a temporary string here.
      std::size_t end = 1;
      while (end < tag.size() && tag[end] != '+')
        ++end;
      const auto prerelease = tag.substr(1, end - 1);
      if (prerelease.empty() || !validate_prerelease_tag(prerelease))
        return parse_hint::none;
      tag.remove_prefix(end);
    }
    if (!tag.empty() && (tag.size() == 1 || !validate_build_metadata(tag.substr(1))))
      return parse_hint::none;
    return parse_hint::use_coerce;
  }

  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_CORE from_chars_result parse(version<I1, I2, I3>& out) {
    const auto base = stream.position();
    const auto rest = stream.rest();
    const auto scan = scan_version(rest);
    I1 major{};
    I2 minor{};
    I3 patch{};
    if (const auto at = convert_core(scan, major, minor, patch); at != npos)
      return failure(stream.ptr_at(base + at), std::errc::result_out_of_range);
    if (scan.error != npos)
      return failure(stream.ptr_at(base + scan.error));
    if (scan.prefix_end != rest.size())
      return failure(stream.ptr_at(base + scan.prefix_end));

    commit(rest, scan, major, minor, patch, out);
    stream.skip(scan.prefix_end);
    return success(stream.ptr());
  }

  // Longest valid prefix. An unrepresentable component fails at the prefix end.
  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_CORE from_chars_result parse_prefix(version<I1, I2, I3>& out) {
    const auto rest = stream.rest();
    const auto scan = scan_version(rest);
    if (scan.prefix_end == 0)
      return failure(stream.ptr());
    I1 major{};
    I2 minor{};
    I3 patch{};
    if (convert_core(scan, major, minor, patch) != npos)
      return failure(stream.ptr_at(stream.position() + scan.prefix_end), std::errc::result_out_of_range);

    commit(rest, scan, major, minor, patch, out);
    stream.skip(scan.prefix_end);
    return success(stream.ptr());
  }

  SEMVER_CONSTEXPR_OPTIONAL from_chars_result parse_partial(partial_version& out) {
    for (std::size_t i = 0; i < 3; ++i) {
      if (i > 0 && !stream.consume('.'))
        return success(stream.ptr()); // M or M.m
      if (consume_wildcard()) {
        skip_trailing_wildcards(i + 1);
        return success(stream.ptr());
      }

      std::uint64_t n = 0;
      if (auto r = parse_number(n); !r)
        return r;

      (i == 0 ? out.major : i == 1 ? out.minor : out.patch) = n;
    }

    if (stream.consume('-')) {
      const auto rest = stream.rest();
      const auto tag = scan_tag(rest, 0, true);
      if (tag.error != npos)
        return fail(tag.error, tag.reason);

      out.prerelease = rest.substr(0, tag.valid_end);
      stream.skip(tag.valid_end);
    }

    // Build metadata of a complete version is validated and ignored, as in precedence.
    if (stream.consume('+')) {
      const auto tag = scan_tag(stream.rest(), 0, false);
      if (tag.error != npos)
        return fail(tag.error, tag.reason);

      stream.skip(tag.valid_end);
    }

    return success(stream.ptr());
  }

private:
  cursor& stream;

  SEMVER_CONSTEXPR_CORE bool consume_wildcard() noexcept {
    if (!stream.has() || !is_wildcard(stream.peek()))
      return false;

    stream.skip(1);
    return true;
  }

  // Only wildcards may follow a wildcard, up to three components: 1.x.x, *.*.*.
  SEMVER_CONSTEXPR_CORE void skip_trailing_wildcards(std::size_t components) noexcept {
    for (; components < 3 && stream.has(1) && stream.peek() == '.' && is_wildcard(stream.peek(1)); ++components)
      stream.skip(2);
  }
};

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
SEMVER_CONSTEXPR_CORE int compare_prerelease(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  const auto lhs_tag = lhs.prerelease_tag();
  const auto rhs_tag = rhs.prerelease_tag();
  if (lhs_tag.empty() != rhs_tag.empty())
    return lhs_tag.empty() ? 1 : -1;
  if (lhs_tag.empty())
    return 0;

  return compare_prerelease_tags(lhs_tag, rhs_tag);
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
SEMVER_CONSTEXPR_CORE int compare_core(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  if (const auto major = detail::compare_numbers(lhs.major(), rhs.major()); major != 0)
    return major;
  if (const auto minor = detail::compare_numbers(lhs.minor(), rhs.minor()); minor != 0)
    return minor;

  return detail::compare_numbers(lhs.patch(), rhs.patch());
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
SEMVER_CONSTEXPR_CORE int compare_parsed(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  const auto core = compare_core(lhs, rhs);
  return core != 0 ? core : compare_prerelease(lhs, rhs);
}

} // namespace semver::detail

// SemVer precedence ignores build metadata.
template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE bool operator==(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  return detail::compare_parsed(lhs, rhs) == 0;
}

#if SEMVER_THREE_WAY_COMPARISON
template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE std::weak_ordering operator<=>(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  return detail::compare_parsed(lhs, rhs) <=> 0;
}
#else
template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE bool operator!=(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  return detail::compare_parsed(lhs, rhs) != 0;
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE bool operator>(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  return detail::compare_parsed(lhs, rhs) > 0;
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE bool operator>=(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  return detail::compare_parsed(lhs, rhs) >= 0;
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE bool operator<(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  return detail::compare_parsed(lhs, rhs) < 0;
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE bool operator<=(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  return detail::compare_parsed(lhs, rhs) <= 0;
}
#endif

// Strict full-input parse. output is unchanged on failure.
template <typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE from_chars_result parse(std::string_view str, version<I1, I2, I3>& output) {
  if (str.size() > max_input_length)
    return detail::failure(str.data(), std::errc::value_too_large);

  detail::cursor input{str};
  return detail::version_parser{input}.parse(output);
}

// Parses the longest valid prefix, like std::from_chars.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_CORE from_chars_result from_chars(const char* first, const char* last, version<I1, I2, I3>& v) {
  if (!first || !last || last < first)
    return detail::failure(first, std::errc::invalid_argument);

  const auto len = static_cast<std::size_t>(last - first);
  if (len > max_input_length)
    return detail::failure(first, std::errc::value_too_large);

  detail::cursor input{std::string_view{first, len}};
  return detail::version_parser{input}.parse_prefix(v);
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_CORE bool valid(std::string_view str) noexcept {
  static_assert(detail::are_component_types_v<I1, I2, I3>, "semver: I1, I2, and I3 must be unsigned integral types");
  return str.size() <= max_input_length && detail::version_parser::valid<I1, I2, I3>(str);
}

// Why parse(str, version<I1, I2, I3>&) fails, at the position parse reports.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_CORE parse_diagnostic diagnose(std::string_view str) noexcept {
  static_assert(detail::are_component_types_v<I1, I2, I3>, "semver: I1, I2, and I3 must be unsigned integral types");
  auto diagnostic = detail::version_parser::error_of<I1, I2, I3>(str);
  if (!diagnostic)
    diagnostic.hint = detail::version_parser::hint_for<I1, I2, I3>(str, diagnostic);
  return diagnostic;
}

// Zero-allocation serialization following std::to_chars conventions.
template <typename I1, typename I2, typename I3>
[[nodiscard]] constexpr to_chars_result to_chars(char* first, char* last, const version<I1, I2, I3>& v) noexcept {
  const auto pre = v.prerelease_tag();
  const auto meta = v.build_metadata();
  const auto needed = detail::serialized_length(v.major(), v.minor(), v.patch(), pre, meta);
  if (!first || !last || last < first)
    return detail::failure(last);

  const auto avail = static_cast<std::size_t>(last - first);
  if (avail < needed)
    return detail::failure(last);

  auto write_num = [](char* p, auto n) noexcept -> char* {
    const auto len = detail::length(n);
    detail::uint_write_backward(p + len, n);
    return p + len;
  };

  auto* p = first;
  p = write_num(p, v.major());
  *p++ = '.';
  p = write_num(p, v.minor());
  *p++ = '.';
  p = write_num(p, v.patch());
  if (!pre.empty()) {
    *p++ = '-';
    for (char c : pre)
      *p++ = c;
  }
  if (!meta.empty()) {
    *p++ = '+';
    for (char c : meta)
      *p++ = c;
  }
  return detail::success(p);
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> try_parse(std::string_view str) {
  version<I1, I2, I3> v;
  if (parse(str, v))
    return v;

  return std::nullopt;
}

// Throws std::system_error on failure.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> from_string(std::string_view str) {
  version<I1, I2, I3> v;
  if (const auto res = parse(str, v); !res)
    SEMVER_DETAIL_RAISE((std::system_error{std::make_error_code(res.ec), detail::error_text("semver: invalid version", str, diagnose<I1, I2, I3>(str))}), "semver: invalid version");

  return v;
}

namespace detail {

// MAJOR[.MINOR[.PATCH]] with leading zeros and a suffix, str starts with a digit. With search, a minor or patch that
// does not fit ends the version (node-semver stops before a number over 16 digits).
template <typename I1, typename I2, typename I3>
SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> coerce_at(std::string_view str, bool search) {
  const auto* p = str.data();
  const auto* end = str.data() + str.size();
  bool component_overflow = false;

  const auto parse_component = [&](std::uint64_t& out) noexcept -> bool {
    if (p >= end || !detail::is_digit(*p))
      return false;

    out = 0;
    while (p < end && detail::is_digit(*p)) {
      const auto d = static_cast<std::uint64_t>(static_cast<unsigned char>(*p) - '0');
      if (out > ((std::numeric_limits<std::uint64_t>::max)() - d) / 10) {
        component_overflow = true;
        return false;
      }

      out = out * 10 + d;
      ++p;
    }
    return true;
  };

  std::uint64_t maj = 0, min_v = 0, pat = 0;
  if (!parse_component(maj) || !version_components_in_range<I1, I2, I3>(maj, 0, 0))
    return std::nullopt;

  if (p < end && *p == '.') {
    const auto* saved = p++;
    const bool has_minor = parse_component(min_v);
    if (!has_minor || !version_components_in_range<I1, I2, I3>(maj, min_v, 0)) {
      if (!search && (has_minor || component_overflow))
        return std::nullopt;
      p = saved;
      min_v = 0;
    } else if (p < end && *p == '.') {
      const auto* saved2 = p++;
      const bool has_patch = parse_component(pat);
      if (!has_patch || !version_components_in_range<I1, I2, I3>(maj, min_v, pat)) {
        if (!search && (has_patch || component_overflow))
          return std::nullopt;
        p = saved2;
        pat = 0;
      }
    }
  }

  version<I1, I2, I3> result{static_cast<I1>(maj), static_cast<I2>(min_v), static_cast<I3>(pat)};

  if (p < end && (*p == '-' || *p == '+')) {
    std::string_view prerelease, build;
    if (*p == '-') {
      const auto* first = ++p;
      while (p < end && *p != '+')
        ++p;
      prerelease = std::string_view{first, static_cast<std::size_t>(p - first)};
      if (prerelease.empty() || !detail::validate_prerelease_tag(prerelease))
        return result;
    }

    if (p < end && *p == '+') {
      const auto* first = ++p;
      build = std::string_view{first, static_cast<std::size_t>(end - first)};
      if (build.empty() || !detail::validate_build_metadata(build))
        return result;
    }

    return version<I1, I2, I3>{static_cast<I1>(maj), static_cast<I2>(min_v), static_cast<I3>(pat), prerelease, build};
  }

  return result;
}

} // namespace detail

// Permissive parsing with optional =/v prefixes, missing components, and leading zeros.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> coerce(std::string_view str) {
  if (str.size() > max_input_length)
    return std::nullopt;

  detail::strip_version_prefixes(str);
  if (str.empty() || !detail::is_digit(str.front()))
    return std::nullopt;

  return detail::coerce_at<I1, I2, I3>(str, false);
}

// search tries each number not after a digit and skips a major that does not fit, as node-semver coerce (which
// skips numbers over 16 digits). Other mode values read from the start.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> coerce(std::string_view str, coerce_mode mode) {
  if (mode != coerce_mode::search)
    return coerce<I1, I2, I3>(str);

  if (str.size() > max_input_length)
    return std::nullopt;

  for (std::size_t i = 0; i < str.size(); ++i) {
    if (!detail::is_digit(str[i]) || (i > 0 && detail::is_digit(str[i - 1])))
      continue;
    if (auto v = detail::coerce_at<I1, I2, I3>(str.substr(i), true))
      return v;
  }
  return std::nullopt;
}

// Writes "MAJOR.MINOR.PATCH[-prerelease][+build]" to a narrow stream.
template <typename Traits, typename I1, typename I2, typename I3>
std::basic_ostream<char, Traits>& operator<<(std::basic_ostream<char, Traits>& os, const version<I1, I2, I3>& v) {
  return os << v.to_string().c_str();
}

// SemVer precedence, then build metadata ordered like node-semver compareBuild.
template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE int compare_with_build(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  const auto c = detail::compare_parsed(lhs, rhs);
  if (c != 0)
    return c;

  return detail::compare_build_metadata(lhs.build_metadata(), rhs.build_metadata());
}

// Returns which change leads from the older of lhs and rhs to the newer, as node-semver diff does.
template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE version_change diff(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  const auto cmp = detail::compare_parsed(lhs, rhs);
  if (cmp == 0)
    return version_change::none;

  const auto pre = cmp > 0 ? lhs.is_prerelease() : rhs.is_prerelease();
  if (!pre && (cmp > 0 ? rhs.is_prerelease() : lhs.is_prerelease())) {
    // A release after a prerelease names the change that releases the older one: 1.2.3-rc to 1.2.3 is patch,
    // 1.2.0-rc to 1.2.0 is minor, and 1.0.0-rc to any release is major.
    const auto minor_zero = cmp > 0 ? rhs.minor() == 0 : lhs.minor() == 0;
    const auto patch_zero = cmp > 0 ? rhs.patch() == 0 : lhs.patch() == 0;
    if (minor_zero && patch_zero)
      return version_change::major;
    if (lhs.major() == rhs.major() && lhs.minor() == rhs.minor() && lhs.patch() == rhs.patch())
      return patch_zero ? version_change::minor : version_change::patch;
  }

  if (lhs.major() != rhs.major())
    return pre ? version_change::premajor : version_change::major;

  if (lhs.minor() != rhs.minor())
    return pre ? version_change::preminor : version_change::minor;

  if (lhs.patch() != rhs.patch())
    return pre ? version_change::prepatch : version_change::patch;

  return version_change::prerelease;
}

// Returns -1, 0, or 1. Ignores build metadata.
template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE int compare(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  return detail::compare_parsed(lhs, rhs);
}

namespace detail {
  SEMVER_CONSTEXPR_CORE bool operator_matches(range_operator op, int comparison) noexcept {
    switch (op) {
    case range_operator::less:
      return comparison < 0;
    case range_operator::less_or_equal:
      return comparison <= 0;
    case range_operator::greater:
      return comparison > 0;
    case range_operator::greater_or_equal:
      return comparison >= 0;
    case range_operator::equal:
      return comparison == 0;
    case range_operator::not_equal:
      return comparison != 0;
    default:
      return false;
    }
  }

  template <typename I1, typename I2, typename I3>
  struct range_comparator {
    SEMVER_CONSTEXPR_CORE range_comparator(I1 maj, I2 min_, I3 pat, std::string_view prerelease, range_operator operation, bool include_from_zero) : bound(maj, min_, pat, prerelease), op(operation), include_prerelease_from_zero(include_from_zero) {}

    template <typename J1, typename J2, typename J3>
    SEMVER_CONSTEXPR_CORE bool contains(const version<J1, J2, J3>& other, prerelease_policy policy) const noexcept {
      if (policy == prerelease_policy::include && include_prerelease_from_zero) {
        auto comparison = detail::compare_core(other, bound);
        if (comparison == 0)
          comparison = other.prerelease_tag().empty() ? 1 : detail::compare_prerelease_tags(other.prerelease_tag(), "0");
        return matches(comparison);
      }
      return matches(detail::compare_parsed(other, bound));
    }

    SEMVER_CONSTEXPR_CORE bool matches(int comparison) const noexcept {
      return operator_matches(op, comparison);
    }

    version<I1, I2, I3> bound;
    range_operator op;
    bool include_prerelease_from_zero;
  };

  // Receives expanded comparators. Its components are already checked against I1, I2, I3.
  template <typename I1, typename I2, typename I3>
  struct comparator_builder {
    std::vector<range_comparator<I1, I2, I3>>& out;

    SEMVER_CONSTEXPR_RANGES void operator()(std::uint64_t maj, std::uint64_t min_, std::uint64_t pat, std::string_view prerelease, range_operator op, bool include_prerelease_from_zero) {
      if (out.empty())
        out.reserve(2);
      out.emplace_back(static_cast<I1>(maj), static_cast<I2>(min_), static_cast<I3>(pat), prerelease, op, include_prerelease_from_zero);
    }
  };

  // Drops expanded comparators: the range is only validated.
  struct comparator_sink {
    constexpr void operator()(std::uint64_t, std::uint64_t, std::uint64_t, std::string_view, range_operator, bool) const noexcept {}
  };

  // Checks one version against expanded comparators without storing them, as comparator_set::contains would.
  template <typename J1, typename J2, typename J3>
  struct branch_matcher {
    const version<J1, J2, J3>& value;
    prerelease_policy policy;
    bool all = true;
    bool admits_prerelease = false;

    SEMVER_CONSTEXPR_CORE void operator()(std::uint64_t maj, std::uint64_t min_, std::uint64_t pat, std::string_view prerelease, range_operator op, bool include_prerelease_from_zero) noexcept {
      auto comparison = compare_numbers(value.major(), maj);
      if (comparison == 0)
        comparison = compare_numbers(value.minor(), min_);
      if (comparison == 0)
        comparison = compare_numbers(value.patch(), pat);

      // A prerelease bound on the same M.m.p (not !=) admits prereleases under exclude, wherever it is in the branch.
      if (comparison == 0 && op != range_operator::not_equal && !prerelease.empty())
        admits_prerelease = true;

      if (comparison == 0) {
        const auto tag = value.prerelease_tag();
        if (policy == prerelease_policy::include && include_prerelease_from_zero)
          comparison = tag.empty() ? 1 : compare_prerelease_tags(tag, "0");
        else if (tag.empty() != prerelease.empty())
          comparison = tag.empty() ? 1 : -1;
        else if (!tag.empty())
          comparison = compare_prerelease_tags(tag, prerelease);
      }
      all = all && operator_matches(op, comparison);
    }

    SEMVER_CONSTEXPR_CORE bool result() const noexcept {
      return all && (policy != prerelease_policy::exclude || value.prerelease_tag().empty() || admits_prerelease);
    }
  };

  template <typename I1, typename I2, typename I3, typename Emit>
  SEMVER_CONSTEXPR_RANGES bool push_comparator(std::uint64_t maj, std::uint64_t min_, std::uint64_t pat, std::string_view prerelease, range_operator op, Emit& emit, bool include_prerelease_from_zero = false) {
    if (!version_components_in_range<I1, I2, I3>(maj, min_, pat))
      return false;

    emit(maj, min_, pat, prerelease, op, include_prerelease_from_zero);
    return true;
  }

  template <typename I1, typename I2, typename I3, typename Emit>
  SEMVER_CONSTEXPR_RANGES bool push_upper(std::uint64_t maj, std::uint64_t min_, std::uint64_t pat, Emit& emit) {
    return push_comparator<I1, I2, I3>(maj, min_, pat, "0", range_operator::less, emit);
  }

  enum class upper_component : std::uint8_t { major, minor, patch };

  // The wider of two component types, L when both are equally wide.
  template <typename L, typename R>
  using wider_t = std::conditional_t<(std::numeric_limits<L>::digits >= std::numeric_limits<R>::digits), L, R>;

  // The largest bound of type Int: range bounds are computed in std::uint64_t, also for a wider Int.
  template <typename Int>
  constexpr std::uint64_t max_bound() noexcept {
    return sizeof(Int) > sizeof(std::uint64_t) ? (std::numeric_limits<std::uint64_t>::max)() : static_cast<std::uint64_t>((std::numeric_limits<Int>::max)());
  }

  // Upper bound after the selected component, failing on overflow instead of carrying. Later components are checked.
  template <typename I1, typename I2, typename I3, typename Emit>
  SEMVER_CONSTEXPR_RANGES bool push_next_upper(std::uint64_t maj, std::uint64_t min_, std::uint64_t pat, upper_component component, Emit& emit) {
    if (component == upper_component::patch)
      return pat < max_bound<I3>() && push_upper<I1, I2, I3>(maj, min_, pat + 1, emit);
    if (component == upper_component::minor)
      return min_ < max_bound<I2>() && push_upper<I1, I2, I3>(maj, min_ + 1, 0, emit);

    return maj < max_bound<I1>() && push_upper<I1, I2, I3>(maj + 1, 0, 0, emit);
  }

  // Lower bound >=M.(m+1).0 or >=(M+1).0.0 after a partial operand, starting at -0 under include. Fails on overflow.
  template <typename I1, typename I2, typename I3, typename Emit>
  SEMVER_CONSTEXPR_RANGES bool push_next_lower(std::uint64_t maj, std::uint64_t min_, upper_component component, Emit& emit) {
    if (component == upper_component::minor)
      return min_ < max_bound<I2>() && push_comparator<I1, I2, I3>(maj, min_ + 1, 0, {}, range_operator::greater_or_equal, emit, true);

    return maj < max_bound<I1>() && push_comparator<I1, I2, I3>(maj + 1, 0, 0, {}, range_operator::greater_or_equal, emit, true);
  }

  // The component after which the version line of an operand ends: 1 ends before 2.0.0, 1.2 and 1.2.3 before 1.3.0.
  SEMVER_CONSTEXPR_OPTIONAL upper_component line_component(const partial_version& pv) noexcept {
    return pv.minor.has_value() ? upper_component::minor : upper_component::major;
  }

  // Caret locks the leftmost non-zero component.
  SEMVER_CONSTEXPR_OPTIONAL upper_component caret_component(const partial_version& pv) noexcept {
    if (pv.major.value_or(0) > 0 || !pv.minor.has_value())
      return upper_component::major;

    return pv.minor.value_or(0) > 0 || !pv.patch.has_value() ? upper_component::minor : upper_component::patch;
  }

  // The operand as a lower bound, and the upper bound after the selected component.
  template <typename I1, typename I2, typename I3, typename Emit>
  SEMVER_CONSTEXPR_RANGES bool expand_to_next(const partial_version& pv, upper_component component, Emit& emit, bool include_prerelease_from_zero) {
    const auto maj = pv.major.value_or(0);
    const auto min_ = pv.minor.value_or(0);
    const auto pat = pv.patch.value_or(0);
    return push_comparator<I1, I2, I3>(maj, min_, pat, pv.prerelease, range_operator::greater_or_equal, emit, include_prerelease_from_zero) &&
           push_next_upper<I1, I2, I3>(maj, min_, pat, component, emit);
  }

  template <typename I1, typename I2, typename I3, typename Emit>
  SEMVER_CONSTEXPR_RANGES bool expand_comparator(const partial_version& pv, range_operator op, Emit& emit) {
    const auto maj = *pv.major;
    const auto min_ = pv.minor.value_or(0);
    const auto pat = pv.patch.value_or(0);
    if (pv.is_partial()) {
      // A partial operand stands for its whole version line: =1.2 is 1.2, <=1.2 is <1.3.0-0, and >1.2 is >=1.3.0.
      const auto component = line_component(pv);
      switch (op) {
      case range_operator::equal:
        return expand_to_next<I1, I2, I3>(pv, component, emit, true);
      case range_operator::less_or_equal:
        return push_next_upper<I1, I2, I3>(maj, min_, pat, component, emit);
      case range_operator::greater:
        return push_next_lower<I1, I2, I3>(maj, min_, component, emit);
      default:
        break;
      }
    }
    const auto prerelease = pv.is_partial() && op == range_operator::less ? std::string_view{"0"} : pv.prerelease;
    const auto include_prerelease_from_zero = pv.is_partial() && op == range_operator::greater_or_equal;
    return push_comparator<I1, I2, I3>(maj, min_, pat, prerelease, op, emit, include_prerelease_from_zero);
  }

  enum class term_kind : std::uint8_t { bare, comparator, tilde, caret, hyphen_lower, hyphen_upper };

  // One range term as written. The pointers locate diagnostics in the range text.
  struct range_term {
    term_kind kind = term_kind::bare;
    range_operator op = range_operator::equal;
    partial_version operand;
    const char* first = nullptr;
    const char* version_start = nullptr;
  };

  // The supported subset: a wildcard component counts as omitted, and != needs a complete version.
  SEMVER_CONSTEXPR_OPTIONAL bool supported_term(const range_term& term) noexcept {
    return term.kind != term_kind::comparator || term.op != range_operator::not_equal || !term.operand.is_partial();
  }

  // Emits the comparators of a supported term. Returns false when a bound does not fit I1, I2, I3.
  template <typename I1, typename I2, typename I3, typename Emit>
  SEMVER_CONSTEXPR_RANGES bool expand_term(const range_term& term, Emit& emit) {
    const auto& pv = term.operand;
    if (!pv.major.has_value()) {
      // A full wildcard: > and < match nothing (no version is below 0.0.0-0), the other forms everything.
      const auto empty = term.kind == term_kind::comparator && (term.op == range_operator::greater || term.op == range_operator::less);
      return !empty || push_comparator<I1, I2, I3>(0, 0, 0, "0", range_operator::less, emit);
    }

    switch (term.kind) {
    case term_kind::bare:
      return expand_comparator<I1, I2, I3>(pv, range_operator::equal, emit);
    case term_kind::tilde:
    case term_kind::caret:
      // node-semver 7.8.5: only omitted components start at -0 under include (~1.2, ^1.2, not ~1.2.3, ^0.2.3).
      return expand_to_next<I1, I2, I3>(pv, term.kind == term_kind::caret ? caret_component(pv) : line_component(pv), emit, pv.prerelease.empty() && pv.is_partial());
    case term_kind::hyphen_lower:
      // Like >=, but a lower end without prerelease always starts at -0 under include, as in node-semver.
      return push_comparator<I1, I2, I3>(*pv.major, pv.minor.value_or(0), pv.patch.value_or(0), pv.prerelease, range_operator::greater_or_equal, emit, pv.prerelease.empty());
    case term_kind::hyphen_upper:
      // node-semver gives <M.m.(p+1)-0 under include: the same set as <=M.m.p, which cannot overflow.
      return expand_comparator<I1, I2, I3>(pv, range_operator::less_or_equal, emit);
    case term_kind::comparator:
      break;
    }
    return expand_comparator<I1, I2, I3>(pv, term.op, emit);
  }

  class range_parser;
  struct range_set_access;

  // Comparators joined by AND. range_set holds these as OR branches.
  template <typename I1, typename I2, typename I3>
  class comparator_set {
  public:
    friend class detail::range_parser;

    template <typename J1, typename J2, typename J3>
    SEMVER_CONSTEXPR_RANGES bool contains(const version<J1, J2, J3>& v, prerelease_policy policy) const noexcept {
      if (policy == prerelease_policy::exclude && !allows_prerelease(v))
        return false;

      for (const auto& rc : comparators_) {
        if (!rc.contains(v, policy))
          return false;
      }
      return true;
    }

    SEMVER_CONSTEXPR_RANGES const std::vector<range_comparator<I1, I2, I3>>& comparators() const noexcept {
      return comparators_;
    }

  private:
    std::vector<range_comparator<I1, I2, I3>> comparators_;

    template <typename J1, typename J2, typename J3>
    SEMVER_CONSTEXPR_RANGES bool allows_prerelease(const version<J1, J2, J3>& v) const noexcept {
      if (v.prerelease_tag().empty())
        return true;

      for (const auto& rc : comparators_) {
        if (rc.op != range_operator::not_equal && rc.bound.is_prerelease() && detail::compare_core(v, rc.bound) == 0)
          return true;
      }
      return false;
    }
  };

  // Counts the range text, or writes it when out is set. Write only into a buffer of the counted size.
  struct range_text_sink {
    char* out = nullptr;
    std::size_t size = 0;

    constexpr void put(char c) noexcept {
      if (out)
        *out++ = c;
      ++size;
    }

    constexpr void put(std::string_view s) noexcept {
      for (const char c : s)
        put(c);
    }

    template <typename Int>
    constexpr void put_number(Int n) noexcept {
      const auto len = length(n);
      if (out) {
        uint_write_backward(out + len, n);
        out += len;
      }
      size += len;
    }
  };

  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES void put_bound(range_text_sink& out, const version<I1, I2, I3>& bound) noexcept {
    out.put_number(bound.major());
    out.put('.');
    out.put_number(bound.minor());
    out.put('.');
    out.put_number(bound.patch());
    if (bound.is_prerelease()) {
      out.put('-');
      out.put(bound.prerelease_tag());
    }
  }

  constexpr void put_operator(range_text_sink& out, range_operator op) noexcept {
    switch (op) {
    case range_operator::less:
      return out.put('<');
    case range_operator::less_or_equal:
      return out.put("<=");
    case range_operator::greater:
      return out.put('>');
    case range_operator::greater_or_equal:
      return out.put(">=");
    case range_operator::not_equal:
      return out.put("!=");
    default:
      return; // A bare version means =.
    }
  }

  // A whole branch >=A, starting at -0 under include, with an optional upper bound: the hyphen range A - B.
  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES bool put_hyphen(range_text_sink& out, const std::vector<range_comparator<I1, I2, I3>>& cs) noexcept {
    if (cs.size() == 1) {
      put_bound(out, cs[0].bound);
      out.put(" - *");
      return true;
    }
    if (cs.size() != 2)
      return false;

    const auto& upper = cs[1];
    const std::uint64_t maj = upper.bound.major();
    const std::uint64_t min_ = upper.bound.minor();
    if (upper.op == range_operator::less_or_equal) {
      put_bound(out, cs[0].bound);
      out.put(" - ");
      put_bound(out, upper.bound);
      return true;
    }
    // A partial upper end B stands for <(next line of B)-0.
    if (upper.op != range_operator::less || upper.include_prerelease_from_zero || upper.bound.prerelease_tag() != "0" ||
        upper.bound.patch() != 0 || (maj == 0 && min_ == 0))
      return false;

    put_bound(out, cs[0].bound);
    out.put(" - ");
    if (min_ != 0) {
      out.put_number(maj);
      out.put('.');
      out.put_number(min_ - 1);
    } else {
      out.put_number(maj - 1);
    }
    return true;
  }

  // Parsing the text gives the same comparators. A -0 lower bound under include has no comparator syntax, so it is
  // written as its shorthand: >=M.m or A - B.
  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES void put_branch(range_text_sink& out, const std::vector<range_comparator<I1, I2, I3>>& cs) noexcept {
    if (cs.empty())
      return out.put('*');

    for (std::size_t i = 0; i < cs.size(); ++i) {
      if (i > 0)
        out.put(' ');

      const auto& rc = cs[i];
      const std::uint64_t maj = rc.bound.major();
      const std::uint64_t min_ = rc.bound.minor();
      const std::uint64_t pat = rc.bound.patch();
      if (rc.include_prerelease_from_zero && pat == 0) {
        out.put(">=");
        out.put_number(maj);
        if (min_ != 0) {
          out.put('.');
          out.put_number(min_);
        }
        continue;
      }
      // Only the lower end of a hyphen range makes such a bound with a nonzero patch.
      if (rc.include_prerelease_from_zero && i == 0 && put_hyphen(out, cs))
        return;
      put_operator(out, rc.op);
      put_bound(out, rc.bound);
    }
  }

  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES void put_range(range_text_sink& out, const std::vector<comparator_set<I1, I2, I3>>& branches) noexcept {
    if (branches.empty())
      return out.put("<0.0.0-0"); // matches nothing

    for (std::size_t i = 0; i < branches.size(); ++i) {
      if (i > 0)
        out.put(" || ");
      put_branch(out, branches[i].comparators());
    }
  }
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
#if defined(__cpp_concepts) && __cpp_concepts >= 201907L
  requires detail::are_component_types_v<I1, I2, I3>
#endif
class range_set {
  static_assert(detail::is_component_type_v<I1>, "semver: I1 must be an unsigned integral type");
  static_assert(detail::is_component_type_v<I2>, "semver: I2 must be an unsigned integral type");
  static_assert(detail::is_component_type_v<I3>, "semver: I3 must be an unsigned integral type");

public:
  friend class detail::range_parser;
  friend struct detail::range_set_access;

  // A prerelease matches by default only when its comparator targets the same M.m.p.
  template <typename J1, typename J2, typename J3>
  [[nodiscard]] SEMVER_CONSTEXPR_RANGES bool contains(const version<J1, J2, J3>& v, prerelease_policy policy = prerelease_policy::exclude) const noexcept {
    for (const auto& branch : branches) {
      if (branch.contains(v, policy))
        return true;
    }
    return false;
  }

  // Parsing the text gives the same comparators. An empty range is <0.0.0-0. Bound build metadata is dropped.
  [[nodiscard]] SEMVER_CONSTEXPR_RANGES std::string to_string() const {
    detail::range_text_sink count;
    detail::put_range(count, branches);
    std::string result;
    result.resize(count.size);
    detail::range_text_sink out{result.data()};
    detail::put_range(out, branches);
    return result;
  }

private:
  std::vector<detail::comparator_set<I1, I2, I3>> branches;
};

namespace detail {
  struct range_set_access {
    template <typename I1, typename I2, typename I3>
    static SEMVER_CONSTEXPR_RANGES const std::vector<detail::comparator_set<I1, I2, I3>>& branches(const range_set<I1, I2, I3>& value) noexcept {
      return value.branches;
    }
  };

  class range_parser {
  public:
    explicit SEMVER_CONSTEXPR_RANGES range_parser(cursor& input) noexcept : stream(input) {}

    // Why the last failed parse, match, or validate failed.
    parse_error reason = parse_error::none;

    template <typename I1, typename I2, typename I3>
    SEMVER_CONSTEXPR_RANGES from_chars_result parse(range_set<I1, I2, I3>& out) {
      return parse_branches([&]() {
        detail::comparator_set<I1, I2, I3> branch;
        comparator_builder<I1, I2, I3> builder{branch.comparators_};
        const auto res = parse_branch<I1, I2, I3>(builder);
        if (res)
          out.branches.push_back(std::move(branch));
        return res;
      });
    }

    // parse grammar and errors, matching v per branch. All branches are parsed, so invalid text never satisfies.
    template <typename I1, typename I2, typename I3, typename J1, typename J2, typename J3>
    SEMVER_CONSTEXPR_RANGES from_chars_result match(const version<J1, J2, J3>& v, prerelease_policy policy, bool& matched) {
      return parse_branches([&]() {
        branch_matcher<J1, J2, J3> matcher{v, policy};
        const auto res = parse_branch<I1, I2, I3>(matcher);
        matched = matched || (res && matcher.result());
        return res;
      });
    }

    // Same grammar and errors as parse, without storing comparators.
    template <typename I1, typename I2, typename I3>
    SEMVER_CONSTEXPR_RANGES from_chars_result validate() {
      return parse_branches([&]() {
        comparator_sink sink;
        return parse_branch<I1, I2, I3>(sink);
      });
    }

  private:
    cursor& stream;

    SEMVER_CONSTEXPR_RANGES from_chars_result fail(const char* at, parse_error why) noexcept {
      reason = why;
      return failure(at, why == parse_error::overflow ? std::errc::result_out_of_range : std::errc::invalid_argument);
    }

    // OR branches. parse_one parses a branch at the stream position.
    template <typename ParseOne>
    SEMVER_CONSTEXPR_RANGES from_chars_result parse_branches(ParseOne&& parse_one) {
      skip_whitespaces();
      if (stream.at_end())
        return fail(stream.ptr(), parse_error::empty_input);

      do {
        if (const auto res = parse_one(); !res)
          return res;

        skip_whitespaces();
      } while (stream.consume("||"));

      return success(stream.ptr());
    }

    SEMVER_CONSTEXPR_RANGES bool can_start_term() const noexcept {
      if (!stream.has())
        return false;

      const auto c = stream.peek();
      return c == '<' || c == '>' || c == '=' || c == '!' || c == '~' || c == '^' || c == 'v' || is_wildcard(c) || is_digit(c);
    }

    SEMVER_CONSTEXPR_RANGES bool consume_operator(range_operator& op) noexcept {
      if (!stream.has())
        return false;

      switch (stream.peek()) {
      case '<':
        stream.skip(1);
        op = stream.consume('=') ? range_operator::less_or_equal : range_operator::less;
        return true;
      case '>':
        stream.skip(1);
        op = stream.consume('=') ? range_operator::greater_or_equal : range_operator::greater;
        return true;
      case '=':
        stream.skip(1);
        op = range_operator::equal;
        return true;
      case '!':
        if (!stream.consume("!="))
          return false;
        op = range_operator::not_equal;
        return true;
      default:
        return false;
      }
    }

    // Reads one term after optional whitespace and rejects forms outside the supported subset.
    SEMVER_CONSTEXPR_RANGES from_chars_result read_term(range_term& term) {
      skip_whitespaces();
      term.first = stream.ptr();

      if (stream.consume('~')) {
        // ~> and ~= are spellings of ~, as in node-semver.
        if (!stream.consume('>'))
          stream.consume('=');
        term.kind = term_kind::tilde;
      }
      else if (stream.consume('^'))
        term.kind = term_kind::caret;
      else if (consume_operator(term.op))
        term.kind = term_kind::comparator;

      if (term.kind != term_kind::bare)
        skip_whitespaces();

      term.version_start = stream.ptr();
      // One v directly before a numeric major, as in v1.2.3 or >=v1.2. Version parsing stays strict.
      if (stream.has(1) && stream.peek() == 'v' && is_digit(stream.peek(1)))
        stream.skip(1);

      version_parser parser{stream};
      if (const auto result = parser.parse_partial(term.operand); !result) {
        reason = parser.reason;
        return result;
      }

      if (!supported_term(term))
        return fail(term.version_start, parse_error::unsupported_term);

      return success(stream.ptr());
    }

    // A hyphen needs whitespace on both sides: 1.2.3-2 is a prerelease, and 1 -2 is an error.
    SEMVER_CONSTEXPR_RANGES bool at_hyphen() const noexcept {
      return stream.has(1) && stream.peek() == '-' && is_space(stream.peek(1));
    }

    // Either end of a hyphen range is a bare operand, optionally after =, as in node-semver: =1.2 - =2.
    static constexpr bool is_hyphen_end(const range_term& term) noexcept {
      return term.kind == term_kind::bare || (term.kind == term_kind::comparator && term.op == range_operator::equal);
    }

    // "A - B" forms a whole branch, and no other term may follow.
    template <typename I1, typename I2, typename I3, typename Emit>
    SEMVER_CONSTEXPR_RANGES from_chars_result parse_hyphen(range_term& lower, Emit& emit) {
      lower.kind = term_kind::hyphen_lower;
      if (!expand_term<I1, I2, I3>(lower, emit))
        return fail(lower.first, parse_error::overflow);

      range_term upper;
      if (const auto result = read_term(upper); !result)
        return result;
      if (!is_hyphen_end(upper))
        return fail(upper.first, parse_error::invalid_hyphen_range);

      upper.kind = term_kind::hyphen_upper;
      if (!expand_term<I1, I2, I3>(upper, emit))
        return fail(upper.first, parse_error::overflow);

      skip_whitespaces();
      if (can_start_term() || at_hyphen())
        return fail(stream.ptr(), parse_error::invalid_hyphen_range);

      return success(stream.ptr());
    }

    template <typename I1, typename I2, typename I3, typename Emit>
    SEMVER_CONSTEXPR_RANGES from_chars_result parse_branch(Emit& emit) {
      auto first_term = true;
      do {
        range_term term;
        if (const auto result = read_term(term); !result)
          return result;

        const auto has_separator = skip_whitespaces();
        if (first_term && is_hyphen_end(term) && has_separator && at_hyphen()) {
          stream.skip(1);
          return parse_hyphen<I1, I2, I3>(term, emit);
        }
        first_term = false;

        if (!expand_term<I1, I2, I3>(term, emit))
          return fail(term.first, parse_error::overflow);

        // A hyphen after a non-= operator, a second term, or A - B is not a hyphen range. Checked after expansion, so
        // overflow is still reported.
        if (has_separator && at_hyphen())
          return fail(stream.ptr(), parse_error::invalid_hyphen_range);

        if (can_start_term() && !has_separator)
          return fail(stream.ptr(), parse_error::missing_whitespace);
      } while (can_start_term());

      return success(stream.ptr());
    }

    SEMVER_CONSTEXPR_RANGES bool skip_whitespaces() noexcept {
      bool skipped = false;
      while (stream.has() && is_space(stream.peek())) {
        stream.skip(1);
        skipped = true;
      }
      return skipped;
    }
  };

  template <typename O1, typename O2, typename O3, typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_CORE decltype(auto) convert_range_version(const version<I1, I2, I3>& value) {
    if constexpr (std::is_same_v<version<O1, O2, O3>, version<I1, I2, I3>>)
      return value;
    else
      return version<O1, O2, O3>{static_cast<O1>(value.major()), static_cast<O2>(value.minor()), static_cast<O3>(value.patch()), value.prerelease_tag()};
  }

  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> next_core(const version<I1, I2, I3>& value) {
    if (value.patch() < (std::numeric_limits<I3>::max)())
      return value.bump_patch();
    if (value.minor() < (std::numeric_limits<I2>::max)())
      return value.bump_minor();
    if (value.major() < (std::numeric_limits<I1>::max)())
      return value.bump_major();

    return std::nullopt;
  }

  // Intersections change only at bounds, successors, or core edges.
  template <typename O1, typename O2, typename O3, typename Visitor>
  SEMVER_CONSTEXPR_RANGES bool visit_bound_candidates(const version<O1, O2, O3>& bound, Visitor& visitor) {
    if (visitor(bound))
      return true;
    if (bound.prerelease_tag() != "0" && visitor(version<O1, O2, O3>{bound.major(), bound.minor(), bound.patch(), "0"}))
      return true;

    if (bound.is_prerelease()) {
      if (visitor(version<O1, O2, O3>{bound.major(), bound.minor(), bound.patch()}))
        return true;

      // assign, not std::string{sv}: Clang with libstdc++ cannot constant-evaluate the latter.
      std::string prerelease;
      prerelease.assign(bound.prerelease_tag());
      prerelease += ".0";
      if (visitor(version<O1, O2, O3>{bound.major(), bound.minor(), bound.patch(), prerelease}))
        return true;
    }

    if (const auto next = next_core(bound)) {
      if (visitor(*next) || visitor(version<O1, O2, O3>{next->major(), next->minor(), next->patch(), "0"}))
        return true;
    }
    return false;
  }

  template <typename O1, typename O2, typename O3, typename I1, typename I2, typename I3, typename Visitor>
  SEMVER_CONSTEXPR_RANGES bool visit_branch_candidates(const comparator_set<I1, I2, I3>& branch, Visitor&& visitor) {
    for (const auto& comparator : branch.comparators()) {
      if (visit_bound_candidates(convert_range_version<O1, O2, O3>(comparator.bound), visitor))
        return true;
    }
    return false;
  }

  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES bool has_upper_bound(const comparator_set<I1, I2, I3>& branch) noexcept {
    for (const auto& comparator : branch.comparators()) {
      const auto op = comparator.op;
      if (op == range_operator::less || op == range_operator::less_or_equal || op == range_operator::equal)
        return true;
    }
    return false;
  }

  // Test M.m.P with P above all stored patch bounds.
  template <typename I1, typename I2, typename I3, typename J1, typename J2>
  SEMVER_CONSTEXPR_RANGES bool contains_above_patch(const comparator_set<I1, I2, I3>& branch, J1 major, J2 minor) noexcept {
    for (const auto& comparator : branch.comparators()) {
      auto comparison = compare_numbers(major, comparator.bound.major());
      if (comparison == 0)
        comparison = compare_numbers(minor, comparator.bound.minor());
      if (comparison == 0)
        comparison = 1;
      if (!comparator.matches(comparison))
        return false;
    }
    return true;
  }
} // namespace semver::detail

template <typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES from_chars_result parse(std::string_view str, range_set<I1, I2, I3>& out) {
  if (str.size() > max_input_length)
    return detail::failure(str.data(), std::errc::value_too_large);

  detail::cursor input{str};
  range_set<I1, I2, I3> tmp;
  if (const auto result = detail::range_parser{input}.parse(tmp); !result)
    return result;
  if (!input.at_end())
    return detail::failure(input.ptr());

  // out is unchanged on failure.
  out = std::move(tmp);
  return detail::success(input.ptr());
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES std::optional<range_set<I1, I2, I3>> try_parse_range(std::string_view str) {
  range_set<I1, I2, I3> rs;
  if (parse(str, rs))
    return rs;

  return std::nullopt;
}

// Why parse(str, range_set<I1, I2, I3>&) fails, at the position parse reports.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES parse_diagnostic diagnose_range(std::string_view str) noexcept {
  static_assert(detail::are_component_types_v<I1, I2, I3>, "semver: I1, I2, and I3 must be unsigned integral types");
  if (str.size() > max_input_length)
    return {0, parse_error::input_too_long, parse_hint::input_limit};
  if (str.empty())
    return {0, parse_error::empty_input};

  detail::cursor input{str};
  detail::range_parser parser{input};
  const auto result = parser.validate<I1, I2, I3>();
  if (!result) {
    const auto at = static_cast<std::size_t>(result.ptr - str.data());
    if (parser.reason != parse_error::overflow)
      return {at, parser.reason};

    // A wider type helps only when the range is valid with std::uint64_t components.
    detail::cursor wide_input{str};
    detail::range_parser wide{wide_input};
    const bool wider = wide.validate<std::uint64_t, std::uint64_t, std::uint64_t>() && wide_input.at_end();
    return {at, parse_error::overflow, wider ? parse_hint::wider_type : parse_hint::none};
  }
  if (!input.at_end())
    return {input.position(), parse_error::invalid_character};

  return {str.size(), parse_error::none};
}

// parse + contains without storing the range. Each call validates the whole text: pre-parse for many versions.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool satisfies(const version<I1, I2, I3>& v, std::string_view range_str, prerelease_policy policy = prerelease_policy::exclude) noexcept {
  if (range_str.size() > max_input_length)
    return false;

  detail::cursor input{range_str};
  bool matched = false;
  return detail::range_parser{input}.match<I1, I2, I3>(v, policy, matched) && input.at_end() && matched;
}

// Writes range_set::to_string() without allocation, following std::to_chars conventions.
template <typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES to_chars_result to_chars(char* first, char* last, const range_set<I1, I2, I3>& rs) noexcept {
  const auto& branches = detail::range_set_access::branches(rs);
  detail::range_text_sink count;
  detail::put_range(count, branches);
  if (!first || !last || last < first || static_cast<std::size_t>(last - first) < count.size)
    return detail::failure(last);

  detail::range_text_sink out{first};
  detail::put_range(out, branches);
  return detail::success(out.out);
}

// Writes range_set::to_string() to a narrow stream.
template <typename Traits, typename I1, typename I2, typename I3>
std::basic_ostream<char, Traits>& operator<<(std::basic_ostream<char, Traits>& os, const range_set<I1, I2, I3>& rs) {
  return os << rs.to_string().c_str();
}

// Returns the lowest representable version satisfying rs, or nullopt if none exists.
template <typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES std::optional<version<I1, I2, I3>> min_version(const range_set<I1, I2, I3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  std::optional<version<I1, I2, I3>> result;
  for (const auto& branch : detail::range_set_access::branches(rs)) {
    const auto consider = [&](const version<I1, I2, I3>& candidate) {
      if ((!result || candidate < *result) && branch.contains(candidate, policy))
        result = candidate;
      return false;
    };

    consider(version<I1, I2, I3>{I1{}, I2{}, I3{}});
    consider(version<I1, I2, I3>{I1{}, I2{}, I3{}, "0"});
    detail::visit_branch_candidates<I1, I2, I3>(branch, consider);
  }

  return result;
}

// Returns true if a version can satisfy both range sets.
template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool intersects(const range_set<L1, L2, L3>& lhs, const range_set<R1, R2, R3>& rhs, prerelease_policy policy = prerelease_policy::exclude) {
  using I1 = detail::wider_t<L1, R1>;
  using I2 = detail::wider_t<L2, R2>;
  using I3 = detail::wider_t<L3, R3>;

  for (const auto& lhs_branch : detail::range_set_access::branches(lhs)) {
    for (const auto& rhs_branch : detail::range_set_access::branches(rhs)) {
      // Unbounded branches share a sufficiently large release.
      if (!detail::has_upper_bound(lhs_branch) && !detail::has_upper_bound(rhs_branch))
        return true;

      const auto matches = [&](const version<I1, I2, I3>& candidate) {
        if (lhs_branch.contains(candidate, policy) && rhs_branch.contains(candidate, policy))
          return true;

        // The overlap may exceed the stored patch type.
        return candidate.patch() == (std::numeric_limits<I3>::max)() &&
               detail::contains_above_patch(lhs_branch, candidate.major(), candidate.minor()) &&
               detail::contains_above_patch(rhs_branch, candidate.major(), candidate.minor());
      };

      if (matches(version<I1, I2, I3>{I1{}, I2{}, I3{}}) || matches(version<I1, I2, I3>{I1{}, I2{}, I3{}, "0"}) ||
          detail::visit_branch_candidates<I1, I2, I3>(lhs_branch, matches) || detail::visit_branch_candidates<I1, I2, I3>(rhs_branch, matches))
        return true;
    }
  }
  return false;
}

namespace detail {
  // Whether rs admits a version at or above v (Above) or at or below v, counting versions beyond the component types.
  template <bool Above, typename V1, typename V2, typename V3, typename R1, typename R2, typename R3>
  SEMVER_CONSTEXPR_RANGES bool admits_from(const range_set<R1, R2, R3>& rs, const version<V1, V2, V3>& v, prerelease_policy policy) {
    using I1 = detail::wider_t<V1, R1>;
    using I2 = detail::wider_t<V2, R2>;
    using I3 = detail::wider_t<V3, R3>;

    const auto& bound = convert_range_version<I1, I2, I3>(v);
    for (const auto& branch : range_set_access::branches(rs)) {
      // A branch with only lower bounds admits releases above any version.
      if constexpr (Above) {
        if (!has_upper_bound(branch))
          return true;
      }

      const auto matches = [&](const version<I1, I2, I3>& candidate) {
        if ((Above ? !(candidate < bound) : !(bound < candidate)) && branch.contains(candidate, policy))
          return true;

        // A release with a patch above the stored type is above every version with the same major and minor.
        if (candidate.patch() != (std::numeric_limits<I3>::max)() || !contains_above_patch(branch, candidate.major(), candidate.minor()))
          return false;
        auto comparison = compare_numbers(candidate.major(), bound.major());
        if (comparison == 0)
          comparison = compare_numbers(candidate.minor(), bound.minor());
        return Above ? comparison >= 0 : comparison < 0;
      };

      if (matches(version<I1, I2, I3>{I1{}, I2{}, I3{}}) || matches(version<I1, I2, I3>{I1{}, I2{}, I3{}, "0"}) ||
          visit_branch_candidates<I1, I2, I3>(branch, matches) || visit_bound_candidates(bound, matches))
        return true;
    }
    return false;
  }
} // namespace semver::detail

// True if rs admits a version and v is above all of them (node-semver gtr). Versions beyond the types count.
template <typename V1, typename V2, typename V3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool gtr(const version<V1, V2, V3>& v, const range_set<R1, R2, R3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  return !detail::admits_from<true>(rs, v, policy) && detail::admits_from<true>(rs, version<V1, V2, V3>{V1{}, V2{}, V3{}, "0"}, policy);
}

// True if rs admits a version and v is below all of them (node-semver ltr). Versions beyond the types count.
template <typename V1, typename V2, typename V3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool ltr(const version<V1, V2, V3>& v, const range_set<R1, R2, R3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  return !detail::admits_from<false>(rs, v, policy) && detail::admits_from<true>(rs, version<V1, V2, V3>{V1{}, V2{}, V3{}, "0"}, policy);
}

// True if dom matches every version sub matches (node-semver subset, but across all OR branches of dom).
// Versions beyond the types count. A sub that matches nothing is a subset of any range.
template <typename S1, typename S2, typename S3, typename D1, typename D2, typename D3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool subset(const range_set<S1, S2, S3>& sub, const range_set<D1, D2, D3>& dom, prerelease_policy policy = prerelease_policy::exclude) {
  using I1 = detail::wider_t<S1, D1>;
  using I2 = detail::wider_t<S2, D2>;
  using I3 = detail::wider_t<S3, D3>;

  const auto& dom_branches = detail::range_set_access::branches(dom);
  bool dom_unbounded = false;
  for (const auto& dom_branch : dom_branches) {
    if (!detail::has_upper_bound(dom_branch))
      dom_unbounded = true;
  }

  for (const auto& branch : detail::range_set_access::branches(sub)) {
    // A branch with only lower bounds matches releases above every bound of dom.
    if (!dom_unbounded && !detail::has_upper_bound(branch))
      return false;

    // The first version that branch matches and dom does not is a candidate of either range.
    const auto escapes = [&](const version<I1, I2, I3>& candidate) {
      if (branch.contains(candidate, policy) && !dom.contains(candidate, policy))
        return true;

      // All releases with a patch above the stored type compare alike with every bound of both ranges.
      if (candidate.patch() != (std::numeric_limits<I3>::max)() || !detail::contains_above_patch(branch, candidate.major(), candidate.minor()))
        return false;
      for (const auto& dom_branch : dom_branches) {
        if (detail::contains_above_patch(dom_branch, candidate.major(), candidate.minor()))
          return false;
      }
      return true;
    };

    if (escapes(version<I1, I2, I3>{I1{}, I2{}, I3{}}) || escapes(version<I1, I2, I3>{I1{}, I2{}, I3{}, "0"}) ||
        detail::visit_branch_candidates<I1, I2, I3>(branch, escapes))
      return false;
    for (const auto& dom_branch : dom_branches) {
      if (detail::visit_branch_candidates<I1, I2, I3>(dom_branch, escapes))
        return false;
    }
  }
  return true;
}

namespace detail {
  // Bumps the last numeric identifier (any length) or appends .0: alpha.1.b gives alpha.2.b, alpha gives alpha.0.
  SEMVER_CONSTEXPR_CORE void increment_prerelease_tag(std::string& tag) {
    for (auto end = tag.size();;) {
      const auto dot_pos = tag.rfind('.', end - 1);
      const auto start = (dot_pos == std::string::npos) ? 0 : dot_pos + 1;
      if (is_numeric_identifier(std::string_view{tag}.substr(start, end - start))) {
        auto digit_pos = end;
        while (digit_pos > start && tag[digit_pos - 1] == '9') {
          tag[digit_pos - 1] = '0';
          --digit_pos;
        }
        if (digit_pos == start) {
          tag.insert(start, 1, '1');
        } else {
          ++tag[digit_pos - 1];
        }
        return;
      }
      if (dot_pos == std::string::npos)
        break;
      end = dot_pos;
    }
    tag += ".0";
  }

  // True if the identifiers of prefix begin tag: "alpha" begins "alpha.1", but not "alphabet".
  constexpr bool starts_with_identifiers(std::string_view tag, std::string_view prefix) noexcept {
    return tag.substr(0, prefix.size()) == prefix && (tag.size() == prefix.size() || tag[prefix.size()] == '.');
  }
} // namespace semver::detail

// nullopt for an unsupported change, overflow, an invalid tag, a tag with major/minor/patch, or no increase.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> inc(const version<I1, I2, I3>& v, version_change change, std::string_view pre = {}) {
  if (!pre.empty() && (change == version_change::major || change == version_change::minor || change == version_change::patch))
    return std::nullopt;

  // As node-semver, a prerelease with zero lower components is released, not bumped: 1.2.0-rc minor gives 1.2.0.
  if (!v.prerelease_tag().empty() && (change == version_change::patch || (change == version_change::minor && v.patch() == I3{}) ||
                                      (change == version_change::major && v.minor() == I2{} && v.patch() == I3{})))
    return version<I1, I2, I3>{v.major(), v.minor(), v.patch()};

  version<I1, I2, I3> base;
  switch (change) {
    case version_change::major:
    case version_change::premajor:
      if (v.major() == (std::numeric_limits<I1>::max)())
        return std::nullopt;

      base = v.bump_major();
      break;
    case version_change::minor:
    case version_change::preminor:
      if (v.minor() == (std::numeric_limits<I2>::max)())
        return std::nullopt;

      base = v.bump_minor();
      break;
    case version_change::patch:
    case version_change::prepatch:
      if (v.patch() == (std::numeric_limits<I3>::max)())
        return std::nullopt;

      base = v.bump_patch();
      break;
    case version_change::prerelease:
      if (v.prerelease_tag().empty()) {
        if (v.patch() == (std::numeric_limits<I3>::max)())
          return std::nullopt;

        base = v.bump_patch();
      } else {
        base = version<I1, I2, I3>{v.major(), v.minor(), v.patch()};
      }
      break;
    case version_change::none:
    default: return std::nullopt;
  }

  if (change == version_change::major || change == version_change::minor || change == version_change::patch)
    return base;

  if (!detail::validate_prerelease_tag(pre))
    return std::nullopt;

  // As node-semver: prerelease bumps the last number, other changes start at 0. A tag is kept if the result continues
  // it with a number (alpha.1 with alpha gives alpha.2), else <tag>.0. assign: see visit_bound_candidates.
  std::string tag;
  if (change == version_change::prerelease && !v.prerelease_tag().empty()) {
    tag.assign(v.prerelease_tag());
    detail::increment_prerelease_tag(tag);
  } else {
    tag.assign("0");
  }
  if (!pre.empty()) {
    const auto after = detail::starts_with_identifiers(tag, pre) && tag.size() > pre.size() ? std::string_view{tag}.substr(pre.size() + 1) : std::string_view{};
    if (!detail::is_numeric_identifier(after.substr(0, after.find('.')))) {
      tag.assign(pre);
      tag += ".0";
    }
  }

  // Unlike node-semver, a result that is not greater than v (1.2.3-beta with alpha) is rejected.
  version<I1, I2, I3> next{base.major(), base.minor(), base.patch(), std::string_view{tag}};
  if (!(v < next))
    return std::nullopt;

  return next;
}

// Returns iterator to the highest version in [first, last) satisfying rs, or last if none.
template <typename ForwardIt, typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES ForwardIt max_satisfying(ForwardIt first, ForwardIt last, const range_set<I1, I2, I3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  auto result = last;
  for (auto it = first; it != last; ++it) {
    if (rs.contains(*it, policy) && (result == last || *result < *it))
      result = it;
  }
  return result;
}

// Returns iterator to the lowest version in [first, last) satisfying rs, or last if none.
template <typename ForwardIt, typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES ForwardIt min_satisfying(ForwardIt first, ForwardIt last, const range_set<I1, I2, I3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  auto result = last;
  for (auto it = first; it != last; ++it) {
    if (rs.contains(*it, policy) && (result == last || *it < *result))
      result = it;
  }
  return result;
}

// Strips outer ASCII whitespace, one = and one v or V (whitespace allowed between), then parses strictly.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> clean(std::string_view str) {
  if (str.size() > max_input_length)
    return std::nullopt;

  detail::strip_version_prefixes(str);
  while (!str.empty() && detail::is_space(str.back()))
    str.remove_suffix(1);
  return try_parse<I1, I2, I3>(str);
}

inline const version<> library_version{SEMVER_VERSION_MAJOR, SEMVER_VERSION_MINOR, SEMVER_VERSION_PATCH};

namespace literals {
  // An invalid literal fails constant evaluation, and at run time it throws std::invalid_argument.
  [[nodiscard]] SEMVER_CONSTEXPR_CORE version<> operator""_semver(const char* str, std::size_t len) {
    const std::string_view text{str, len};
    version<> v;
    if (!parse(text, v))
      SEMVER_DETAIL_RAISE((std::invalid_argument{detail::error_text("semver: invalid semver literal", text, detail::version_parser::error_of<>(text))}), "semver: invalid semver literal");
    return v;
  }
} // namespace literals

} // namespace semver

// Keep only the public feature flags.
#undef SEMVER_DETAIL_THROW
#undef SEMVER_DETAIL_RAISE
#undef SEMVER_CONSTEXPR_CORE
#undef SEMVER_CONSTEXPR_OPTIONAL
#undef SEMVER_DETAIL_CONSTEXPR_MSVC2019
#undef SEMVER_CONSTEXPR_RANGES
#undef SEMVER_THREE_WAY_COMPARISON

namespace std {
  template <typename I1, typename I2, typename I3>
  struct hash<semver::version<I1, I2, I3>> {
    std::size_t operator()(const semver::version<I1, I2, I3>& v) const noexcept {
      // Ignores build metadata (§10). Components hash as uint64_t, so equal versions of any types hash equally.
#if SIZE_MAX > UINT32_MAX
      static constexpr auto hash_combine_constant = std::size_t{0x9e3779b97f4a7c15ULL};
#else
      static constexpr auto hash_combine_constant = std::size_t{0x9e3779b9U};
#endif
      static constexpr auto hash_combine = [](std::size_t seed, std::size_t value) noexcept -> std::size_t {
        return seed ^ (value + hash_combine_constant + (seed << 6) + (seed >> 2));
      };
      auto h = std::hash<std::uint64_t>{}(v.major());
      h = hash_combine(h, std::hash<std::uint64_t>{}(v.minor()));
      h = hash_combine(h, std::hash<std::uint64_t>{}(v.patch()));
      h = hash_combine(h, std::hash<std::string_view>{}(v.prerelease_tag()));
      return h;
    }
  };
} // namespace std

#if defined(__cpp_lib_format) && __cpp_lib_format >= 201907L
namespace std {
  template <typename I1, typename I2, typename I3>
  struct formatter<semver::version<I1, I2, I3>> : formatter<string_view> {
    template <typename FormatContext>
    auto format(const semver::version<I1, I2, I3>& v, FormatContext& ctx) const {
      const auto s = v.to_string();
      return formatter<string_view>::format(s, ctx);
    }
  };

  template <typename I1, typename I2, typename I3>
  struct formatter<semver::range_set<I1, I2, I3>> : formatter<string_view> {
    template <typename FormatContext>
    auto format(const semver::range_set<I1, I2, I3>& rs, FormatContext& ctx) const {
      const auto s = rs.to_string();
      return formatter<string_view>::format(s, ctx);
    }
  };
} // namespace std
#endif

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif

#endif // NEARGYE_SEMANTIC_VERSIONING_HPP
