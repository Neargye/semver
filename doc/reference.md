# Reference

`#include <semver.hpp>` gives the whole API in namespace `semver`. See also [limitations](limitations.md).

| Section | Contents |
| --- | --- |
| [`version`](#version) | construct, inspect, and transform a version |
| [Results and errors](#result-types) | error codes and [diagnostics](#diagnostics) |
| [Parsing](#parsing) | strict parsing, `clean`, and `coerce` |
| [Comparison](#comparison) | precedence, `compare_with_build`, and `diff` |
| [Serialization](#serialization) | strings, buffers, streams, `std::format`, and `std::hash` |
| [Ranges](#ranges) | syntax, matching, and queries |
| [Incrementing](#incrementing) | `inc` |
| [Literals](#literals), [constants](#constants-and-feature-flags) | `"1.2.3"_semver`, macros |
| [Differences from node-semver](#differences-from-node-semver) | porting notes |

In the signatures, `version<...>` is a version and `range_set<...>` is a range with any component types. Function templates that name `I1`, `I2`, and `I3` take them as optional explicit arguments: `try_parse<std::uint8_t>(text)`.

## `version`

```cpp
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
class version;
```

[Component types](limitations.md#component-types) are unsigned integers and may differ.

### Construction

```cpp
version() noexcept; // 0.1.0
version(T1 major, T2 minor, T3 patch);
version(T1 major, T2 minor, T3 patch, std::string_view prerelease, std::string_view build = {});

// non-members
std::optional<version<I1, I2, I3>> try_make(T1 major, T2 minor, T3 patch, std::string_view prerelease = {}, std::string_view build = {});
```

Constructors throw for a component that does not fit and for an invalid tag, see [exceptions](limitations.md#exceptions). `try_make` returns `std::nullopt`.

```cpp
semver::version v{1, 2, 3}; // version<std::uint32_t>
semver::version wide{std::uint64_t{5'000'000'000}, 2, 3}; // version<std::uint64_t, std::uint32_t, std::uint32_t>

const auto rc = semver::try_make(1, 2, 3, "rc.1");
const auto bad = semver::try_make(1, 2, 3, "01"); // std::nullopt: leading zero
const auto small = semver::try_make<std::uint8_t>(1, 2, 300); // std::nullopt: 300 does not fit
```

Deduction picks at least 32 bits per component. `try_make` does not deduce: `try_make(5000000000ull, 0, 0)` is `std::nullopt`, use `try_make<std::uint64_t>(...)`.

### Members

```cpp
I1 major() const noexcept;
I2 minor() const noexcept;
I3 patch() const noexcept;
std::string_view prerelease_tag() const noexcept;
std::string_view build_metadata() const noexcept;
bool is_prerelease() const noexcept;
bool has_build_metadata() const noexcept;
std::string to_string() const;

version bump_major() const;
version bump_minor() const;
version bump_patch() const;
version without_prerelease() const;
version without_build_metadata() const;
```

- The string views stay valid until the version is modified or destroyed.
- `bump_*` clears both tags, resets the lower components, and throws `std::overflow_error` on overflow. For example, `bump_patch()` on `1.2.3-rc.1` gives `1.2.4`.
- `without_*` removes only the named tag.

## Result types

```cpp
struct from_chars_result {
  const char* ptr;
  std::errc ec;
  explicit operator bool() const noexcept; // ec == std::errc{}
};

struct to_chars_result; // the same with char* ptr
```

| `ec` | Meaning |
| --- | --- |
| `std::errc{}` | success, `ptr` is past the consumed or written text |
| `invalid_argument` | invalid syntax at `ptr` |
| `result_out_of_range` | a component or a range bound does not fit its type |
| `value_too_large` | the input is longer than `max_input_length` (`ptr` is the start), or the output buffer is too small |

On an error the output of `parse` and `from_chars` stays unchanged. Only a thrown `std::bad_alloc` may change it.

### Diagnostics

```cpp
enum class parse_error : std::uint8_t {
  none, empty_input, input_too_long, unexpected_end, invalid_character, leading_zero,
  empty_identifier, overflow, missing_whitespace, unsupported_term, invalid_hyphen_range
};

enum class parse_hint : std::uint8_t { none, use_clean, use_coerce, wider_type, input_limit };

struct parse_diagnostic {
  std::size_t position; // the ptr of parse as a byte offset
  parse_error reason;
  parse_hint hint;
  std::errc code() const noexcept;                // the ec of parse
  std::string_view message() const noexcept;      // a short English phrase
  std::string_view hint_message() const noexcept; // empty without a hint
};

parse_diagnostic diagnose<I1, I2, I3>(std::string_view text) noexcept;
parse_diagnostic diagnose_range<I1, I2, I3>(std::string_view text) noexcept;
```

Pass the component types that you parse with. For valid text `reason` is `parse_error::none` and `position` is the text size. See the [example](../example/diagnostics_example.cpp).

| Reason | Example | Position |
| --- | --- | --- |
| `empty_input` | `""`, a range `"  "` | the end |
| `input_too_long` | longer than `max_input_length` | 0 |
| `unexpected_end` | `1.2`, range `>=` or `1 \|\|` | the end |
| `invalid_character` | `1.2.x`, `v1.2.3`, range `>=1.2.3#` | the character |
| `leading_zero` | `01.2.3`, `1.2.3-01` | the digit after the zero, or the start of the identifier |
| `empty_identifier` | `1.2.3-`, `1.2.3+b..c` | where the identifier should start |
| `overflow` | `256.0.0` for `std::uint8_t` | the first digit beyond 64 bits, the last digit of a version component, or the start of a range term |
| `missing_whitespace` | `1.2.3>=1` | the second term |
| `unsupported_term` | `!=1.2` | the version after `!=` |
| `invalid_hyphen_range` | `1 - >=2`, `1 - 2 3`, `1 - 2 - 3` | the offending term or hyphen |

| Hint | When | Example |
| --- | --- | --- |
| `use_clean` | `clean` accepts the text | `v1.2.3` |
| `use_coerce` | `coerce` accepts the text and loses only extra numbers or wildcards | `1.2`, `01.2.3`, `1.2.3.4`, `1.2.x` |
| `wider_type` | the text is valid with `std::uint64_t` components | `256.0.0` for `std::uint8_t` |
| `input_limit` | the text is longer than `max_input_length` | |

`diagnose_range` gives only `wider_type` and `input_limit`.

## Parsing

### Strict parsing

```cpp
from_chars_result parse(std::string_view input, version<...>& output);
from_chars_result from_chars(const char* first, const char* last, version<...>& output);
std::optional<version<I1, I2, I3>> try_parse(std::string_view input);
version<I1, I2, I3> from_string(std::string_view input);
bool valid<I1, I2, I3>(std::string_view input);
```

`parse`, `try_parse`, `from_string`, and `valid` need the whole input to be a bare version. Use [`clean`](#cleaning-and-coercion) for a leading `v` or outer whitespace. `from_string` throws `std::system_error`, with a message such as `semver: invalid version "v1.2.3" at 0: invalid character (semver::clean accepts it)`.

`from_chars` reads the longest version prefix:

- `"1.2.3 next"` gives `1.2.3`, and `ptr` is the space. `"1.2.3-rc.01"` gives `1.2.3-rc.0`. Check `ptr == last` to require a complete version.
- Without a version prefix it returns `invalid_argument` at `first`. A prefix whose component does not fit is an error at the end of the prefix.

### Cleaning and coercion

```cpp
std::optional<version<I1, I2, I3>> clean(std::string_view input);
std::optional<version<I1, I2, I3>> coerce(std::string_view input);

enum class coerce_mode : std::uint8_t { start, search };
std::optional<version<I1, I2, I3>> coerce(std::string_view input, coerce_mode mode);
```

| Function | Use it for | Example |
| --- | --- | --- |
| `clean` | Git tags and user input | `"v1.2.3\n"` gives `1.2.3` |
| `coerce` | partial or zero-padded versions | `"01.07"` gives `1.7.0` |
| `coerce` with `search` | a version inside a path or a log line | `"refs/tags/v1.2.3"` gives `1.2.3` |

- `clean` removes outer whitespace, one `=`, and one `v` or `V`, then parses strictly.
- `coerce` skips the same prefixes and reads one to three numbers. It keeps the tags only if they are valid up to the end of the text, and drops any other rest: `"1.2.3-rc.1"` gives `1.2.3-rc.1`, but `"1.2.3-rc.1\n"` and `"1.2.3rc1"` give `1.2.3`. Use `clean` when losing a prerelease would change the meaning.
- `search` tries each number in the text as a major. It skips a major that does not fit its type, and stops before a minor or patch that does not fit.

| Input | `parse`, `valid` | `clean`, `coerce` | Range operand |
| --- | --- | --- | --- |
| `1.2.3` | yes | yes | yes |
| `v1.2.3`, `=1.2.3`, `= v1.2.3`, outer whitespace | no | yes | yes |
| `V1.2.3`, `v 1.2.3` | no | yes | no |
| `==1.2.3` | no | no | yes |
| `v=1.2.3`, `vv1.2.3` | no | no | no |

`clean` reads `git describe` output such as `v1.2.3-4-gabc1234` as a prerelease, which sorts below `1.2.3`. Remove `-<count>-g<hash>` first.

## Comparison

```cpp
// ==, !=, <, <=, >, >=, and <=> (std::weak_ordering) in C++20
int compare(const version<...>& lhs, const version<...>& rhs) noexcept;            // -1, 0, or 1
int compare_with_build(const version<...>& lhs, const version<...>& rhs) noexcept; // -1, 0, or 1
```

The operators and `compare` use SemVer precedence, which ignores build metadata. Versions with different component types compare directly.

`compare_with_build` breaks ties with build metadata, which it compares as text: `+10` is below `+9`. No metadata sorts first.

```cpp
enum class version_change : std::uint8_t {
  none, major, minor, patch, premajor, preminor, prepatch, prerelease
};

version_change diff(const version<...>& lhs, const version<...>& rhs) noexcept;
```

`diff` reports the first differing component, in any argument order. If the newer version is a prerelease, it returns the `pre` value of that component. It ignores build metadata.

| Older | Newer | Result |
| --- | --- | --- |
| `1.2.3` | `1.3.1` | `minor` |
| `1.2.3` | `1.2.4-alpha` | `prepatch` |
| `1.2.3-alpha` | `1.2.3-beta` | `prerelease` |
| `1.2.3-alpha` | `1.2.3` | `prerelease` |
| `1.2.3+a` | `1.2.3+b` | `none` |

## Serialization

```cpp
to_chars_result to_chars(char* first, char* last, const version<...>& value) noexcept;
std::basic_ostream<char, Traits>& operator<<(std::basic_ostream<char, Traits>& stream, const version<...>& value);
```

- `to_chars` writes no null terminator. If the buffer is too small, it writes nothing and returns `value_too_large` with `ptr == last`.
- `operator<<` and `std::format` treat the version as one string, also for width, alignment, and precision.
- `std::hash` ignores build metadata like `==`. Equal versions hash equally, also across component types.

These functions work the same for ranges, except for `std::hash`.

## Ranges

```cpp
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
class range_set {
public:
  bool contains(const version<...>& value, prerelease_policy policy = prerelease_policy::exclude) const noexcept;
  std::string to_string() const;
};

from_chars_result parse(std::string_view input, range_set<...>& output);
std::optional<range_set<I1, I2, I3>> try_parse_range(std::string_view input);
bool valid_range<I1, I2, I3>(std::string_view input) noexcept;
```

```cpp
const auto range = semver::try_parse_range(">=1.2 <2 || ~3.1");
assert(range && range->contains(semver::version<>{1, 5, 0}));
```

A valid range can match nothing, as `>=2 <1`. A default-constructed range also matches nothing. Range bounds must fit the types of the range, tested versions may use any types.

### Syntax

- **AND and OR.** Whitespace joins terms that must all match, `||` joins alternatives.
- **Versions.** Complete (`1.2.3`) or partial (`1`, `1.2`), with an optional lowercase `v`. A prerelease or build metadata needs a complete version. Build metadata is ignored.
- **Operators.** `=`, `<`, `<=`, `>`, `>=`, `~`, `^`, and `!=`. `==` means `=`, `~>` means `~`, and a `=` after `~`, `~>`, or `^` changes nothing. Whitespace is allowed after an operator.
- **Wildcards.** `*`, `x`, and `X` stand for a component and everything after it: `1.x`, `1.2.*`.
- **Hyphen ranges.** `A - B` is a whole `||` branch. The hyphen needs whitespace on both sides, because `1.2.3-2` is a prerelease.

| Form | Means |
| --- | --- |
| `*`, `>=*`, `^*` | any release |
| `>*`, `<*` | nothing |
| `1.2.3`, `v1.2.3`, `1.2.3+build` | `=1.2.3` |
| `1`, `1.x`, `~1` | `>=1.0.0 <2.0.0-0` |
| `1.2`, `1.2.*`, `=1.2`, `~1.2` | `>=1.2.0 <1.3.0-0` |
| `>1.2` | `>=1.3.0` |
| `<=1.2` | `<1.3.0-0` |
| `<2` | `<2.0.0-0` |
| `!=1.2.3` | everything except `1.2.3` |
| `^1.2` | `>=1.2.0 <2.0.0-0` |
| `^0.2.3` | `>=0.2.3 <0.3.0-0` |
| `^0.0.3` | `>=0.0.3 <0.0.4-0` |
| `1.2.3 - 2.3.4` | `>=1.2.3 <=2.3.4` |
| `1.2 - 2` | `>=1.2.0 <3.0.0-0` |

An upper bound with `-0` also excludes the prereleases of the next version line. See [rejected forms](limitations.md#range-grammar).

### Prerelease matching

```cpp
enum class prerelease_policy : std::uint8_t { exclude, include };
```

With `exclude`, a prerelease matches only a branch that names a prerelease of the same major, minor, and patch: `>=1.2.3-alpha <2` matches `1.2.3-beta` but not `1.3.0-beta`. `!=` never admits a prerelease.

`include` drops this rule. Where a lower bound omits components, it then starts at `-0`, except after a tilde. A caret on a `0.x` version starts at `-0` too:

| Range, `include` | Lower bound |
| --- | --- |
| `>=1.2`, `1.2`, `^1.2` | `1.2.0-0` |
| `>1.2` | `1.3.0-0` |
| `1.2.3 - 2` | `1.2.3-0`, also with a complete version |
| `^0.2.3` | `0.2.3-0` |
| `>=1.2.0`, `~1.2`, `~1.2.3`, `^1.2.3` | the release itself |

### Range text

`to_string`, `to_chars`, `operator<<`, and `std::format` write the expanded comparators:

| Range | Text |
| --- | --- |
| `^1.2.3` | `>=1.2.3 <2.0.0-0` |
| `1.2` | `>=1.2 <1.3.0-0` |
| `~1.2` | `>=1.2.0 <1.3.0-0` |
| `^0.2.3` | `^0.2.3` |
| `v1.2.3+build \|\| *` | `1.2.3 \|\| *` |
| `1.2.3 - 2` | `1.2.3 - 2` |
| matches nothing by default construction | `<0.0.0-0` |

The text parses back to the same range with the same types, unless it exceeds `max_input_length`: `9 9 9` expands from 5 to 41 bytes.

### Range utilities

```cpp
bool satisfies(const version<...>& value, std::string_view range, prerelease_policy policy = prerelease_policy::exclude);

// each also takes prerelease_policy policy = prerelease_policy::exclude as the last argument
ForwardIt min_satisfying(ForwardIt first, ForwardIt last, const range_set<...>& range);
ForwardIt max_satisfying(ForwardIt first, ForwardIt last, const range_set<...>& range);
std::optional<version<I1, I2, I3>> min_version(const range_set<...>& range);
bool intersects(const range_set<...>& lhs, const range_set<...>& rhs);
bool gtr(const version<...>& value, const range_set<...>& range);
bool ltr(const version<...>& value, const range_set<...>& range);
bool subset(const range_set<...>& sub, const range_set<...>& dom);
```

| Function | Returns |
| --- | --- |
| `satisfies` | whether the text is a valid range for the types of the version and matches it |
| `min_satisfying`, `max_satisfying` | the lowest or highest matching element, or `last`. Of equal ones, the first |
| `min_version` | the lowest version that matches and fits the types of the range |
| `intersects` | whether the ranges share a version |
| `gtr`, `ltr` | whether the range matches something and the version is above or below every match |
| `subset` | whether `dom` matches every version that `sub` matches. A range that matches nothing is a subset of any range |

- `satisfies` parses the text on every call, and `false` can mean invalid text. To test many versions or to report errors, parse once with `try_parse_range` and use `diagnose_range`.
- `intersects`, `gtr`, `ltr`, and `subset` also count versions beyond the component types: `>255.255.255` as `range_set<std::uint8_t>` intersects itself, but has no `min_version`.
- Each range applies its own prerelease rules: `gtr(1.2.3-beta, ^1)` is `false`, because `1.5.0` matches. `subset(<1, >=0.0.0)` is `true` by default and `false` with `include`, where `0.0.0-alpha` matches only `<1`.

## Incrementing

```cpp
std::optional<version<I1, I2, I3>> inc(const version<I1, I2, I3>& value, version_change change, std::string_view prerelease = {});
```

| Input | Change and tag | Result |
| --- | --- | --- |
| `1.2.3` | `minor` | `1.3.0` |
| `1.2.3-rc.1` | `patch` | `1.2.4` |
| `1.2.3` | `prepatch` | `1.2.4-0` |
| `1.2.3` | `prepatch`, `"rc.0"` | `1.2.4-rc.0` |
| `1.2.3` | `prerelease` | `1.2.4-0` |
| `1.2.3-alpha.9` | `prerelease` | `1.2.3-alpha.10` |
| `1.2.3-alpha` | `prerelease` | `1.2.3-alpha.0` |
| `1.2.3-alpha.1` | `prerelease`, `"beta"` | `1.2.3-beta` |

- `major`, `minor`, and `patch` work as `bump_*`, also on a prerelease. To release `1.2.3-rc.1` as `1.2.3`, use `without_prerelease()`.
- `prerelease` without a tag increments the last identifier if it is a number, and otherwise appends `.0`. On a release it bumps patch first.
- A tag becomes the whole prerelease as given. With `prerelease` the result can be lower than the input: `"alpha"` on `1.2.3-beta` gives `1.2.3-alpha`. Compare the two if the order matters.
- The result has no build metadata.

The result is `std::nullopt` for `none`, component overflow, an invalid tag, or a tag with `major`, `minor`, or `patch`.

## Literals

```cpp
#if SEMVER_HAS_CONSTEVAL_LITERAL
using namespace semver::literals;
static_assert("1.2.3-alpha"_semver < "1.2.3"_semver);
#endif
```

The literal exists only where `SEMVER_HAS_CONSTEVAL_LITERAL` is `1`, and gives a `version<>` in constant evaluation. An invalid literal is a compile error. With libstdc++ a literal cannot initialize a local variable: use it directly in an expression, as above.

## Constants and feature flags

```cpp
#define SEMVER_VERSION_MAJOR ...
#define SEMVER_VERSION_MINOR ...
#define SEMVER_VERSION_PATCH ...
#define SEMVER_CONFIG_FILE "..."    // optional: a header included first
#define SEMVER_MAX_INPUT_LENGTH 512 // configurable
#define SEMVER_THROW(msg) ...       // optional: error handler
#define SEMVER_NOEXCEPTION          // optional: abort instead of throwing

inline constexpr std::size_t max_input_length;
inline const version<> library_version;
```

See [configuration](limitations.md#configuration-and-input-size), [exceptions](limitations.md#exceptions), and the `SEMVER_HAS_*` [feature flags](limitations.md#constexpr-support).

## Differences from node-semver

Compared with [node-semver 7.8.5](https://github.com/npm/node-semver). `prerelease_policy::include` corresponds to `includePrerelease`.

### Range syntax and matching

| Topic | This library | node-semver |
| --- | --- | --- |
| Grammar | a [smaller grammar](limitations.md#range-grammar), plus `!=` and `==`. Bounds must fit the component types | the full npm grammar |
| Lower bounds with `include` | `~1.2` starts at `1.2.0`, `^0.2.3` at `0.2.3-0` | `~1.2` starts at `1.2.0-0`, `^0.2.3` at `0.2.3` |
| `=` before a complete version on a hyphen end | allowed | rejected in most cases |
| Whitespace after the `=` of `< =`, `> =`, and `~> =` | allowed | rejected |
| Numbers above `Number.MAX_SAFE_INTEGER` | exact, components up to `UINT64_MAX` | components are rejected, prerelease numbers are rounded |
| OR branches | keep their own prerelease rules: `~1.2.3-alpha \|\| *` matches `1.2.3-alpha` | `*` absorbs the other branches |
| Release lower bounds | kept: `0 >=0.0.0-alpha` does not match `0.0.0-beta` | the `0.0.0` bound is dropped |
| `gtr`, `ltr` | compare with every match | compare with one bound per side of a branch, so both can be `true`, as for `1.2.3-beta` and `1.x` |
| `subset` | all branches of `dom` together: `>=1 <3` is a subset of `>=1 <2 \|\| >=2 <3` | each branch of `sub` must fit one branch of `dom` |

`min_version` and `intersects` can also differ: `>=2 || 1 0.2.3` has the minimum `2.0.0` here and none in node-semver.

### Version functions

| Topic | This library | node-semver |
| --- | --- | --- |
| Strict parsing | a bare version | also a leading `v` and outer whitespace |
| Input length | `max_input_length` bytes for versions and ranges, 512 by default | 256 characters per version |
| Numbers above `Number.MAX_SAFE_INTEGER` | exact in parsing, comparison, and `inc` | rejected, rounded, or treated as text |
| `compare_with_build` | compares build metadata as text: `+10` is below `+9` | compares numeric identifiers by value |
| `diff` of a prerelease and a newer release | the first differing component, or `prerelease` | the release level: `major` for `1.0.0-rc` and `1.0.0` |
| `inc` with `major`, `minor`, or `patch` on a prerelease | always increments: `patch` on `1.2.3-rc` gives `1.2.4` | can release it: `1.2.3` |
| `inc` with a tag | the tag is the whole prerelease: `rc` | adds a number, `rc.0`, or increments the one after the same tag |
| `inc` with `prerelease` on `1.2.3-alpha.1.beta` | `1.2.3-alpha.1.beta.0` | `1.2.3-alpha.2.beta` |
| `inc` with a tag and `major`, `minor`, or `patch` | `std::nullopt` | ignores the tag |
| `inc` with `release` and the argument `identifierBase` | not available | available |
| `clean` prefixes | one `=`, then one `v` or `V`, with whitespace around each | any run of `=` and lowercase `v` |
| `clean("v1.2.3+ci")` | `1.2.3+ci` | `1.2.3` |
| Whitespace | ASCII | also Unicode |
| `coerce` | reads from the start, or searches with `coerce_mode::search` | always searches, has an `rtl` option |
| `coerce` search, numbers that do not fit | skips a major, stops before a minor or patch | skips or cuts more than 16 digits |
| `coerce`, leading zeros | allowed | `null` |
| `coerce`, tags | kept if they are valid up to the end of the text | dropped, or the valid start with `includePrerelease` |
