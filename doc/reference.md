# Reference

```cpp
#include <semver.hpp>
```

The API requires C++17. See [limitations](limitations.md) for input limits and [compile-time support](limitations.md#constexpr-support).

## Synopsis

| Section | Contents |
| --- | --- |
| [`version`](#version) | construct, inspect, and transform a version |
| [Result types](#result-types), [diagnostics](#diagnostics) | parse errors, their positions, and reasons |
| [Parsing](#parsing) | strict parsing, `clean`, and `coerce` |
| [Comparison](#comparison) | SemVer precedence, `compare_with_build`, and `diff` |
| [Serialization](#serialization) | strings, buffers, streams, `std::format`, and `std::hash` |
| [Ranges](#ranges) | range syntax, prerelease matching, range text, and queries |
| [Incrementing](#incrementing) | `inc` |
| [Literals](#literals) | `"1.2.3"_semver` |
| [Constants and feature flags](#constants-and-feature-flags) | configuration macros and constants |
| [Differences from node-semver](#differences-from-node-semver) | porting notes |

## `version`

```cpp
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
class version;
```

Component types are unsigned integers and may differ. `version<>` uses `std::uint32_t` for all three. See [component types](limitations.md#component-types).

### Construction

```cpp
version() noexcept; // 0.1.0

template <typename T1, typename T2, typename T3>
version(T1 major, T2 minor, T3 patch);

template <typename T1, typename T2, typename T3>
version(T1 major, T2 minor, T3 patch, std::string_view prerelease, std::string_view build = {});
```

- Arguments are checked before conversion. A negative or unrepresentable component throws `std::out_of_range`.
- An invalid prerelease or build identifier throws `std::invalid_argument`.
- Class template argument deduction picks an unsigned type of at least 32 bits per component and keeps wider argument types:

```cpp
semver::version v{1, 2, 3}; // semver::version<std::uint32_t>
semver::version wide{std::uint64_t{5'000'000'000}, 2, 3};
// semver::version<std::uint64_t, std::uint32_t, std::uint32_t>
```

`try_make` returns `std::nullopt` for invalid components or tags. See [Exceptions](limitations.md#exceptions) for allocation failures.

```cpp
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1, typename T1, typename T2, typename T3>
std::optional<version<I1, I2, I3>> try_make(T1 major, T2 minor, T3 patch, std::string_view prerelease = {}, std::string_view build = {});
```

```cpp
const auto fw = semver::try_make<std::uint8_t>(header.major, header.minor, header.patch);
if (!fw)
  return; // a component above 255

const auto rc = semver::try_make(1, 2, 3, "rc.1"); // 1.2.3-rc.1
const auto bad = semver::try_make(1, 2, 3, "01");  // std::nullopt: leading zero
```

Unlike the constructor, `try_make` does not deduce component types. They are `std::uint32_t` unless given, so `try_make(5000000000ull, 0, 0)` is `std::nullopt`. Use `try_make<std::uint64_t>(...)`. Specify only `I1`, `I2`, and `I3`.

### Observers

```cpp
I1 major() const noexcept;
I2 minor() const noexcept;
I3 patch() const noexcept;

std::string_view prerelease_tag() const noexcept;
std::string_view build_metadata() const noexcept;
bool is_prerelease() const noexcept;
bool has_build_metadata() const noexcept;
std::string to_string() const;
```

Returned string views stay valid until the version is modified or destroyed.

### Transformations

```cpp
version bump_major() const;
version bump_minor() const;
version bump_patch() const;
version without_prerelease() const;
version without_build_metadata() const;
```

Each returns a new version.

- `bump_*` clears both qualifiers, resets lower components to zero, and throws `std::overflow_error` on overflow. It always bumps, unlike [`inc`](#incrementing) on a prerelease.
- `without_*` removes only the named qualifier.

```cpp
const semver::version<> current{1, 2, 3, "rc.1", "ci"};
const auto next = current.bump_minor(); // 1.3.0
const auto release = current.without_prerelease(); // 1.2.3+ci
const auto reproducible = current.without_build_metadata(); // 1.2.3-rc.1
```

`swap(version&, version&)` is `noexcept` and found by argument-dependent lookup.

## Result types

```cpp
struct from_chars_result {
  const char* ptr;
  std::errc ec;
  explicit operator bool() const noexcept; // ec == std::errc{}
};

struct to_chars_result {
  char* ptr;
  std::errc ec;
  explicit operator bool() const noexcept; // ec == std::errc{}
};
```

| `ec` | Meaning |
| --- | --- |
| `std::errc{}` | success. `ptr` points past the consumed or written text |
| `invalid_argument` | invalid syntax |
| `result_out_of_range` | a component or range bound does not fit its type |
| `value_too_large` | the input is longer than `max_input_length` (`ptr` is the start), or the output buffer is too small |

On a parse error, `ptr` marks the error position, which can be the end of the input. Use [diagnostics](#diagnostics) for the reason.

If `parse` or `from_chars` returns an error, the output stays unchanged. A thrown `std::bad_alloc` may change a `version` and invalidate its tag views.

```cpp
semver::version<> v{2, 0, 0};
const auto result = semver::parse("1.2", v); // missing patch component
assert(result.ec == std::errc::invalid_argument);
assert(v.to_string() == "2.0.0");
```

### Diagnostics

```cpp
enum class parse_error : std::uint8_t {
  none, empty_input, input_too_long, unexpected_end, invalid_character, leading_zero,
  empty_identifier, overflow, missing_whitespace, unsupported_term, invalid_hyphen_range
};

enum class parse_hint : std::uint8_t { none, use_clean, use_coerce, wider_type, input_limit };

struct parse_diagnostic {
  std::size_t position;
  parse_error reason;
  parse_hint hint;
  explicit operator bool() const noexcept;
  std::errc code() const noexcept;
  std::string_view message() const noexcept;
  std::string_view hint_message() const noexcept;
};

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
parse_diagnostic diagnose(std::string_view text) noexcept;

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
parse_diagnostic diagnose_range(std::string_view text) noexcept;
```

Use `diagnose` for version text and `diagnose_range` for range text. Pass the same component types you used for `parse`. Both report the same error as `parse`:

- `code()` equals the `ec` of `parse`, and `position` is the byte offset of its `ptr`.
- `message()` and `hint_message()` are short English phrases. `hint_message()` is empty for `parse_hint::none`.
- For valid text the diagnostic converts to `true`, `reason` is `none`, and `position` is the text size.

For example, `01.2.3` and `1x2.3` both give `invalid_argument` at byte 1. `diagnose` tells them apart as `leading_zero` and `invalid_character`. See the [diagnostics example](../example/diagnostics_example.cpp).

| Reason | Example | Position |
|---|---|---|
| `empty_input` | `""`, a range `"  "` | the end of the text |
| `input_too_long` | longer than `max_input_length` | 0 |
| `unexpected_end` | version `1.2`, range `>=` or `1 \|\|` | the end of the text |
| `invalid_character` | version `1.2.x` or `v1.2.3`, range `1.2.3 )` or `>=1.2.3#` | the character |
| `leading_zero` | `01.2.3`, `1.2.3-01` | the digit after the zero in a component, or the start of the identifier |
| `empty_identifier` | `1.2.3-`, `1.2.3+b..c` | where the identifier should start |
| `overflow` | `256.0.0` for `std::uint8_t` | see below |
| `missing_whitespace` | `1.2.3>=1` | the second term |
| `unsupported_term` | `!=1.2` | the version after `!=` |
| `invalid_hyphen_range` | `1 - >=2`, `1 - 2 3`, `>=1 - 2`, `1 - 2 - 3` | the offending term or hyphen |

`overflow` positions:

- A number beyond `std::uint64_t` points to its first digit beyond that type, in versions and ranges.
- A version component that fits 64 bits but not its type points to its last digit.
- Any other range bound that does not fit points to the start of its term. This includes computed bounds, such as the upper bound of `^255` for `std::uint8_t`.

| Hint | When | Example |
|---|---|---|
| `use_clean` | `clean` accepts the text | `v1.2.3`, `" 1.2.3 "` |
| `use_coerce` | `coerce` reads the version core, the error is not past its digits and dots, and `coerce` keeps any prerelease or build after them | `1.2`, `01.2.3`, `1.2.3.4`, `v1.2`, `1.2-rc` |
| `wider_type` | the text is valid with `std::uint64_t` components | `256.0.0` for `std::uint8_t` |
| `input_limit` | the text is longer than `max_input_length` | |

`coerce` keeps only what it reads, so `coerce("1.2.3.4")` gives `1.2.3`. An error inside a prerelease or build gives no hint, because `coerce` would drop it.

## Parsing

### Strict parsing

```cpp
template <typename I1, typename I2, typename I3>
from_chars_result parse(std::string_view input, version<I1, I2, I3>& output);

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
from_chars_result from_chars(const char* first, const char* last, version<I1, I2, I3>& output);

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
std::optional<version<I1, I2, I3>> try_parse(std::string_view input);

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
version<I1, I2, I3> from_string(std::string_view input);

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
bool valid(std::string_view input) noexcept;
```

| Function | Use it to | On invalid input |
| --- | --- | --- |
| `parse(text, v)` | read a complete version into `v` | returns `ptr` and `ec`, keeps `v` |
| `from_chars(first, last, v)` | read the longest version prefix | returns `ptr` and `ec`, keeps `v` |
| `try_parse(text)` | get an optional version | returns `std::nullopt` |
| `from_string(text)` | require a version | throws `std::system_error` by default |
| `valid(text)` | check syntax and component bounds | returns `false` |

`parse`, `try_parse`, `from_string`, and `valid` require the entire input to be a bare version. Use [`clean`](#cleaning-and-coercion) for a leading `v` or surrounding whitespace. `from_chars` requires a version at the start and accepts trailing text. All five enforce the component bounds and input length limit.

`from_chars` details:

- For `"1.2.3 next"`, it reads `1.2.3` and `ptr` points to the space. It also accepts the valid prefix of a malformed tag. For `"1.2.3-rc.01"`, it reads `1.2.3-rc.0`. To require a complete version, check both the result and `ptr == last`.
- Without a complete version prefix it returns `invalid_argument` at `first`.
- Component overflow returns `result_out_of_range` at the end of the prefix it read.
- The input limit covers all of `[first, last)`. With the default 512-byte limit, a 600-byte buffer starting with `"1.2.3 "` gives `value_too_large` at `first`.

`from_string` exposes the error through `code()`. Its `what()` shows up to 64 escaped input bytes, the position, the reason, and any hint, for example `semver: invalid version "v1.2.3" at 0: invalid character (semver::clean accepts it)`. The standard library appends the text of the code. See [Exceptions](limitations.md#exceptions).

### Cleaning and coercion

```cpp
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
std::optional<version<I1, I2, I3>> clean(std::string_view input);

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
std::optional<version<I1, I2, I3>> coerce(std::string_view input);

enum class coerce_mode : std::uint8_t { start, search };

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
std::optional<version<I1, I2, I3>> coerce(std::string_view input, coerce_mode mode);
```

| Function | Use it for | Example |
| --- | --- | --- |
| `clean` | Git tags and user input | `clean("v1.2.3\n")` gives `1.2.3` |
| `coerce` | partial or zero-padded versions | `coerce("01.07.02")` gives `1.7.2` |
| `coerce(s, coerce_mode::search)` | a version inside a path, package name, or log line | `coerce("refs/tags/v1.2.3", coerce_mode::search)` gives `1.2.3` |

`clean` removes outer ASCII whitespace, one optional `=`, and one optional `v` or `V`, in that order, with whitespace allowed between them. Then it parses strictly, so a prerelease is never lost.

`coerce` accepts the same leading whitespace and prefixes. It reads the numeric components, accepts leading zeros, and fills missing minor and patch components with zero. If the remaining text is a valid prerelease or build suffix, `coerce` keeps it. Any trailing text, even a space, causes it to drop the entire suffix. Use `clean` or `parse` when losing a prerelease tag would change the meaning.

```cpp
const auto a = semver::coerce("1.2.3-rc.1+b");   // 1.2.3-rc.1+b
const auto b = semver::coerce("1.2.3-rc.1\n");   // 1.2.3: the suffix is followed by a line break
const auto c = semver::coerce("1.0.0-rc.01");    // 1.0.0: leading zero in the prerelease
const auto d = semver::coerce("1.2 is current"); // 1.2.0
const auto e = semver::try_parse("1.0");         // std::nullopt: strict parsing needs MAJOR.MINOR.PATCH
```

`coerce_mode::start` is the default. `coerce_mode::search` tries each number that does not follow a digit as a major and returns the first version it can read:

- A major that does not fit the component type is skipped, and the search continues.
- A minor or patch that does not fit ends the version before that component.
- The input limit applies to the whole text, so cut a long log line first.

```cpp
using semver::coerce_mode;
const auto f = semver::coerce("pkg@1.2.3-rc.1", coerce_mode::search);            // 1.2.3-rc.1
const auto g = semver::coerce<std::uint8_t>("v300 or 1.2", coerce_mode::search); // 1.2.0
const auto h = semver::coerce<std::uint8_t>("1.300.2", coerce_mode::search);     // 1.0.0
```

Prefixes accepted before `1.2.3`, compared with range operands:

| Input | `parse`, `valid` | `clean`, `coerce` | `coerce_mode::search` | Range operand |
| --- | --- | --- | --- | --- |
| `1.2.3` | yes | yes | yes | yes |
| `1.2.3` with outer ASCII whitespace | no | yes | yes | yes |
| `v1.2.3` | no | yes | yes | yes |
| `V1.2.3` | no | yes | yes | no |
| `=1.2.3`, `=v1.2.3`, `= 1.2.3` | no | yes | yes | yes |
| `v 1.2.3`, `= v 1.2.3` | no | yes | yes | no |
| `v=1.2.3`, `vv1.2.3`, `==1.2.3` | no | no | yes | no |

`clean` reads `git describe` output such as `v1.2.3-4-gabc1234` as the prerelease `1.2.3-4-gabc1234`, which sorts below `1.2.3`. Remove `-<count>-g<hash>` first to get the tagged version.

## Comparison

```cpp
bool operator==(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator!=(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator<(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator<=(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator>(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator>=(const version<...>& lhs, const version<...>& rhs) noexcept;
```

The operators implement SemVer precedence, ignore build metadata, and accept versions with different component types. In C++20, when the standard library provides `<compare>`, `operator<=>` also exists and returns `std::weak_ordering`.

### Comparison utilities

```cpp
int compare(const version<...>& lhs, const version<...>& rhs) noexcept;
int compare_with_build(const version<...>& lhs, const version<...>& rhs) noexcept;
```

Both return `-1`, `0`, or `1`. `compare` uses SemVer precedence. `compare_with_build` breaks ties with build metadata, as node-semver `compareBuild` does:

- A version without metadata sorts first.
- Identifiers compare as in prerelease precedence. Numeric ones compare by value, even with leading zeros, so `+10` sorts after `+9`.
- If all identifiers are equal by value, the whole metadata compares as text, so `+007` sorts before `+7`. Only identical metadata gives `0`.

```cpp
enum class version_change : std::uint8_t {
  none, major, minor, patch, premajor, preminor, prepatch, prerelease
};

version_change diff(const version<...>& lhs, const version<...>& rhs) noexcept;
```

`diff` names the change from the older version to the newer one, as node-semver does. It ignores build metadata and returns `none` for equal precedence. Usually the first differing component decides, with a `pre*` value when the newer version is a prerelease. Releasing a prerelease names the change that releases it:

| Older | Newer | Result |
| --- | --- | --- |
| `1.2.3` | `1.2.4-alpha` | `prepatch` |
| `1.2.3-alpha` | `1.2.3-beta` | `prerelease` |
| `1.2.3-alpha` | `1.2.3` | `patch` |
| `1.2.0-alpha` | `1.2.0` | `minor` |
| `1.0.0-alpha` | `1.0.0`, `1.1.1`, or any newer release | `major` |

`inc` accepts the same enum. For example, `diff` from `1.2.3-rc.1` to `1.2.3` gives `patch`, and applying `inc` with `patch` yields `1.2.3`. This does not hold in general: from `1.2.3` to `1.5.0`, `diff` gives `minor`, but `inc` with `minor` gives `1.3.0`.

## Serialization

```cpp
template <typename I1, typename I2, typename I3>
to_chars_result to_chars(char* first, char* last, const version<I1, I2, I3>& value) noexcept;

template <typename Traits, typename I1, typename I2, typename I3>
std::basic_ostream<char, Traits>& operator<<(std::basic_ostream<char, Traits>& stream, const version<I1, I2, I3>& value);
```

| Output | Behavior |
| --- | --- |
| `version::to_string()` | the canonical `MAJOR.MINOR.PATCH[-prerelease][+build]` |
| `to_chars` | no allocation and no null terminator. `ptr` equals `last` when the version fills the buffer exactly. A null, reversed, or small buffer gives `value_too_large` without writing |
| `operator<<` | narrow character streams. Numeric base flags are ignored. Width and alignment apply to the whole version |
| `std::format("{}", v)` | where available. Accepts the standard string options, including width, fill, alignment, and precision (`{:.3}` gives `1.2`) |
| `std::hash<semver::version<...>>` | ignores build metadata like equality. Equal versions hash equally, also across component types |

## Ranges

```cpp
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
class range_set {
public:
  template <typename J1, typename J2, typename J3>
  bool contains(const version<J1, J2, J3>& value, prerelease_policy policy = prerelease_policy::exclude) const noexcept;
};

template <typename I1, typename I2, typename I3>
from_chars_result parse(std::string_view input, range_set<I1, I2, I3>& output);

template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
std::optional<range_set<I1, I2, I3>> try_parse_range(std::string_view input);
```

```cpp
const auto range = semver::try_parse_range(" >=1.2 <2 || ~3.1 ");
assert(range);

assert(range->contains(semver::version<>{1, 5, 0}));
assert(!range->contains(semver::version<>{2, 0, 0}));
```

- Range bounds must fit the `range_set` types, or `parse` returns `result_out_of_range`. Tested versions may use any types and are compared without narrowing.
- `parse` updates the range only on success. `try_parse_range` returns `std::nullopt` on a parse error.
- A default-constructed `range_set` matches nothing.

### Syntax

This library supports common npm range forms and extensions such as `!=`. SemVer 2.0.0 defines version precedence and leaves range syntax to libraries. See [rejected forms](limitations.md#range-grammar) and [differences from node-semver](#differences-from-node-semver).

- **AND and OR.** Whitespace between terms requires all of them. `||` joins alternatives. Any ASCII whitespace is allowed around terms and after operators. Empty input and empty `||` branches are invalid.
- **Versions.** Complete (`1.2.3`) or partial (`1`, `1.2`). Decimal components without leading zeros. One lowercase `v` may precede a version (`v1.2.3`, `>=v1.2`), unlike in version parsing.
- **Operators.** `=`, `<`, `<=`, `>`, `>=`, `~`, and `^` take complete or partial versions. `!=` takes only a complete version. `~>` and `~=` are spellings of `~`.
- **Wildcards.** `*`, `x`, and `X` replace a component and all components after it: `1.x`, `1.2.*`, `*.*.*`. A wildcard counts as omitted, so `>=1.x` means `>=1`.
- **Hyphen ranges.** `A - B` matches from `A` through `B` and forms a whole `||` branch. The ends are complete, partial, or wildcard versions with an optional `=`. The hyphen needs whitespace on both sides, because `1.2.3-2` is a prerelease.
- **Qualifiers.** A prerelease needs a complete version. Build metadata is accepted only after a complete version and is ignored: `1.2.3+build` means `1.2.3`.

Bounds under the default policy (see [prerelease matching](#prerelease-matching) for `include`):

| Form | Means |
| --- | --- |
| `*`, `x`, `X`, `>=*`, `<=*`, `=*`, `~*`, `^*` | any release |
| `>*`, `<*` | nothing |
| `1.2.3`, `v1.2.3`, `1.2.3+build` | `=1.2.3` |
| `1`, `1.x`, `1.x.x`, `~1` | `>=1.0.0 <2.0.0-0` |
| `1.2`, `1.2.x`, `1.2.*`, `=1.2`, `~1.2` | `>=1.2.0 <1.3.0-0` |
| `>=1.2` | `>=1.2.0` |
| `>1.2` | `>=1.3.0` |
| `<2` | `<2.0.0-0` |
| `<=1.2` | `<1.3.0-0` |
| `!=1.2.3` | excludes `1.2.3` by precedence, without admitting prereleases |
| `^1.2` | `>=1.2.0 <2.0.0-0` |
| `^0.2.3` | `>=0.2.3 <0.3.0-0` |
| `^0.0.3` | `>=0.0.3 <0.0.4-0` |
| `1.2.3 - 2.3.4` | `>=1.2.3 <=2.3.4` |
| `1.2 - 2` | `>=1.2.0 <3.0.0-0` |
| `* - 2.3` | `<2.4.0-0` |

Partial, tilde, and caret ranges end at `-0`, so they exclude the prereleases of the next version line.

### Prerelease matching

```cpp
enum class prerelease_policy : std::uint8_t { exclude, include };
```

With the default `exclude`, a prerelease matches only a branch that names a prerelease with the same major, minor, and patch. For example, `>=1.2.3-alpha <2` matches `1.2.3-beta` but not `1.3.0-beta`. A `!=` constraint never admits a prerelease.

`prerelease_policy::include` drops this filter, so `*`, `x`, and `X` match every version. Lower bounds then work as follows:

| Form | Lower bound under `include` | Example |
| --- | --- | --- |
| partial range, partial `>=`, `>`, `=` | starts at `-0` | `>=1.2` starts at `1.2.0-0`, `>1.2` at `1.3.0-0` |
| partial `~` and `^` | starts at `-0` | `~1.2` and `^1.2` match `1.2.0-alpha` |
| hyphen range | starts at `-0` unless the lower end has a prerelease | `1.2.3 - 2.3.4` matches `1.2.3-alpha` |
| complete comparator, complete `~` and `^` | keeps the release | `^0.2.3` and `~1.2.3` do not match `0.2.3-alpha` or `1.2.3-alpha` |

Partial `<` and `<=` and a partial upper hyphen end stop at `-0` under both policies. An explicit prerelease tag is always the exact bound.

### Range text

```cpp
std::string range_set<...>::to_string() const;

to_chars_result to_chars(char* first, char* last, const range_set<...>& range) noexcept;

std::basic_ostream<char, Traits>& operator<<(std::basic_ostream<char, Traits>& os, const range_set<...>& range);
```

`to_string`, `to_chars`, `operator<<`, and `std::formatter` write the expanded comparators, not the original text:

| Range | Text |
| --- | --- |
| `^1.2.3` | `>=1.2.3 <2.0.0-0` |
| `~1.2`, `1.2` | `>=1.2 <1.3.0-0` |
| `>1.2` | `>=1.3` |
| `^0.2.3` | `>=0.2.3 <0.3.0-0` |
| `1.2.3 - 2` | `1.2.3 - 2` |
| `v1.2.3+build \|\| *` | `1.2.3 \|\| *` |
| default-constructed `range_set` | `<0.0.0-0`, which also matches nothing |

- Comparators are separated by one space and branches by ` || `. Build metadata is dropped.
- A lower bound that starts at `-0` under `include` keeps the shorthand that produces it: `>=1` or `>=1.2` when its patch is 0, otherwise a hyphen range such as `1.2.3 - 2`.
- If the output fits `SEMVER_MAX_INPUT_LENGTH`, parsing it with the same component types preserves all matches and query results under both policies. Expanded text can exceed the limit even when the input fits. For example, `9 9 9` expands from 5 to 41 bytes.
- If the buffer is too small, `to_chars` writes nothing and returns `value_too_large` with `ptr == last`. Size it from `to_string().size()` or retry with a larger one.

### Range utilities

```cpp
bool satisfies(const version<...>& value, std::string_view range, prerelease_policy policy = prerelease_policy::exclude) noexcept;

ForwardIt min_satisfying(ForwardIt first, ForwardIt last, const range_set<...>& range, prerelease_policy policy = prerelease_policy::exclude);

ForwardIt max_satisfying(ForwardIt first, ForwardIt last, const range_set<...>& range, prerelease_policy policy = prerelease_policy::exclude);

std::optional<version<...>> min_version(const range_set<...>& range, prerelease_policy policy = prerelease_policy::exclude);

bool intersects(const range_set<...>& lhs, const range_set<...>& rhs, prerelease_policy policy = prerelease_policy::exclude);

bool gtr(const version<...>& value, const range_set<...>& range, prerelease_policy policy = prerelease_policy::exclude);

bool ltr(const version<...>& value, const range_set<...>& range, prerelease_policy policy = prerelease_policy::exclude);

bool subset(const range_set<...>& sub, const range_set<...>& dom, prerelease_policy policy = prerelease_policy::exclude);
```

| Function | Returns |
| --- | --- |
| `satisfies(v, text)` | whether the text parses in `v`'s component types and matches `v` |
| `min_satisfying`, `max_satisfying` | the lowest or highest matching element, or `last` |
| `min_version` | the lowest match that fits the range's types, or `std::nullopt` |
| `intersects` | whether the two ranges share a version |
| `gtr`, `ltr` | whether the range matches something and `v` is above (`gtr`) or below (`ltr`) every match |
| `subset(sub, dom)` | whether `dom` matches every version that `sub` matches. A range that matches nothing is a subset of any range |

**`satisfies` with text** returns `false` both for invalid text and for no match. It validates the whole text on every call, including branches after a match, and stores nothing. For text from users or configuration files:

- parse once with `try_parse_range` and call `contains` for each version
- report errors with `diagnose_range<I1, I2, I3>`, using the same component types as `try_parse_range` (the default is `std::uint32_t`)
- parse with wider types when bounds can exceed the version's types: a `version<std::uint8_t>` never satisfies `<256`

**Versions beyond the stored types.** `intersects`, `gtr`, `ltr`, and `subset` count them, `min_version` does not. For `range_set<std::uint8_t>`, `>1.2.255` has minimum `1.3.0`, and `>255.255.255` has no representable minimum but intersects itself.

**Prereleases.** Matches are those of `contains` with the given policy, and each range keeps its own prerelease rules.

- Under the default policy `gtr(1.2.3-beta, ^1)` is `false`: `1.5.0` matches and is greater.
- `subset(<1, >=0.0.0)` is `true` by default, because `<1` matches no prerelease. With `include` it is `false`: `0.0.0-alpha` matches only `<1`.
- `intersects` and `subset` accept ranges with different component types. Each range applies its own prerelease filter.

## Incrementing

```cpp
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
std::optional<version<I1, I2, I3>> inc(const version<I1, I2, I3>& value, version_change change, std::string_view prerelease = {});
```

```cpp
const semver::version<> current{1, 2, 3};
const auto next = semver::inc(current, semver::version_change::patch); // 1.2.4
```

The result is always greater than the input, or `std::nullopt`. Every change drops build metadata.

`std::nullopt` results:

- a tag with `major`, `minor`, or `patch`
- an invalid tag, `none`, or component overflow
- a tag that would not increase the version, such as `alpha` on `1.2.3-beta` or on `1.2.3-alpha.beta`

`major`, `minor`, and `patch` clear both qualifiers:

| Input | Change | Result | Why |
| --- | --- | --- | --- |
| `1.2.3` | `minor` | `1.3.0` | a release bumps like `bump_minor` |
| `1.2.3-rc.1` | `patch` | `1.2.3` | the prerelease is released, `bump_patch` gives `1.2.4` |
| `1.2.0-rc.1` | `minor` | `1.2.0` | patch is zero, so the prerelease is released |
| `1.0.0-rc.1` | `major` | `1.0.0` | minor and patch are zero |
| `1.2.3-rc.1` | `minor` | `1.3.0` | patch is not zero, so minor is bumped |

Common prerelease increments are shown below. See [differences from node-semver](#differences-from-node-semver) for tag changes and large numeric identifiers.

| Input | Change and tag | Result |
| --- | --- | --- |
| `1.2.3` | `prepatch` | `1.2.4-0` |
| `1.2.3` | `prepatch`, `"rc"` | `1.2.4-rc.0` |
| `1.2.3` | `prerelease` | `1.2.4-0` |
| `1.2.3` | `prerelease`, `"alpha"` | `1.2.4-alpha.0` |
| `1.2.3-alpha.9` | `prerelease` | `1.2.3-alpha.10` |
| `1.2.3-alpha.1.beta` | `prerelease` | `1.2.3-alpha.2.beta` |
| `1.2.3-alpha` | `prerelease` | `1.2.3-alpha.0` |
| `1.2.3-alpha.1` | `prerelease`, `"alpha"` | `1.2.3-alpha.2` |
| `1.2.3-alpha` | `prerelease`, `"beta"` | `1.2.3-beta.0` |

- `premajor`, `preminor`, and `prepatch` bump the component and start at `-0`, or `-<tag>.0` with a tag.
- `prerelease` increments the last numeric identifier at any length, or appends `.0`. On a release it bumps patch first.
- With a tag, `prerelease` keeps the incremented result when it continues the tag with a numeric identifier. Otherwise it gives `<tag>.0`.

To release `1.2.3-rc+ci` and keep the metadata as `1.2.3+ci`, use `without_prerelease()`.

## Literals

The `_semver` literal in `semver::literals` parses a version with the same grammar as `parse`:

```cpp
using namespace semver::literals;
const auto v = "1.2.3-alpha"_semver;
#if SEMVER_HAS_CONSTEVAL_LITERAL
static_assert([] { return "1.2.3-alpha"_semver.prerelease_tag() == "alpha"; }());
#endif
```

- The literal is available in every mode. `SEMVER_HAS_CONSTEVAL_LITERAL` tells whether it works in constant evaluation.
- At run time an invalid literal throws `std::invalid_argument`. Its `what()` shows the literal, position, and reason, such as `semver: invalid semver literal "1.2.x" at 4: invalid character`.
- In constant evaluation an invalid literal is a compile error.
- Keeping the returned version beyond constant evaluation, even in a `constexpr` variable, is not portable across standard libraries.

## Constants and feature flags

```cpp
#define SEMVER_VERSION_MAJOR ...
#define SEMVER_VERSION_MINOR ...
#define SEMVER_VERSION_PATCH ...
#define SEMVER_CONFIG_FILE "..."    // optional: a header included first
#define SEMVER_MAX_INPUT_LENGTH 512 // configurable
#define SEMVER_THROW(msg) ...       // optional error handler
#define SEMVER_NOEXCEPTION          // optional: abort instead of throwing
#define SEMVER_HAS_CONSTEXPR 0-or-1
#define SEMVER_HAS_CONSTEXPR_CORE 0-or-1
#define SEMVER_HAS_CONSTEXPR_OPTIONAL 0-or-1
#define SEMVER_HAS_CONSTEXPR_RANGES 0-or-1
#define SEMVER_HAS_CONSTEVAL_LITERAL 0-or-1

inline constexpr std::size_t max_input_length;
inline const version<> library_version;
```

See [configuration](limitations.md#configuration-and-input-size), [Exceptions](limitations.md#exceptions), and [`constexpr` support](limitations.md#constexpr-support).

## Differences from node-semver

Compared with [node-semver 7.8.5](https://github.com/npm/node-semver). `prerelease_policy::include` corresponds to its `includePrerelease` option. `min_version` and `intersects` can also differ from the corresponding node-semver queries. See the [query comparison tables](../tools/npm-check/README.md#query-differences) for examples.

### Range syntax and matching

| Topic | This library | node-semver |
| --- | --- | --- |
| Grammar | a [smaller grammar](limitations.md#range-grammar), plus `!=`. All bounds must fit the component types | the full npm grammar |
| `^=1.2.3` | invalid | means `^1.2.3` |
| `=` on a hyphen end | allowed before either end, as in `=1.2.3 - 2` and `1.2.3 - =2.3.4` | rejected before a complete lower end, and by default before a complete upper end without a prerelease |
| Large bounds | up to `UINT64_MAX` with `std::uint64_t`, so `>=9007199254740992` parses | rejects components above `Number.MAX_SAFE_INTEGER` |
| Long numeric prerelease identifiers | compare exactly, so `1.2.3-9007199254740993` satisfies `>1.2.3-9007199254740992` | converted to JavaScript numbers, which compare equal |
| OR branches | keep their own prerelease rules: `~1.2.3-alpha \|\| *` matches `1.2.3-alpha` by default | `*` absorbs the other branches |
| Release lower bounds | kept: `0 >=0.0.0-alpha` does not match `0.0.0-beta` by default | the `0.0.0` bound is dropped |

**`gtr` and `ltr`** compare `v` with every match. node-semver compares it with one bound per side of each branch, so it:

- returns `true` for a range that matches nothing, such as `<0.0.0-0`
- can return `true` for both queries, as for `1.2.3-beta` and `1.x`, or for `1.0.0` and `~1.2.3 >=0.0.1`
- returns `false` where this library returns `true`: for a branch that matches nothing, as in `gtr(3.0.0, ^1 || >=3 <3)`, for a prerelease below every match, as in `ltr(0.0.0-alpha, <1.0.0)`, and depending on comparator order, as in `gtr(2.0.0, 1.2.3 - 1.2.3)`

**`subset`** checks every version that `sub` matches against all branches of `dom` together. node-semver requires each branch of `sub` to fit one branch of `dom`, so it:

- gives `false` for `>=1 <3` and `>=1 <2 || >=2 <3`, and can give `false` for a `sub` that matches nothing, such as `<0.0.0-0`
- gives `false` for `<1` and `>=0.0.0` under the default policy
- gives `true` for `1.2.3-0 1.x` and `1.2.3` under the default policy, although `1.2.3-0` matches only the first range

### Version parsing and comparison

| Operation | This library | node-semver |
| --- | --- | --- |
| Strict parsing | a bare version only: `valid("v1.2.3")` and `valid(" 1.2.3 ")` are `false`. Use `clean` | `valid` also accepts a leading `v` and surrounding whitespace |
| Input length | `max_input_length` bytes for versions and ranges, 512 by default | 256 characters per version, no limit on ranges |
| Core components | up to `UINT64_MAX` with `std::uint64_t` | up to `Number.MAX_SAFE_INTEGER` |
| `compare` and `diff` | numeric prerelease identifiers compare exactly at any length | `1.2.3-9007199254740993` and `1.2.3-9007199254740992` compare equal |
| `compare_with_build` | numeric identifiers compare exactly. Metadata equal by value compares as text | `+99999999999999999999` and `+100000000000000000000` compare equal, and the first pair equal by value ends the comparison, so `+007.b` equals `+7.a` |

### `inc`

| Case | This library | node-semver |
| --- | --- | --- |
| a tag that would not increase the version, as `alpha` on `1.2.3-beta` | `std::nullopt` | can return a lower version, here `1.2.3-alpha.0` |
| a tag with `major`, `minor`, or `patch` | `std::nullopt` | ignores the tag |
| numeric identifiers from `2^53 - 1` up | incremented exactly: `1.0.0-9007199254740991` gives `1.0.0-9007199254740992` | treated as text, so an earlier number is incremented or `.0` appended |
| continuing a tag | needs a decimal identifier after the tag: `inc(1.2.3-alpha.0x1.3, prerelease, "alpha")` is `std::nullopt` | also accepts JavaScript numbers such as `1e5` and `0x1`, giving `1.2.3-alpha.0x1.4` |
| `identifierBase` argument, `release` increment | not available | available |

### `clean` and `coerce`

| Input or option | This library | node-semver |
| --- | --- | --- |
| `clean` prefixes | one optional `=`, then one optional `v` or `V`, with whitespace around each | any run of `=` and lowercase `v`. Accepts `v=1.2.3` and `vv1.2.3`, rejects `V1.2.3` and `= v 1.2.3` |
| `clean("v1.2.3+ci")` | `1.2.3+ci` | `1.2.3` |
| Whitespace in `clean`, `coerce`, and ranges | ASCII only. `coerce_mode::search` skips other text before a number | also Unicode spaces |
| Searching text | `coerce` reads from the start, so `coerce("version 1.2")` is `std::nullopt`. `coerce_mode::search` finds `1.2.0` | searches by default and has an `rtl` option |
| Oversized components in search | skips an oversized major, stops before an oversized minor or patch | skips or cuts runs longer than 16 digits, and returns `null` for a component above `Number.MAX_SAFE_INTEGER` |
| Leading zeros | allowed: `coerce("01.07.02")` gives `1.7.2`, and `"tag v01.2 then 1.2.3"` in search mode gives `1.2.0` | `null` when the first match has a leading zero, without trying later numbers |
| A suffix after the version | kept only when the whole rest of the text is a valid suffix: `coerce("1.2.3-rc.1")` gives `1.2.3-rc.1` | dropped by default. With `includePrerelease` it keeps the valid start, so `"pkg@1.2.3-rc.1 released"` gives `1.2.3-rc.1` there and `1.2.3` here |
