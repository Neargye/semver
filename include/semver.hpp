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

// The STL declares constexpr optional and vector, but MSVC 2019 and clang-cl cannot evaluate all of the library: flags 0, keyword kept as in 1.0.x.
#if SEMVER_HAS_CONSTEXPR_CORE && defined(__cpp_lib_optional) && __cpp_lib_optional >= 202106L && ((defined(__clang__) && defined(_MSVC_STL_VERSION)) || (defined(_MSC_VER) && !defined(__clang__) && _MSC_VER < 1930))
#  define SEMVER_DETAIL_CONSTEXPR_PARTIAL 1
#else
#  define SEMVER_DETAIL_CONSTEXPR_PARTIAL 0
#endif

#if SEMVER_HAS_CONSTEXPR_CORE && defined(__cpp_lib_optional) && __cpp_lib_optional >= 202106L && !SEMVER_DETAIL_CONSTEXPR_PARTIAL
#  define SEMVER_HAS_CONSTEXPR_OPTIONAL 1
#  define SEMVER_CONSTEXPR_OPTIONAL constexpr
#else
#  define SEMVER_HAS_CONSTEXPR_OPTIONAL 0
#  if SEMVER_DETAIL_CONSTEXPR_PARTIAL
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
// MSVC 2019, clang-cl, and libstdc++ debug mode keep the keyword, so constexpr callers still compile.
#  if (SEMVER_DETAIL_CONSTEXPR_PARTIAL || (SEMVER_HAS_CONSTEXPR_OPTIONAL && defined(__GLIBCXX__) && defined(_GLIBCXX_DEBUG))) && defined(__cpp_lib_constexpr_vector) && __cpp_lib_constexpr_vector >= 201907L
#    define SEMVER_CONSTEXPR_RANGES constexpr
#  else
#    define SEMVER_CONSTEXPR_RANGES inline
#  endif
#endif

#define SEMVER_HAS_CONSTEXPR SEMVER_HAS_CONSTEXPR_RANGES

// Native MSVC and older GCC/libstdc++ have consteval return limitations.
#if defined(__cpp_consteval) && __cpp_consteval >= 201811L && SEMVER_HAS_CONSTEXPR_CORE && (!defined(_MSC_VER) || defined(__clang__)) && !(defined(__GLIBCXX__) && !defined(__clang__) && (!defined(__GNUC__) || __GNUC__ < 14 || !defined(_GLIBCXX_RELEASE) || _GLIBCXX_RELEASE < 14))
#  define SEMVER_HAS_CONSTEVAL_LITERAL 1
#else
#  define SEMVER_HAS_CONSTEVAL_LITERAL 0
#endif

// SEMVER_THROW(msg) must be valid in a constexpr function and must never return.
#if defined(SEMVER_THROW)
#  define SEMVER_DETAIL_RAISE(exception, msg) do { SEMVER_THROW(msg); } while (false)
#elif (defined(__cpp_exceptions) || (defined(_MSC_VER) && !defined(__clang__))) && !defined(SEMVER_NOEXCEPTION) // cl also throws without /EH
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

  inline constexpr std::size_t max_input_length = SEMVER_MAX_INPUT_LENGTH;

  enum class parse_error : std::uint8_t {
    none,
    empty_input,         // also a range of whitespace only
    input_too_long,
    unexpected_end,
    invalid_character,
    leading_zero,
    empty_identifier,
    overflow,            // a number or a range bound
    missing_whitespace,
    unsupported_term,
    invalid_hyphen_range // >=1 - 2, 1 2 - 3, 1 - 2 - 3
  };

  enum class parse_hint : std::uint8_t {
    none,
    use_clean,
    use_coerce,
    wider_type,
    input_limit
  };

  struct parse_diagnostic {
    std::size_t position = 0; // byte offset, past the text when valid
    parse_error reason = parse_error::none;
    parse_hint hint = parse_hint::none;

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

    inline std::string error_text(std::string_view what, std::string_view input, const parse_diagnostic& d) {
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
      text += std::to_string(d.position);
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

    // Without Write only counts. Otherwise out must have the counted size. GCC 9 needs the maybe_unused.
    template <bool Write>
    struct text_writer {
      char* out = nullptr;
      std::size_t size = 0;

      constexpr void put([[maybe_unused]] char c) noexcept {
        if constexpr (Write)
          *out++ = c;
        else
          ++size;
      }

      constexpr void put(std::string_view s) noexcept {
        if constexpr (Write) {
          auto* p = out; // not out itself: a char write may alias it
          for (const char c : s)
            *p++ = c;
          out = p;
        } else {
          size += s.size();
        }
      }

      template <typename Int>
      constexpr void put_number(Int n) noexcept {
        std::size_t digits = 1;
        for (auto rest = n; rest >= 10; rest /= 10)
          ++digits;
        if constexpr (Write) {
          out += digits;
          auto* p = out;
          do {
            *--p = static_cast<char>('0' + n % 10);
            n /= 10;
          } while (n != 0);
        } else {
          size += digits;
        }
      }
    };

    template <typename T>
    SEMVER_CONSTEXPR_CORE std::string make_text(const T& value) {
      text_writer<false> count;
      put_text(count, value);
      std::string result;
      result.resize(count.size);
      text_writer<true> out{result.data()};
      put_text(out, value);
      return result;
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
      std::size_t end = 0; // the start position when there are no digits
      std::uint64_t value = 0;
      std::size_t overflow_at = npos; // does not fit std::uint64_t
    };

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
          result.overflow_at = pos;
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
      std::size_t valid_end = 0;
      std::size_t error_at = npos;
      parse_error reason = parse_error::none;
    };

    constexpr tag_scan scan_tag(std::string_view text, std::size_t pos, bool reject_numeric_leading_zero) noexcept {
      tag_scan result{pos, npos};
      for (;;) {
        const auto start = pos;
        while (pos < text.size() && is_identifier_char(text[pos]))
          ++pos;
        if (pos == start) {
          result.error_at = start;
          result.reason = parse_error::empty_identifier;
          return result;
        }

        if (reject_numeric_leading_zero && pos - start > 1 && text[start] == '0' && is_numeric_identifier(text.substr(start, pos - start))) {
          result.valid_end = start + 1; // Only the leading zero is a valid prefix.
          result.error_at = start;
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
      return scan.error_at == npos && scan.valid_end == tag.size();
    }

    constexpr bool validate_prerelease_tag(std::string_view tag) noexcept {
      return validate_identifiers(tag, true);
    }

    constexpr bool validate_build_metadata(std::string_view tag) noexcept {
      return validate_identifiers(tag, false);
    }

    struct version_scan {
      number_scan core[3] = {};
      std::size_t components = 0;
      text_span prerelease = {};  // without '-'
      text_span build = {};       // without '+'
      std::size_t prefix_end = 0; // longest valid version, 0 if none
      std::size_t error_at = npos;
      parse_error reason = parse_error::none;
    };

    // A digit can follow a number only after a single 0, which ends the number.
    constexpr parse_error unexpected_at(std::string_view text, std::size_t pos) noexcept {
      if (pos >= text.size())
        return parse_error::unexpected_end;
      return is_digit(text[pos]) ? parse_error::leading_zero : parse_error::invalid_character;
    }

    constexpr void scan_tags(std::string_view text, version_scan& scan) noexcept {
      if (scan.prefix_end < text.size() && text[scan.prefix_end] == '-') {
        const auto first = scan.prefix_end + 1;
        const auto tag = scan_tag(text, first, true);
        if (tag.valid_end > first) {
          scan.prerelease = text_span{first, tag.valid_end};
          scan.prefix_end = tag.valid_end;
        }
        if (tag.error_at != npos) {
          scan.error_at = tag.error_at;
          scan.reason = tag.reason;
          return;
        }
      }

      if (scan.prefix_end < text.size() && text[scan.prefix_end] == '+') {
        const auto first = scan.prefix_end + 1;
        const auto tag = scan_tag(text, first, false);
        if (tag.valid_end > first) {
          scan.build = text_span{first, tag.valid_end};
          scan.prefix_end = tag.valid_end;
        }
        scan.error_at = tag.error_at;
        scan.reason = tag.reason;
      }
    }

    constexpr version_scan scan_version(std::string_view text) noexcept {
      version_scan result;
      std::size_t pos = 0;
      for (std::size_t i = 0; i < 3; ++i) {
        if (i > 0) {
          if (pos >= text.size() || text[pos] != '.') {
            result.error_at = pos;
            result.reason = unexpected_at(text, pos);
            return result;
          }
          ++pos;
        }

        result.core[i] = scan_number(text, pos);
        if (result.core[i].end == pos) {
          result.error_at = pos;
          result.reason = unexpected_at(text, pos);
          return result;
        }
        result.components = i + 1;
        pos = result.core[i].end;
      }

      result.prefix_end = pos;
      scan_tags(text, result);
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

    template<typename R, typename T>
    constexpr bool number_in_range(T t) noexcept {
      return !cmp_less(t, (std::numeric_limits<R>::min)()) && !cmp_less((std::numeric_limits<R>::max)(), t);
    }

    template <typename R1, typename R2, typename R3, typename T1, typename T2, typename T3>
    constexpr bool version_components_in_range(T1 major, T2 minor, T3 patch) noexcept {
      return number_in_range<R1>(major) && number_in_range<R2>(minor) && number_in_range<R3>(patch);
    }

    // Returns npos, or the position of the digit that overflows.
    template <typename Int>
    constexpr std::size_t convert_number(const number_scan& number, Int& out) noexcept {
      if (number.overflow_at != npos)
        return number.overflow_at;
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

    struct version_access;
  }

  template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
#if defined(__cpp_concepts) && __cpp_concepts >= 201907L
    requires detail::are_component_types_v<I1, I2, I3>
#endif
  class version {
    static_assert(detail::is_component_type_v<I1>, "semver: I1 must be an unsigned integral type");
    static_assert(detail::is_component_type_v<I2>, "semver: I2 must be an unsigned integral type");
    static_assert(detail::is_component_type_v<I3>, "semver: I3 must be an unsigned integral type");

    friend struct detail::version_access;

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

    // bump_* clear the prerelease and build metadata, and throw on overflow.
    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> bump_major() const {
      if (major_ == (std::numeric_limits<I1>::max)()) {
        SEMVER_DETAIL_THROW(std::overflow_error, "semver: bump_major overflow");
      }
      return version<I1, I2, I3>{static_cast<I1>(major_ + I1{1}), I2{}, I3{}};
    }
    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> bump_minor() const {
      if (minor_ == (std::numeric_limits<I2>::max)()) {
        SEMVER_DETAIL_THROW(std::overflow_error, "semver: bump_minor overflow");
      }
      return version<I1, I2, I3>{major_, static_cast<I2>(minor_ + I2{1}), I3{}};
    }
    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> bump_patch() const {
      if (patch_ == (std::numeric_limits<I3>::max)()) {
        SEMVER_DETAIL_THROW(std::overflow_error, "semver: bump_patch overflow");
      }
      return version<I1, I2, I3>{major_, minor_, static_cast<I3>(patch_ + I3{1})};
    }

    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> without_prerelease() const {
      return version<I1, I2, I3>{major_, minor_, patch_, {}, build_metadata_};
    }

    [[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> without_build_metadata() const {
      return version<I1, I2, I3>{major_, minor_, patch_, prerelease_tag_};
    }

    [[nodiscard]] SEMVER_CONSTEXPR_CORE std::string_view prerelease_tag() const noexcept { return prerelease_tag_; }
    [[nodiscard]] SEMVER_CONSTEXPR_CORE std::string_view build_metadata() const noexcept { return build_metadata_; }

    [[nodiscard]] SEMVER_CONSTEXPR_CORE bool is_prerelease()      const noexcept { return !prerelease_tag_.empty(); }
    [[nodiscard]] SEMVER_CONSTEXPR_CORE bool has_build_metadata() const noexcept { return !build_metadata_.empty(); }

    [[nodiscard]] SEMVER_CONSTEXPR_CORE std::string to_string() const { return detail::make_text(*this); }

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

  template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1, typename T1, typename T2, typename T3, detail::enable_if_component_sources_t<T1, T2, T3> = 0>
  [[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> try_make(T1 major, T2 minor, T3 patch, std::string_view prerelease = {}, std::string_view build = {}) {
    if (!detail::version_components_in_range<I1, I2, I3>(major, minor, patch) || !detail::validate_prerelease_tag(prerelease) || !detail::validate_build_metadata(build))
      return std::nullopt;

    return version<I1, I2, I3>{static_cast<I1>(major), static_cast<I2>(minor), static_cast<I3>(patch), prerelease, build};
  }

  struct from_chars_result {
    const char* ptr;
    std::errc ec;

    [[nodiscard]] explicit constexpr operator bool() const noexcept { return ec == std::errc{}; }
  };

  struct to_chars_result {
    char* ptr;
    std::errc ec;

    [[nodiscard]] explicit constexpr operator bool() const noexcept { return ec == std::errc{}; }
  };

  enum class prerelease_policy : std::uint8_t {
    exclude, // a prerelease matches only a comparator with a prerelease on the same M.m.p
    include  // disables the prerelease filter
  };

  enum class coerce_mode : std::uint8_t {
    start, // at the start of the text, after whitespace and = or v prefixes
    search // at each number in the text, until one gives a version that fits the component types
  };

  enum class version_change : std::uint8_t {
    none,
    major,
    minor,
    patch,
    premajor,
    preminor,
    prepatch,
    prerelease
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

constexpr void trim_version(std::string_view& str) noexcept {
  strip_version_prefixes(str);
  while (!str.empty() && is_space(str.back()))
    str.remove_suffix(1);
}

constexpr int compare_lexicographically(std::string_view lhs, std::string_view rhs) noexcept {
  const auto result = lhs.compare(rhs);
  return result < 0 ? -1 : result > 0 ? 1 : 0;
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
  explicit constexpr cursor(std::string_view text) noexcept : text_{text} {}

  [[nodiscard]] constexpr bool has(std::size_t offset = 0) const noexcept {
    return offset < text_.size() - current_;
  }

  [[nodiscard]] constexpr char peek(std::size_t offset = 0) const noexcept {
    assert(has(offset) && "semver parser cursor read past end of input");
    return text_[current_ + offset];
  }

  [[nodiscard]] constexpr const char* ptr() const noexcept { return text_.data() + current_; }

  [[nodiscard]] constexpr std::string_view rest() const noexcept { return text_.substr(current_); }

  constexpr void skip(std::size_t count) noexcept {
    assert(count <= text_.size() - current_ && "semver parser cursor skip past end of input");
    current_ += count;
  }

  constexpr bool consume(char c) noexcept {
    if (!has() || peek() != c)
      return false;

    ++current_;
    return true;
  }

  constexpr bool consume(std::string_view text) noexcept {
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
  std::size_t end = 0; // not find: GCC 9 to 15 cannot evaluate it on the tag of a temporary version
  while (end < tag.size() && tag[end] != '.')
    ++end;
  const auto id = tag.substr(0, end);
  tag.remove_prefix(end == tag.size() ? end : end + 1);
  return id;
}

// Empty means a release.
constexpr int compare_tags(std::string_view lhs, std::string_view rhs) noexcept {
  if (lhs.empty() != rhs.empty())
    return lhs.empty() ? 1 : -1;

  while (!lhs.empty() && !rhs.empty()) {
    const auto lhs_id = next_identifier(lhs);
    const auto rhs_id = next_identifier(rhs);
    const auto numeric = is_numeric_identifier(lhs_id);
    if (numeric != is_numeric_identifier(rhs_id))
      return numeric ? -1 : 1;
    // Numbers have no leading zeros here.
    if (numeric && lhs_id.size() != rhs_id.size())
      return lhs_id.size() < rhs_id.size() ? -1 : 1;
    if (const auto comparison = compare_lexicographically(lhs_id, rhs_id); comparison != 0)
      return comparison;
  }
  return lhs.empty() == rhs.empty() ? 0 : lhs.empty() ? -1 : 1;
}

// C++17 cannot assign std::optional in a constant expression.
struct partial_component {
  std::uint64_t value = 0;
  bool present = false;
};

struct partial_version {
  partial_component major, minor, patch;
  std::string_view prerelease;

  constexpr bool is_partial() const noexcept {
    return !major.present || !minor.present || !patch.present;
  }
};

template <typename I1, typename I2, typename I3>
struct version_core {
  I1 major{};
  I2 minor{};
  I3 patch{};
  std::size_t overflow_at = npos;

  constexpr version_core() noexcept = default;
  explicit constexpr version_core(const version_scan& scan) noexcept {
    if (scan.components > 0)
      overflow_at = convert_number(scan.core[0], major);
    if (scan.components > 1 && overflow_at == npos)
      overflow_at = convert_number(scan.core[1], minor);
    if (scan.components > 2 && overflow_at == npos)
      overflow_at = convert_number(scan.core[2], patch);
  }
};

// Clang cannot constant-evaluate a function template defined after its first use: keep the order of the templates below.
template <typename Core>
constexpr parse_diagnostic find_error(std::string_view text, const version_scan& scan, const Core& core) noexcept {
  if (core.overflow_at != npos)
    return {core.overflow_at, parse_error::overflow};
  if (scan.error_at != npos)
    return {scan.error_at, scan.reason};
  if (scan.prefix_end != text.size())
    return {scan.prefix_end, unexpected_at(text, scan.prefix_end)};
  return {text.size(), parse_error::none};
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
constexpr parse_diagnostic find_error(std::string_view text) noexcept {
  if (text.size() > max_input_length)
    return {0, parse_error::input_too_long};
  if (text.empty())
    return {0, parse_error::empty_input};

  const auto scan = scan_version(text);
  return find_error(text, scan, version_core<I1, I2, I3>{scan});
}

struct version_access {
  // text may alias the build metadata of out: copy the prerelease before writing the build metadata.
  template <typename I1, typename I2, typename I3>
  static SEMVER_CONSTEXPR_CORE void assign(version<I1, I2, I3>& out, std::string_view text, const version_scan& scan, const version_core<I1, I2, I3>& core) {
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
    out.major_ = core.major;
    out.minor_ = core.minor;
    out.patch_ = core.patch;
  }
};

// Text for coerce: one to three numbers, also with leading zeros, then tags.
// With search, a minor or patch that does not fit ends the version, as in node-semver.
template <typename I1, typename I2, typename I3>
struct loose_version {
  version_core<I1, I2, I3> core;
  std::size_t core_end = 0; // 0 when there is no version
  version_scan tags;

  constexpr loose_version(std::string_view text, bool search) noexcept {
    if (read(text, core.major, search) && read(text, core.minor, search))
      read(text, core.patch, search);
    tags.prefix_end = core_end;
    scan_tags(text, tags);
  }

  // coerce drops the tags unless they are valid up to the end of the text.
  constexpr bool keeps_tags(std::string_view text) const noexcept {
    return tags.error_at == npos && tags.prefix_end == text.size();
  }

private:
  template <typename Int>
  constexpr bool read(std::string_view text, Int& out, bool search) noexcept {
    auto pos = core_end;
    if (pos > 0 && (pos >= text.size() || text[pos++] != '.'))
      return false;
    while (pos + 1 < text.size() && text[pos] == '0' && is_digit(text[pos + 1]))
      ++pos;
    const auto number = scan_number(text, pos);
    if (number.end == pos)
      return false;
    if (convert_number(number, out) != npos) {
      if (!search)
        core_end = 0;
      return false;
    }
    core_end = number.end;
    return true;
  }
};

template <typename I1, typename I2, typename I3>
constexpr parse_hint hint_for(std::string_view text, const parse_diagnostic& error) noexcept {
  if (error.reason == parse_error::input_too_long)
    return parse_hint::input_limit;
  if (error.reason == parse_error::overflow)
    return find_error<std::uint64_t>(text).reason == parse_error::none ? parse_hint::wider_type : parse_hint::none;

  auto rest = text;
  trim_version(rest);
  auto rest_error = error;
  if (rest.size() != text.size()) {
    rest_error = find_error<I1, I2, I3>(rest);
    if (rest_error.reason == parse_error::none)
      return parse_hint::use_clean;
  }
  if (rest.empty() || !is_digit(rest.front()) || rest_error.reason == parse_error::overflow)
    return parse_hint::none;
  const loose_version<I1, I2, I3> coerced{rest, false};
  if (coerced.core_end == 0)
    return parse_hint::none;

  // Numbers, dots, and whole wildcards, as in 1.2.x.
  std::size_t dotted_end = 0;
  while (dotted_end < rest.size() &&
         (is_digit(rest[dotted_end]) || rest[dotted_end] == '.' ||
          (is_wildcard(rest[dotted_end]) && rest[dotted_end - 1] == '.' && (dotted_end + 1 == rest.size() || rest[dotted_end + 1] == '.'))))
    ++dotted_end;

  if (rest_error.position > dotted_end)
    return parse_hint::none;

  if (dotted_end == rest.size())
    return parse_hint::use_coerce;

  // coerce would silently drop other text, such as rc1 in 1.2.3rc1, and a tag before whitespace.
  return coerced.core_end == dotted_end && coerced.keeps_tags(rest) && !is_space(text.back()) ? parse_hint::use_coerce : parse_hint::none;
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
SEMVER_CONSTEXPR_CORE int compare_core(const version<L1, L2, L3>& v, R1 major, R2 minor, R3 patch) noexcept {
  if (v.major() != major)
    return v.major() < major ? -1 : 1;
  if (v.minor() != minor)
    return v.minor() < minor ? -1 : 1;
  return v.patch() < patch ? -1 : v.patch() != patch ? 1 : 0;
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
SEMVER_CONSTEXPR_CORE int compare_parsed(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  const auto core = compare_core(lhs, rhs.major(), rhs.minor(), rhs.patch());
  return core != 0 ? core : compare_tags(lhs.prerelease_tag(), rhs.prerelease_tag());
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

// On error, output is unchanged.
template <typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE from_chars_result parse(std::string_view str, version<I1, I2, I3>& output) {
  if (str.size() > max_input_length)
    return detail::failure(str.data(), std::errc::value_too_large);

  const auto scan = detail::scan_version(str);
  const detail::version_core<I1, I2, I3> core{scan};
  if (const auto error = detail::find_error(str, scan, core); error.reason != parse_error::none)
    return detail::failure(str.data() + error.position, error.code());

  detail::version_access::assign(output, str, scan, core);
  return detail::success(str.data() + str.size());
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_CORE from_chars_result from_chars(const char* first, const char* last, version<I1, I2, I3>& v) {
  if (!first || !last || last < first)
    return detail::failure(first, std::errc::invalid_argument);

  const auto len = static_cast<std::size_t>(last - first);
  if (len > max_input_length)
    return detail::failure(first, std::errc::value_too_large);

  const std::string_view text{first, len};
  const auto scan = detail::scan_version(text);
  if (scan.prefix_end == 0)
    return detail::failure(first);

  // A component that does not fit fails at the end of the valid prefix.
  const detail::version_core<I1, I2, I3> core{scan};
  if (core.overflow_at != detail::npos)
    return detail::failure(first + scan.prefix_end, std::errc::result_out_of_range);

  detail::version_access::assign(v, text, scan, core);
  return detail::success(first + scan.prefix_end);
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_CORE bool valid(std::string_view str) {
  static_assert(detail::are_component_types_v<I1, I2, I3>, "semver: I1, I2, and I3 must be unsigned integral types");
  return detail::find_error<I1, I2, I3>(str).reason == parse_error::none;
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_CORE parse_diagnostic diagnose(std::string_view str) noexcept {
  static_assert(detail::are_component_types_v<I1, I2, I3>, "semver: I1, I2, and I3 must be unsigned integral types");
  auto diagnostic = detail::find_error<I1, I2, I3>(str);
  if (diagnostic.reason != parse_error::none)
    diagnostic.hint = detail::hint_for<I1, I2, I3>(str, diagnostic);
  return diagnostic;
}

namespace detail {
  template <bool Write, typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_CORE void put_text(text_writer<Write>& out, const version<I1, I2, I3>& v) noexcept {
    out.put_number(v.major());
    out.put('.');
    out.put_number(v.minor());
    out.put('.');
    out.put_number(v.patch());
    if (v.is_prerelease()) {
      out.put('-');
      out.put(v.prerelease_tag());
    }
    if (v.has_build_metadata()) {
      out.put('+');
      out.put(v.build_metadata());
    }
  }

  template <typename T>
  constexpr to_chars_result write_text(char* first, char* last, const T& value) noexcept {
    text_writer<false> count;
    put_text(count, value);
    if (!first || !last || last < first || static_cast<std::size_t>(last - first) < count.size)
      return failure(last);

    text_writer<true> out{first};
    put_text(out, value);
    return success(out.out);
  }
} // namespace semver::detail

template <typename I1, typename I2, typename I3>
[[nodiscard]] constexpr to_chars_result to_chars(char* first, char* last, const version<I1, I2, I3>& v) noexcept {
  return detail::write_text(first, last, v);
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> try_parse(std::string_view str) {
  version<I1, I2, I3> v;
  if (parse(str, v))
    return v;

  return std::nullopt;
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_CORE version<I1, I2, I3> from_string(std::string_view str) {
  version<I1, I2, I3> v;
  if (const auto res = parse(str, v); !res)
    SEMVER_DETAIL_RAISE((std::system_error{std::make_error_code(res.ec), detail::error_text("semver: invalid version", str, diagnose<I1, I2, I3>(str))}), "semver: invalid version");

  return v;
}

namespace detail {
  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> coerce_at(std::string_view str, bool search) {
    const loose_version<I1, I2, I3> loose{str, search};
    if (loose.core_end == 0)
      return std::nullopt;

    version<I1, I2, I3> result{loose.core.major, loose.core.minor, loose.core.patch};
    if (loose.keeps_tags(str))
      version_access::assign(result, str, loose.tags, loose.core);
    return result;
  }
} // namespace semver::detail

// Accepts =/v prefixes, missing components, and leading zeros.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> coerce(std::string_view str) {
  if (str.size() > max_input_length)
    return std::nullopt;

  detail::strip_version_prefixes(str);
  if (str.empty() || !detail::is_digit(str.front()))
    return std::nullopt;

  return detail::coerce_at<I1, I2, I3>(str, false);
}

// search skips a major that does not fit, as node-semver skips numbers over 16 digits.
// Mode is a template parameter so that coerce<> still names one function, as in 1.0.x: std::transform(first, last, out, coerce<>).
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1, typename Mode, std::enable_if_t<std::is_same_v<Mode, coerce_mode>, int> = 0>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> coerce(std::string_view str, Mode mode) {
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

template <typename Traits, typename I1, typename I2, typename I3>
std::basic_ostream<char, Traits>& operator<<(std::basic_ostream<char, Traits>& os, const version<I1, I2, I3>& v) {
  return os << v.to_string().c_str();
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE int compare_with_build(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  const auto c = detail::compare_parsed(lhs, rhs);
  if (c != 0)
    return c;

  return detail::compare_lexicographically(lhs.build_metadata(), rhs.build_metadata());
}

// The argument order does not matter.
template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_CORE version_change diff(const version<L1, L2, L3>& lhs, const version<R1, R2, R3>& rhs) noexcept {
  const auto cmp = detail::compare_parsed(lhs, rhs);
  if (cmp == 0)
    return version_change::none;

  const auto pre = cmp > 0 ? lhs.is_prerelease() : rhs.is_prerelease();
  if (lhs.major() != rhs.major())
    return pre ? version_change::premajor : version_change::major;

  if (lhs.minor() != rhs.minor())
    return pre ? version_change::preminor : version_change::minor;

  if (lhs.patch() != rhs.patch())
    return pre ? version_change::prepatch : version_change::patch;

  return version_change::prerelease;
}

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
    SEMVER_CONSTEXPR_CORE range_comparator(I1 maj, I2 min_, I3 pat, std::string_view prerelease, range_operator operation, bool include_from_zero) : bound(maj, min_, pat, prerelease), op(operation), from_zero(include_from_zero) {}

    version<I1, I2, I3> bound;
    range_operator op;
    bool from_zero; // the bound starts at -0 under prerelease_policy::include
  };

  // One || branch: comparators joined by AND.
  template <typename I1, typename I2, typename I3>
  using range_branch = std::vector<range_comparator<I1, I2, I3>>;

  // The components are already checked against I1, I2, I3.
  template <typename I1, typename I2, typename I3>
  struct comparator_builder {
    range_branch<I1, I2, I3>& out;

    SEMVER_CONSTEXPR_RANGES void operator()(std::uint64_t maj, std::uint64_t min_, std::uint64_t pat, std::string_view prerelease, range_operator op, bool include_prerelease_from_zero) {
      if (out.empty())
        out.reserve(2);
      out.emplace_back(static_cast<I1>(maj), static_cast<I2>(min_), static_cast<I3>(pat), prerelease, op, include_prerelease_from_zero);
    }
  };

  struct comparator_discarder {
    constexpr void operator()(std::uint64_t, std::uint64_t, std::uint64_t, std::string_view, range_operator, bool) const noexcept {}
  };

  // Sets admits: under exclude, a prerelease needs a comparator with a prerelease of the same M.m.p in its branch.
  template <typename V, typename R1, typename R2, typename R3>
  SEMVER_CONSTEXPR_CORE bool comparator_matches(const V& v, prerelease_policy policy, bool& admits, R1 maj, R2 min_, R3 pat, std::string_view prerelease, range_operator op, bool from_zero) noexcept {
    auto comparison = compare_core(v, maj, min_, pat);
    if (comparison == 0) {
      if (op != range_operator::not_equal && !prerelease.empty())
        admits = true;
      comparison = compare_tags(v.prerelease_tag(), policy == prerelease_policy::include && from_zero ? std::string_view{"0"} : prerelease);
    }
    return operator_matches(op, comparison);
  }

  template <typename V>
  struct branch_matcher {
    const V& value;
    prerelease_policy policy;
    bool match = true;
    bool admits = false;

    SEMVER_CONSTEXPR_CORE void operator()(std::uint64_t maj, std::uint64_t min_, std::uint64_t pat, std::string_view prerelease, range_operator op, bool from_zero) noexcept {
      match = match && comparator_matches(value, policy, admits, maj, min_, pat, prerelease, op, from_zero);
    }

    SEMVER_CONSTEXPR_CORE bool result() const noexcept {
      return match && (admits || policy == prerelease_policy::include || !value.is_prerelease());
    }
  };

  template <typename I1, typename I2, typename I3, typename V>
  SEMVER_CONSTEXPR_RANGES bool branch_contains(const range_branch<I1, I2, I3>& branch, const V& v, prerelease_policy policy) noexcept {
    bool admits = policy == prerelease_policy::include || !v.is_prerelease();
    for (const auto& c : branch) {
      if (!comparator_matches(v, policy, admits, c.bound.major(), c.bound.minor(), c.bound.patch(), c.bound.prerelease_tag(), c.op, c.from_zero))
        return false;
    }
    return admits;
  }

  template <typename I1, typename I2, typename I3, typename Sink>
  SEMVER_CONSTEXPR_RANGES bool push_comparator(std::uint64_t maj, std::uint64_t min_, std::uint64_t pat, std::string_view prerelease, range_operator op, Sink& sink, bool include_prerelease_from_zero = false) {
    if (!version_components_in_range<I1, I2, I3>(maj, min_, pat))
      return false;

    sink(maj, min_, pat, prerelease, op, include_prerelease_from_zero);
    return true;
  }

  enum class upper_component : std::uint8_t { major, minor, patch };

  template <typename L, typename R>
  using wider_t = std::conditional_t<(std::numeric_limits<L>::digits >= std::numeric_limits<R>::digits), L, R>;

  // Adds op with the next value of component: 1.2 gives <1.3.0-0 or >=1.3.0. Fails on overflow instead of carrying.
  // Only std::uint64_t needs a check here, push_comparator checks narrower types.
  template <typename I1, typename I2, typename I3, typename Sink>
  SEMVER_CONSTEXPR_RANGES bool push_next(const partial_version& pv, upper_component component, range_operator op, Sink& sink) {
    constexpr auto max = (std::numeric_limits<std::uint64_t>::max)();
    auto maj = pv.major.value;
    auto min_ = pv.minor.value;
    auto pat = pv.patch.value;
    if (component == upper_component::patch) {
      if (pat++ == max)
        return false;
    } else {
      pat = 0;
      if (component == upper_component::minor) {
        if (min_++ == max)
          return false;
      } else {
        min_ = 0;
        if (maj++ == max)
          return false;
      }
    }
    const bool is_upper = op == range_operator::less;
    return push_comparator<I1, I2, I3>(maj, min_, pat, is_upper ? "0" : "", op, sink, !is_upper);
  }

  // 1 ends before 2.0.0, 1.2 and 1.2.3 end before 1.3.0.
  constexpr upper_component line_component(const partial_version& pv) noexcept {
    return pv.minor.present ? upper_component::minor : upper_component::major;
  }

  constexpr upper_component caret_component(const partial_version& pv) noexcept {
    if (pv.major.value > 0 || !pv.minor.present)
      return upper_component::major;

    return pv.minor.value > 0 || !pv.patch.present ? upper_component::minor : upper_component::patch;
  }

  template <typename I1, typename I2, typename I3, typename Sink>
  SEMVER_CONSTEXPR_RANGES bool expand_to_next(const partial_version& pv, upper_component component, Sink& sink, bool from_zero) {
    return push_comparator<I1, I2, I3>(pv.major.value, pv.minor.value, pv.patch.value, pv.prerelease, range_operator::greater_or_equal, sink, from_zero) &&
           push_next<I1, I2, I3>(pv, component, range_operator::less, sink);
  }

  template <typename I1, typename I2, typename I3, typename Sink>
  SEMVER_CONSTEXPR_RANGES bool expand_comparator(const partial_version& pv, range_operator op, Sink& sink) {
    if (pv.is_partial()) {
      // A partial operand means its whole line: =1.2 is 1.2, <=1.2 is <1.3.0-0, and >1.2 is >=1.3.0.
      const auto component = line_component(pv);
      switch (op) {
      case range_operator::equal:
        return expand_to_next<I1, I2, I3>(pv, component, sink, true);
      case range_operator::less_or_equal:
        return push_next<I1, I2, I3>(pv, component, range_operator::less, sink);
      case range_operator::greater:
        return push_next<I1, I2, I3>(pv, component, range_operator::greater_or_equal, sink);
      default:
        break;
      }
    }
    const auto prerelease = pv.is_partial() && op == range_operator::less ? std::string_view{"0"} : pv.prerelease;
    const auto from_zero = pv.is_partial() && op == range_operator::greater_or_equal;
    return push_comparator<I1, I2, I3>(pv.major.value, pv.minor.value, pv.patch.value, prerelease, op, sink, from_zero);
  }

  enum class term_kind : std::uint8_t { bare, comparator, tilde, caret, hyphen_lower, hyphen_upper };

  struct range_term {
    term_kind kind = term_kind::bare;
    range_operator op = range_operator::equal;
    partial_version operand;
    const char* term_start = nullptr;
  };

  constexpr bool supported_term(const range_term& term) noexcept {
    return term.kind != term_kind::comparator || term.op != range_operator::not_equal || !term.operand.is_partial();
  }

  // Returns false when a bound does not fit I1, I2, I3.
  template <typename I1, typename I2, typename I3, typename Sink>
  SEMVER_CONSTEXPR_RANGES bool expand_term(const range_term& term, Sink& sink) {
    const auto& pv = term.operand;
    if (!pv.major.present) {
      // A full wildcard: > and < match nothing (no version is below 0.0.0-0), the other forms everything.
      const auto empty = term.kind == term_kind::comparator && (term.op == range_operator::greater || term.op == range_operator::less);
      return !empty || push_comparator<I1, I2, I3>(0, 0, 0, "0", range_operator::less, sink);
    }

    switch (term.kind) {
    case term_kind::bare:
      return expand_comparator<I1, I2, I3>(pv, range_operator::equal, sink);
    case term_kind::tilde:
      return expand_to_next<I1, I2, I3>(pv, line_component(pv), sink, false);
    case term_kind::caret:
      // Under include, a caret on a partial or 0.x version starts at -0.
      return expand_to_next<I1, I2, I3>(pv, caret_component(pv), sink, pv.prerelease.empty() && (pv.is_partial() || pv.major.value == 0));
    case term_kind::hyphen_lower:
      // Unlike >=, a lower end without prerelease starts at -0 under include even when complete, as in node-semver.
      return push_comparator<I1, I2, I3>(pv.major.value, pv.minor.value, pv.patch.value, pv.prerelease, range_operator::greater_or_equal, sink, pv.prerelease.empty());
    case term_kind::hyphen_upper:
      // node-semver gives <M.m.(p+1)-0 under include: the same set as <=M.m.p, which cannot overflow.
      return expand_comparator<I1, I2, I3>(pv, range_operator::less_or_equal, sink);
    case term_kind::comparator:
      break;
    }
    return expand_comparator<I1, I2, I3>(pv, term.op, sink);
  }

  class range_parser;
  struct range_set_access;

  template <bool Write>
  constexpr void put_operator(text_writer<Write>& out, range_operator op) noexcept {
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
      return;
    }
  }

  // A - B. A partial B is stored as <(next line of B)-0.
  template <bool Write, typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES void put_hyphen(text_writer<Write>& out, const range_branch<I1, I2, I3>& branch) noexcept {
    put_text(out, branch[0].bound);
    out.put(" - ");
    if (branch.size() == 1)
      return out.put('*');

    const auto& upper = branch[1].bound;
    if (branch[1].op == range_operator::less_or_equal)
      return put_text(out, upper);
    if (upper.minor() != 0) {
      out.put_number(upper.major());
      out.put('.');
      out.put_number(upper.minor() - 1u);
    } else {
      out.put_number(upper.major() - 1u);
    }
  }

  // ^0.m.p, the only caret with a -0 lower bound and a complete version.
  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES bool is_zero_caret(const version<I1, I2, I3>& lower, const range_comparator<I1, I2, I3>& upper) noexcept {
    const std::uint64_t min_ = lower.minor();
    return lower.major() == 0 && upper.op == range_operator::less && upper.bound.major() == 0 && upper.bound.minor() == (min_ != 0 ? min_ + 1 : 0);
  }

  // A -0 lower bound under include has no comparator syntax, so it is written as >=M.m, ^0.m.p, or A - B.
  template <bool Write, typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES void put_branch(text_writer<Write>& out, const range_branch<I1, I2, I3>& branch) noexcept {
    if (branch.empty())
      return out.put('*');

    for (std::size_t i = 0; i < branch.size(); ++i) {
      if (i > 0)
        out.put(' ');

      const auto& bound = branch[i].bound;
      if (!branch[i].from_zero) {
        put_operator(out, branch[i].op);
        put_text(out, bound);
      } else if (bound.patch() == 0) {
        out.put(">=");
        out.put_number(bound.major());
        if (bound.minor() != 0) {
          out.put('.');
          out.put_number(bound.minor());
        }
      } else if (i + 1 < branch.size() && is_zero_caret(bound, branch[i + 1])) {
        out.put('^');
        put_text(out, bound);
        ++i;
      } else {
        return put_hyphen(out, branch);
      }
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

  template <typename J1, typename J2, typename J3>
  [[nodiscard]] SEMVER_CONSTEXPR_RANGES bool contains(const version<J1, J2, J3>& v, prerelease_policy policy = prerelease_policy::exclude) const noexcept {
    for (const auto& branch : branches) {
      if (detail::branch_contains(branch, v, policy))
        return true;
    }
    return false;
  }

  // Parsing the result gives the same comparators. Build metadata of the bounds is dropped.
  [[nodiscard]] SEMVER_CONSTEXPR_RANGES std::string to_string() const { return detail::make_text(*this); }

private:
  std::vector<detail::range_branch<I1, I2, I3>> branches;
};

namespace detail {
  // Range overloads of to_chars and operator<< take any type, so to_chars<I1, I2, I3> still names one function, as in 1.0.x.
  template <typename T>
  inline constexpr bool is_range_set_v = false;
  template <typename I1, typename I2, typename I3>
  inline constexpr bool is_range_set_v<range_set<I1, I2, I3>> = true;

  struct range_set_access {
    template <typename I1, typename I2, typename I3>
    static SEMVER_CONSTEXPR_RANGES const std::vector<range_branch<I1, I2, I3>>& branches(const range_set<I1, I2, I3>& value) noexcept {
      return value.branches;
    }
  };

  template <bool Write, typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES void put_text(text_writer<Write>& out, const range_set<I1, I2, I3>& rs) noexcept {
    const auto& branches = range_set_access::branches(rs);
    if (branches.empty())
      return out.put("<0.0.0-0");

    for (std::size_t i = 0; i < branches.size(); ++i) {
      if (i > 0)
        out.put(" || ");
      put_branch(out, branches[i]);
    }
  }

  class range_parser {
  public:
    explicit constexpr range_parser(std::string_view text) noexcept : stream(text) {}

    parse_error reason = parse_error::none;

    template <typename I1, typename I2, typename I3>
    SEMVER_CONSTEXPR_RANGES from_chars_result parse(range_set<I1, I2, I3>& out) {
      return parse_branches([&]() {
        range_branch<I1, I2, I3> branch;
        comparator_builder<I1, I2, I3> builder{branch};
        const auto res = parse_branch<I1, I2, I3>(builder);
        if (res)
          out.branches.push_back(std::move(branch));
        return res;
      });
    }

    // Keep parsing after a match so a later invalid branch rejects the range.
    template <typename I1, typename I2, typename I3, typename V>
    SEMVER_CONSTEXPR_RANGES bool match(const V& v, prerelease_policy policy) {
      bool matched = false;
      const auto result = parse_branches([&]() {
        branch_matcher<V> matcher{v, policy};
        const auto res = parse_branch<I1, I2, I3>(matcher);
        matched = matched || (res && matcher.result());
        return res;
      });
      return result && matched;
    }

    template <typename I1, typename I2, typename I3>
    SEMVER_CONSTEXPR_RANGES from_chars_result validate() {
      return parse_branches([&]() {
        comparator_discarder sink;
        return parse_branch<I1, I2, I3>(sink);
      });
    }

  private:
    cursor stream;

    constexpr from_chars_result fail(const char* at, parse_error why) noexcept {
      reason = why;
      return failure(at, parse_diagnostic{0, why}.code());
    }

    template <typename ParseOne>
    SEMVER_CONSTEXPR_RANGES from_chars_result parse_branches(ParseOne&& parse_one) {
      if (stream.rest().size() > max_input_length)
        return fail(stream.ptr(), parse_error::input_too_long);
      skip_whitespaces();
      if (!stream.has())
        return fail(stream.ptr(), parse_error::empty_input);

      do {
        if (const auto res = parse_one(); !res)
          return res;

        skip_whitespaces();
      } while (stream.consume("||"));

      return stream.has() ? fail(stream.ptr(), parse_error::invalid_character) : success(stream.ptr());
    }

    SEMVER_CONSTEXPR_RANGES bool can_start_term() const noexcept {
      if (!stream.has())
        return false;

      const auto c = stream.peek();
      return c == '<' || c == '>' || c == '=' || c == '!' || c == '~' || c == '^' || c == 'v' || is_wildcard(c) || is_digit(c);
    }

    SEMVER_CONSTEXPR_RANGES from_chars_result read_tag(std::string_view& out, bool is_prerelease) {
      const auto rest = stream.rest();
      const auto tag = scan_tag(rest, 0, is_prerelease);
      if (tag.error_at != npos)
        return fail(stream.ptr() + tag.error_at, tag.reason);

      out = rest.substr(0, tag.valid_end);
      stream.skip(tag.valid_end);
      return success(stream.ptr());
    }

    SEMVER_CONSTEXPR_RANGES from_chars_result read_operand(partial_version& out) {
      for (std::size_t i = 0; i < 3; ++i) {
        if (i > 0 && !stream.consume('.'))
          return success(stream.ptr());
        if (stream.has() && is_wildcard(stream.peek())) {
          stream.skip(1);
          for (++i; i < 3 && stream.has(1) && stream.peek() == '.' && is_wildcard(stream.peek(1)); ++i)
            stream.skip(2);
          return success(stream.ptr());
        }

        const auto rest = stream.rest();
        const auto number = scan_number(rest, 0);
        if (number.end == 0)
          return fail(stream.ptr(), unexpected_at(rest, 0));
        if (number.end < rest.size() && is_digit(rest[number.end]))
          return fail(stream.ptr() + number.end, parse_error::leading_zero);
        if (number.overflow_at != npos)
          return fail(stream.ptr() + number.overflow_at, parse_error::overflow);

        stream.skip(number.end);
        (i == 0 ? out.major : i == 1 ? out.minor : out.patch) = partial_component{number.value, true};
      }

      std::string_view build; // ignored, as in precedence
      auto result = success(stream.ptr());
      if (stream.consume('-'))
        result = read_tag(out.prerelease, true);
      if (result && stream.consume('+'))
        result = read_tag(build, false);
      return result;
    }

    SEMVER_CONSTEXPR_RANGES from_chars_result read_term(range_term& term) {
      skip_whitespaces();
      term.term_start = stream.ptr();

      term.kind = term_kind::comparator;
      if (stream.consume('~')) {
        stream.consume('>'); // ~> means ~
        term.kind = term_kind::tilde;
      } else if (stream.consume('^')) {
        term.kind = term_kind::caret;
      } else if (stream.consume('<')) {
        term.op = range_operator::less;
      } else if (stream.consume('>')) {
        term.op = range_operator::greater;
      } else if (stream.consume("!=")) {
        term.op = range_operator::not_equal;
      } else if (!stream.consume('=')) {
        term.kind = term_kind::bare;
      }

      if (term.kind != term_kind::bare) {
        skip_whitespaces();
        // As in node-semver, one = completes < or > and changes nothing after ^, ~, ~>, or =.
        if (term.op != range_operator::not_equal && stream.consume('=')) {
          if (term.op == range_operator::less)
            term.op = range_operator::less_or_equal;
          else if (term.op == range_operator::greater)
            term.op = range_operator::greater_or_equal;
          skip_whitespaces();
        }
      }

      const auto* version_start = stream.ptr();
      // One v directly before a numeric major, as in v1.2.3 or >=v1.2.
      if (stream.has(1) && stream.peek() == 'v' && is_digit(stream.peek(1)))
        stream.skip(1);

      if (const auto result = read_operand(term.operand); !result)
        return result;

      if (!supported_term(term))
        return fail(version_start, parse_error::unsupported_term);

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

    template <typename I1, typename I2, typename I3, typename Sink>
    SEMVER_CONSTEXPR_RANGES from_chars_result parse_hyphen(range_term& lower, Sink& sink) {
      lower.kind = term_kind::hyphen_lower;
      if (!expand_term<I1, I2, I3>(lower, sink))
        return fail(lower.term_start, parse_error::overflow);

      range_term upper;
      if (const auto result = read_term(upper); !result)
        return result;
      if (!is_hyphen_end(upper))
        return fail(upper.term_start, parse_error::invalid_hyphen_range);

      upper.kind = term_kind::hyphen_upper;
      if (!expand_term<I1, I2, I3>(upper, sink))
        return fail(upper.term_start, parse_error::overflow);

      skip_whitespaces();
      if (can_start_term() || at_hyphen())
        return fail(stream.ptr(), parse_error::invalid_hyphen_range);

      return success(stream.ptr());
    }

    template <typename I1, typename I2, typename I3, typename Sink>
    SEMVER_CONSTEXPR_RANGES from_chars_result parse_branch(Sink& sink) {
      auto first_term = true;
      do {
        range_term term;
        if (const auto result = read_term(term); !result)
          return result;

        const auto has_separator = skip_whitespaces();
        if (first_term && is_hyphen_end(term) && has_separator && at_hyphen()) {
          stream.skip(1);
          return parse_hyphen<I1, I2, I3>(term, sink);
        }
        first_term = false;

        if (!expand_term<I1, I2, I3>(term, sink))
          return fail(term.term_start, parse_error::overflow);

        // Checked after expansion, so that overflow is still reported.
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

  template <typename O1, typename O2, typename O3, typename Visitor>
  SEMVER_CONSTEXPR_RANGES bool visit_core(O1 major, O2 minor, O3 patch, Visitor& visitor) {
    return visitor(version<O1, O2, O3>{major, minor, patch}) || visitor(version<O1, O2, O3>{major, minor, patch, "0"});
  }

  // Range query answers change only at bounds, their successors, and core edges.
  template <typename O1, typename O2, typename O3, typename Visitor>
  SEMVER_CONSTEXPR_RANGES bool visit_bound_candidates(const version<O1, O2, O3>& bound, Visitor& visitor) {
    if (visit_core(bound.major(), bound.minor(), bound.patch(), visitor))
      return true;

    if (bound.is_prerelease()) {
      // assign, not std::string{sv}: Clang with libstdc++ cannot constant-evaluate the latter.
      std::string above;
      above.assign(bound.prerelease_tag());
      above += ".0";
      if (visitor(bound) || visitor(version<O1, O2, O3>{bound.major(), bound.minor(), bound.patch(), above}))
        return true;
    }

    const auto next = next_core(bound);
    return next.has_value() && visit_core(next->major(), next->minor(), next->patch(), visitor);
  }

  template <typename O1, typename O2, typename O3, typename I1, typename I2, typename I3, typename Visitor>
  SEMVER_CONSTEXPR_RANGES bool visit_branch_candidates(const range_branch<I1, I2, I3>& branch, Visitor& visitor) {
    if (visit_core(O1{}, O2{}, O3{}, visitor))
      return true;
    for (const auto& comparator : branch) {
      if (visit_bound_candidates(convert_range_version<O1, O2, O3>(comparator.bound), visitor))
        return true;
    }
    return false;
  }

  // Without one, the branch matches releases above any version, also beyond the component types.
  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES bool has_upper_bound(const range_branch<I1, I2, I3>& branch) noexcept {
    for (const auto& comparator : branch) {
      const auto op = comparator.op;
      if (op == range_operator::less || op == range_operator::less_or_equal || op == range_operator::equal)
        return true;
    }
    return false;
  }

  // Whether branch matches the releases of v's major and minor with a patch above the stored type.
  template <typename I1, typename I2, typename I3, typename V>
  SEMVER_CONSTEXPR_RANGES bool contains_patch_above_type(const range_branch<I1, I2, I3>& branch, const V& v) noexcept {
    if (v.patch() != (std::numeric_limits<decltype(v.patch())>::max)())
      return false;
    for (const auto& comparator : branch) {
      const auto comparison = compare_core(v, comparator.bound.major(), comparator.bound.minor(), v.patch());
      if (!operator_matches(comparator.op, comparison == 0 ? 1 : comparison))
        return false;
    }
    return true;
  }
} // namespace semver::detail

// On error, out is unchanged.
template <typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES from_chars_result parse(std::string_view str, range_set<I1, I2, I3>& out) {
  range_set<I1, I2, I3> tmp;
  const auto result = detail::range_parser{str}.parse(tmp);
  if (result)
    out = std::move(tmp);
  return result;
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES std::optional<range_set<I1, I2, I3>> try_parse_range(std::string_view str) {
  range_set<I1, I2, I3> rs;
  if (parse(str, rs))
    return rs;

  return std::nullopt;
}

// Same accepted ranges as try_parse_range, without storing the result.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool valid_range(std::string_view str) noexcept {
  static_assert(detail::are_component_types_v<I1, I2, I3>, "semver: I1, I2, and I3 must be unsigned integral types");
  return static_cast<bool>(detail::range_parser{str}.validate<I1, I2, I3>());
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES parse_diagnostic diagnose_range(std::string_view str) noexcept {
  static_assert(detail::are_component_types_v<I1, I2, I3>, "semver: I1, I2, and I3 must be unsigned integral types");
  detail::range_parser parser{str};
  const auto result = parser.validate<I1, I2, I3>();
  parse_diagnostic diagnostic{static_cast<std::size_t>(result.ptr - str.data()), parser.reason};
  if (parser.reason == parse_error::input_too_long)
    diagnostic.hint = parse_hint::input_limit;
  else if (parser.reason == parse_error::overflow && valid_range<std::uint64_t>(str))
    diagnostic.hint = parse_hint::wider_type;
  return diagnostic;
}

// Parses the range on every call: pre-parse it to test many versions.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool satisfies(const version<I1, I2, I3>& v, std::string_view range_str, prerelease_policy policy = prerelease_policy::exclude) {
  return detail::range_parser{range_str}.match<I1, I2, I3>(v, policy);
}

template <typename Range, std::enable_if_t<detail::is_range_set_v<Range>, int> = 0>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES to_chars_result to_chars(char* first, char* last, const Range& rs) noexcept {
  return detail::write_text(first, last, rs);
}

template <typename Traits, typename Range, std::enable_if_t<detail::is_range_set_v<Range>, int> = 0>
std::basic_ostream<char, Traits>& operator<<(std::basic_ostream<char, Traits>& os, const Range& rs) {
  return os << rs.to_string().c_str();
}

// The lowest version that fits I1, I2, I3.
template <typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES std::optional<version<I1, I2, I3>> min_version(const range_set<I1, I2, I3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  std::optional<version<I1, I2, I3>> result;
  for (const auto& branch : detail::range_set_access::branches(rs)) {
    const auto consider = [&](const version<I1, I2, I3>& candidate) {
      if ((!result || candidate < *result) && detail::branch_contains(branch, candidate, policy))
        result = candidate;
      return false;
    };
    detail::visit_branch_candidates<I1, I2, I3>(branch, consider);
  }

  return result;
}

template <typename L1, typename L2, typename L3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool intersects(const range_set<L1, L2, L3>& lhs, const range_set<R1, R2, R3>& rhs, prerelease_policy policy = prerelease_policy::exclude) {
  using I1 = detail::wider_t<L1, R1>;
  using I2 = detail::wider_t<L2, R2>;
  using I3 = detail::wider_t<L3, R3>;

  for (const auto& lhs_branch : detail::range_set_access::branches(lhs)) {
    for (const auto& rhs_branch : detail::range_set_access::branches(rhs)) {
      if (!detail::has_upper_bound(lhs_branch) && !detail::has_upper_bound(rhs_branch))
        return true;

      const auto matches = [&](const version<I1, I2, I3>& candidate) {
        return (detail::branch_contains(lhs_branch, candidate, policy) && detail::branch_contains(rhs_branch, candidate, policy)) ||
               (detail::contains_patch_above_type(lhs_branch, candidate) && detail::contains_patch_above_type(rhs_branch, candidate));
      };
      if (detail::visit_branch_candidates<I1, I2, I3>(lhs_branch, matches) || detail::visit_branch_candidates<I1, I2, I3>(rhs_branch, matches))
        return true;
    }
  }
  return false;
}

namespace detail {
  // At or above v when IsAbove, otherwise at or below v. Counts versions beyond the component types.
  template <bool IsAbove, typename V1, typename V2, typename V3, typename R1, typename R2, typename R3>
  SEMVER_CONSTEXPR_RANGES bool admits_at_or_beyond(const range_set<R1, R2, R3>& rs, const version<V1, V2, V3>& v, prerelease_policy policy) {
    using I1 = detail::wider_t<V1, R1>;
    using I2 = detail::wider_t<V2, R2>;
    using I3 = detail::wider_t<V3, R3>;

    const auto& bound = convert_range_version<I1, I2, I3>(v);
    for (const auto& branch : range_set_access::branches(rs)) {
      if constexpr (IsAbove) {
        if (!has_upper_bound(branch))
          return true;
      }

      const auto matches = [&](const version<I1, I2, I3>& candidate) {
        if ((IsAbove ? !(candidate < bound) : !(bound < candidate)) && branch_contains(branch, candidate, policy))
          return true;

        if (!contains_patch_above_type(branch, candidate))
          return false;
        const auto comparison = compare_core(candidate, bound.major(), bound.minor(), candidate.patch());
        return IsAbove ? comparison >= 0 : comparison < 0;
      };
      if (visit_branch_candidates<I1, I2, I3>(branch, matches) || visit_bound_candidates(bound, matches))
        return true;
    }
    return false;
  }

  template <typename I1, typename I2, typename I3>
  SEMVER_CONSTEXPR_RANGES bool admits_any(const range_set<I1, I2, I3>& rs, prerelease_policy policy) {
    return admits_at_or_beyond<true>(rs, version<I1, I2, I3>{I1{}, I2{}, I3{}, "0"}, policy);
  }
} // namespace semver::detail

// False when rs admits nothing. Versions beyond the component types count.
template <typename V1, typename V2, typename V3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool gtr(const version<V1, V2, V3>& v, const range_set<R1, R2, R3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  return !detail::admits_at_or_beyond<true>(rs, v, policy) && detail::admits_any(rs, policy);
}

template <typename V1, typename V2, typename V3, typename R1, typename R2, typename R3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool ltr(const version<V1, V2, V3>& v, const range_set<R1, R2, R3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  return !detail::admits_at_or_beyond<false>(rs, v, policy) && detail::admits_any(rs, policy);
}

// Unlike node-semver, a branch of sub may be covered by several branches of dom. Versions beyond the types count.
template <typename S1, typename S2, typename S3, typename D1, typename D2, typename D3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES bool subset(const range_set<S1, S2, S3>& sub, const range_set<D1, D2, D3>& dom, prerelease_policy policy = prerelease_policy::exclude) {
  using I1 = detail::wider_t<S1, D1>;
  using I2 = detail::wider_t<S2, D2>;
  using I3 = detail::wider_t<S3, D3>;

  const auto& dom_branches = detail::range_set_access::branches(dom);
  bool dom_unbounded = false;
  for (const auto& dom_branch : dom_branches)
    dom_unbounded = dom_unbounded || !detail::has_upper_bound(dom_branch);

  for (const auto& branch : detail::range_set_access::branches(sub)) {
    if (!dom_unbounded && !detail::has_upper_bound(branch))
      return false;

    // The first version that branch matches and dom does not is a candidate of one of them.
    const auto escapes = [&](const version<I1, I2, I3>& candidate) {
      // All releases with a patch above the stored type compare alike with every bound of both ranges.
      bool escapes_as_is = detail::branch_contains(branch, candidate, policy);
      bool escapes_above_type = detail::contains_patch_above_type(branch, candidate);
      for (const auto& dom_branch : dom_branches) {
        escapes_as_is = escapes_as_is && !detail::branch_contains(dom_branch, candidate, policy);
        escapes_above_type = escapes_above_type && !detail::contains_patch_above_type(dom_branch, candidate);
      }
      return escapes_as_is || escapes_above_type;
    };

    if (detail::visit_branch_candidates<I1, I2, I3>(branch, escapes))
      return false;
    for (const auto& dom_branch : dom_branches) {
      if (detail::visit_branch_candidates<I1, I2, I3>(dom_branch, escapes))
        return false;
    }
  }
  return true;
}

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> inc(const version<I1, I2, I3>& v, version_change change, std::string_view pre = {}) {
  if (!pre.empty() && (change == version_change::major || change == version_change::minor || change == version_change::patch))
    return std::nullopt;

  version<I1, I2, I3> base;
  switch (change) {
    case version_change::major:
    case version_change::premajor:
      if (v.major() == (std::numeric_limits<I1>::max)())
        return std::nullopt;

      base = v.bump_major();
      if (change == version_change::major)
        return base;
      break;
    case version_change::minor:
    case version_change::preminor:
      if (v.minor() == (std::numeric_limits<I2>::max)())
        return std::nullopt;

      base = v.bump_minor();
      if (change == version_change::minor)
        return base;
      break;
    case version_change::patch:
    case version_change::prepatch:
      if (v.patch() == (std::numeric_limits<I3>::max)())
        return std::nullopt;

      base = v.bump_patch();
      if (change == version_change::patch)
        return base;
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

  if (!pre.empty()) {
    if (!detail::validate_prerelease_tag(pre))
      return std::nullopt;
    return version<I1, I2, I3>{base.major(), base.minor(), base.patch(), pre};
  }

  if (change != version_change::prerelease || v.prerelease_tag().empty())
    return version<I1, I2, I3>{base.major(), base.minor(), base.patch(), "0"};

  // assign, not std::string{sv}: Clang cannot constant-evaluate the latter with libstdc++.
  std::string tag;
  tag.assign(v.prerelease_tag());
  auto last_start = tag.size();
  while (last_start > 0 && tag[last_start - 1] != '.')
    --last_start;
  const auto last_id = std::string_view{tag}.substr(last_start);
  if (detail::is_numeric_identifier(last_id)) {
    auto digit_pos = tag.size();
    while (digit_pos > last_start && tag[digit_pos - 1] == '9') {
      tag[digit_pos - 1] = '0';
      --digit_pos;
    }
    if (digit_pos == last_start) {
      tag.insert(last_start, 1, '1');
    } else {
      ++tag[digit_pos - 1];
    }
  } else {
    tag += ".0";
  }

  return version<I1, I2, I3>{base.major(), base.minor(), base.patch(), std::string_view{tag}};
}

template <typename ForwardIt, typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES ForwardIt max_satisfying(ForwardIt first, ForwardIt last, const range_set<I1, I2, I3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  auto result = last;
  for (auto it = first; it != last; ++it) {
    if (rs.contains(*it, policy) && (result == last || *result < *it))
      result = it;
  }
  return result;
}

template <typename ForwardIt, typename I1, typename I2, typename I3>
[[nodiscard]] SEMVER_CONSTEXPR_RANGES ForwardIt min_satisfying(ForwardIt first, ForwardIt last, const range_set<I1, I2, I3>& rs, prerelease_policy policy = prerelease_policy::exclude) {
  auto result = last;
  for (auto it = first; it != last; ++it) {
    if (rs.contains(*it, policy) && (result == last || *it < *result))
      result = it;
  }
  return result;
}

// Strips outer whitespace, one = and one v or V, then parses strictly.
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
[[nodiscard]] SEMVER_CONSTEXPR_OPTIONAL std::optional<version<I1, I2, I3>> clean(std::string_view str) {
  if (str.size() > max_input_length)
    return std::nullopt;

  detail::trim_version(str);
  return try_parse<I1, I2, I3>(str);
}

inline const version<> library_version{SEMVER_VERSION_MAJOR, SEMVER_VERSION_MINOR, SEMVER_VERSION_PATCH};

#if SEMVER_HAS_CONSTEVAL_LITERAL
namespace literals {
  consteval version<> operator""_semver(const char* str, std::size_t len) {
    version<> v;
    if (!parse(std::string_view{str, len}, v))
      SEMVER_DETAIL_THROW(std::invalid_argument, "semver: invalid semver literal");
    return v;
  }
} // namespace literals
#endif

} // namespace semver

#undef SEMVER_DETAIL_THROW
#undef SEMVER_DETAIL_RAISE
#undef SEMVER_CONSTEXPR_CORE
#undef SEMVER_CONSTEXPR_OPTIONAL
#undef SEMVER_DETAIL_CONSTEXPR_PARTIAL
#undef SEMVER_CONSTEXPR_RANGES
#undef SEMVER_THREE_WAY_COMPARISON

namespace std {
  template <typename I1, typename I2, typename I3>
  struct hash<semver::version<I1, I2, I3>> {
    std::size_t operator()(const semver::version<I1, I2, I3>& v) const noexcept {
      // Ignores build metadata (§10). Components hash as uint64_t, so equal versions of any types hash equally.
#if SIZE_MAX > UINT32_MAX
      static constexpr std::size_t hash_combine_constant{0x9e3779b97f4a7c15ULL};
#else
      static constexpr std::size_t hash_combine_constant{0x9e3779b9U};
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
