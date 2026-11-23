# Reference

Include the header to use the library:

```cpp
#include <semver.hpp>
```

The API requires C++17. See [limitations](limitations.md) for input limits and [compile-time support](limitations.md#constexpr-support).

## Synopsis

- [`version`](#version) represents and transforms a semantic version.
- [Result types](#result-types) and [diagnostics](#diagnostics) report parse errors and their positions.
- [Parsing](#parsing) validates, cleans, or coerces version strings.
- [Comparison](#comparison) implements SemVer precedence and reports version changes.
- [Serialization](#serialization) writes versions to strings, buffers, streams, and formatters.
- [Ranges](#ranges) parses and evaluates version constraints.
- [Incrementing](#incrementing) applies release and prerelease increments.
- [Literals](#literals) parse versions written in source code.
- [Constants and feature flags](#constants-and-feature-flags) report library configuration.

## `version`

```cpp
template <typename I1 = std::uint32_t, typename I2 = I1, typename I3 = I1>
class version;
```

Component types must be unsigned integers without `const` or `volatile`. `bool` is not supported. They may differ. `version<>` uses `std::uint32_t` for all three.

### Construction

```cpp
version();

template <typename T1, typename T2, typename T3>
version(T1 major, T2 minor, T3 patch);

template <typename T1, typename T2, typename T3>
version(T1 major, T2 minor, T3 patch, std::string_view prerelease, std::string_view build = {});
```

The default value is `0.1.0`. Integral constructor arguments are checked before conversion. Negative or unrepresentable components throw `std::out_of_range`. Invalid prerelease or build identifiers throw `std::invalid_argument`.

Type deduction selects an unsigned type of at least 32 bits for each component, preserving the width of wider arguments:

```cpp
semver::version v{1, 2, 3}; // semver::version<std::uint32_t>
semver::version wide{std::uint64_t{5'000'000'000}, 2, 3};
// semver::version<std::uint64_t, std::uint32_t, std::uint32_t>
```

`try_make` performs the same checks without exceptions. It returns `std::nullopt` instead of throwing, which suits values read from a binary header or a build without exceptions:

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

Component types are not deduced from the arguments: they are `std::uint32_t` unless given explicitly, as with `try_parse`. `try_make(5000000000ull, 0, 0)` is therefore `std::nullopt`, while `version{5000000000ull, 0, 0}` deduces an `unsigned long long` major. Give only `I1`, `I2`, and `I3` explicitly. The other template parameters are deduced from the arguments and are not part of the interface.

Versions can be copied and moved.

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

Returned string views remain valid until the version is modified or destroyed.

### Transformations

```cpp
version bump_major() const;
version bump_minor() const;
version bump_patch() const;
version without_prerelease() const;
version without_build_metadata() const;
```

These functions return a new version. Bumps clear both qualifiers, reset lower components to zero, and throw `std::overflow_error` on overflow. Each `without_*` function removes only the named qualifier.

```cpp
const semver::version<> current{1, 2, 3, "rc.1", "ci"};
const auto next = current.bump_minor(); // 1.3.0
const auto release = current.without_prerelease(); // 1.2.3+ci
const auto reproducible = current.without_build_metadata(); // 1.2.3-rc.1
```

`swap(version&, version&)` is available through argument-dependent lookup and is `noexcept`.

## Result types

```cpp
struct from_chars_result {
  const char* ptr;
  std::errc ec;
  explicit operator bool() const noexcept;
};

struct to_chars_result {
  char* ptr;
  std::errc ec;
  explicit operator bool() const noexcept;
};
```

A result converts to `true` when `ec == std::errc{}`. Parse errors use `invalid_argument`, `result_out_of_range`, or `value_too_large`.

`ptr` points into the supplied input. On success it points past the consumed text, which may be a prefix for `from_chars`. On failure it does not always identify the first invalid character. Over-limit input reports `value_too_large` at the start.

Parsing preserves the output on failure, including allocation failures. Allocation exceptions propagate to the caller. See [`diagnostics_example.cpp`](../example/diagnostics_example.cpp) for byte offsets and safe handling of empty input.

`satisfies` returns `false` for both invalid syntax and a range that does not match. For range text from users or configuration files, parse the range first with `try_parse_range` to distinguish these outcomes, and use `diagnose_range` to report the error position. A parsed range can be reused for multiple versions.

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

`diagnose` and `diagnose_range` tell why `parse` into `version<I1, I2, I3>` or `range_set<I1, I2, I3>` fails. They use the same grammar and report the error that `parse` reports: `code()` equals the `ec` of `parse`, and `position` is the byte offset of its `ptr`. For valid text the reason is `none`, the diagnostic converts to `true`, and `position` is the text size. `message()` returns a short English description.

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

An `overflow` position follows `parse`. A version component points to its first digit beyond `std::uint64_t`, or to its last digit when it fits `std::uint64_t` but not the component type. A range operand beyond `std::uint64_t` points to that digit as well. Any other range bound that does not fit, including a computed one such as the upper bound of `^255` for `std::uint8_t`, points to the start of its term.

`hint` suggests what may help, and `hint_message()` returns it as a short English phrase, empty for `none`:

| Hint | When | Example |
|---|---|---|
| `use_clean` | `clean` accepts the version text | `v1.2.3`, `" 1.2.3 "` |
| `use_coerce` | `coerce` reads the version core, the error is not past its digits and dots, and `coerce` keeps a prerelease or build after them | `1.2`, `01.2.3`, `1.2.3.4`, `v1.2`, `1.2-rc` |
| `wider_type` | the text is valid with `std::uint64_t` components | `256.0.0` for `std::uint8_t` |
| `input_limit` | the text is longer than `max_input_length` | |

`coerce` keeps only what it reads, so `coerce("1.2.3.4")` gives `1.2.3`. An error in a prerelease or build gives `none`, because `coerce` would drop it.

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

All parsing respects the component types and `SEMVER_MAX_INPUT_LENGTH`.

- `parse` requires the whole string to be valid.
- `from_chars` reads the longest SemVer prefix, and `ptr` points past it. If no complete version prefix exists, it returns `invalid_argument` with `ptr == first`. A component that overflows its type gives `result_out_of_range` with `ptr` at the end of the prefix it read. Check `ptr == last` when the whole input must be a version: `"1.2.3-rc.01"` succeeds as `1.2.3-rc.0` with `ptr` before the final `1`. `SEMVER_MAX_INPUT_LENGTH` applies to the whole range `[first, last)`, not only to the prefix: a 600-byte buffer that starts with `"1.2.3 "` gives `value_too_large` with `ptr == first`. Pass a `last` no further than `first + semver::max_input_length` when the version is at the start of a longer buffer.
- `try_parse` returns `std::nullopt` on a parse error.
- `from_string` throws `std::system_error` on a parse error. Its `code()` holds the `ec` of `parse`. Its `what()` shows the input (at most 64 bytes, escaped), the position, the reason, and the hint of `diagnose`, for example `semver: invalid version "v1.2.3" at 0: invalid character (semver::clean accepts it)`. The standard library appends the text of the code. See [Exceptions](limitations.md#exceptions) for the other throwing operations.
- `valid` checks whether the whole string is valid and fits the chosen limits.

`parse` and `from_chars` leave `output` unchanged on failure. Parsing may allocate, and allocation exceptions propagate to the caller.

```cpp
semver::version<> v;
const auto result = semver::parse("1.2.3-alpha+build.7", v);
if (!result) {
  // result.ec holds the error, and v is unchanged.
}
```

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

`clean` removes outer ASCII whitespace (spaces, tabs, and line breaks, as in ranges), an optional `=`, and an optional `v`/`V`, in that order. Whitespace between prefixes is allowed. It then parses strictly, so `clean("v1.2.3\n")` gives `1.2.3`.

`coerce` skips the same leading whitespace and prefixes, accepts leading zeros in the numeric components, and fills missing minor or patch components with zero. It reads from the start and ignores trailing text after the components. It keeps the prerelease and build metadata only when they are valid and nothing follows them, not even whitespace. Otherwise it returns only `MAJOR.MINOR.PATCH`, and that release compares greater than the prerelease it came from:

```cpp
const auto a = semver::coerce("1.2.3-rc.1+b");   // 1.2.3-rc.1+b
const auto b = semver::coerce("1.2.3-rc.1\n");   // 1.2.3: the suffix is followed by a line break
const auto c = semver::coerce("1.0.0-rc.01");    // 1.0.0: leading zero in the prerelease
const auto d = semver::coerce("1.2 is current"); // 1.2.0
```

Use `clean` for Git tags and user input such as `v1.2.3`, and `coerce` for partial or zero-padded versions such as `1.2` or `01.07.02`, instead of trimming the text by hand. Where the prerelease matters, prefer `clean` or `parse`, which reject such input instead of dropping the suffix.

Prefixes and whitespace accepted before `1.2.3`, compared with range operands:

| Input | `parse`, `valid` | `clean`, `coerce` | `coerce_mode::search` | Range operand |
| --- | --- | --- | --- | --- |
| `1.2.3` | yes | yes | yes | yes |
| `1.2.3` with outer ASCII whitespace | no | yes | yes | yes |
| `v1.2.3` | no | yes | yes | yes |
| `V1.2.3` | no | yes | yes | no |
| `=1.2.3`, `=v1.2.3`, `= 1.2.3` | no | yes | yes | yes |
| `v 1.2.3`, `= v 1.2.3` | no | yes | yes | no |
| `v=1.2.3`, `vv1.2.3`, `==1.2.3` | no | no | yes | no |

`coerce_mode::search` finds `1.2.3` after any text, so it accepts every row.

By default `coerce` does not search for a version inside text, and `coerce(input, coerce_mode::start)` is the same call. `coerce_mode::search` reads from each number that does not follow a digit, as node-semver does, and returns the first result. A major that overflows or does not fit the component type is skipped, and the search continues. A minor or patch that does not fit ends the version there. `SEMVER_MAX_INPUT_LENGTH` limits the whole text, so cut a long log line before searching it:

```cpp
using semver::coerce_mode;
const auto e = semver::coerce("refs/tags/v1.2.3", coerce_mode::search);           // 1.2.3
const auto f = semver::coerce("pkg@1.2.3-rc.1", coerce_mode::search);             // 1.2.3-rc.1
const auto g = semver::coerce<std::uint8_t>("v300 or 1.2", coerce_mode::search);  // 1.2.0
const auto h = semver::coerce<std::uint8_t>("1.300.2", coerce_mode::search);      // 1.0.0
```

`clean` reads `git describe` output such as `v1.2.3-4-gabc1234` as the prerelease `1.2.3-4-gabc1234`, which sorts below `1.2.3`. To get the tagged version, remove `-<count>-g<hash>` first.

```cpp
const auto strict = semver::try_parse("1.0"); // std::nullopt: strict parsing requires MAJOR.MINOR.PATCH
const auto loose = semver::coerce("1.0");     // 1.0.0
```

## Comparison

All relational operators accept versions with different component types. They implement SemVer precedence and ignore build metadata.

```cpp
bool operator==(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator!=(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator<(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator<=(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator>(const version<...>& lhs, const version<...>& rhs) noexcept;
bool operator>=(const version<...>& lhs, const version<...>& rhs) noexcept;
```

On C++20, when the standard library provides `<compare>`, `operator<=>` returns `std::weak_ordering`. The other comparison operators are always available. Versions that differ only in build metadata are equivalent.

### Comparison utilities

```cpp
int compare(const version<...>& lhs, const version<...>& rhs) noexcept;
int compare_with_build(const version<...>& lhs, const version<...>& rhs) noexcept;
```

Both functions return `-1`, `0`, or `1`. `compare` uses SemVer precedence. `compare_with_build` breaks ties of precedence with build metadata, ordered like node-semver `compareBuild`: identifiers compare as in prerelease precedence, so `1.2.3+10` is greater than `1.2.3+9`, and a version without metadata comes first. Numeric identifiers may have leading zeros in build metadata. They compare by value. When all identifiers are equal by value, the whole metadata is compared as text, so `+007` comes before `+7` and only identical metadata gives `0`.

```cpp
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

version_change diff(const version<...>& lhs, const version<...>& rhs) noexcept;
```

`diff` names the change that leads from the older version to the newer one, as node-semver does. It ignores build metadata and returns `none` for equal precedence. Usually that is the first differing component, with a `pre*` value when the newer version is a prerelease. When both are prereleases of the same version, it returns `prerelease`. A release of the same version as an older prerelease names the change that releases it: `patch` for `1.2.3-alpha` and `1.2.3`, and `minor` for `1.2.0-alpha` and `1.2.0`. An older prerelease with zero minor and patch gives `major` for any newer release, as for `1.0.0-alpha` and `1.1.1`. Use the same enum with `inc` to request a change. `inc(v, diff(v, w))` gives `w` when `w` is the release of the prerelease `v`, but not in general.

## Serialization

```cpp
template <typename I1, typename I2, typename I3>
to_chars_result to_chars(char* first, char* last, const version<I1, I2, I3>& value) noexcept;

template <typename Traits, typename I1, typename I2, typename I3>
std::basic_ostream<char, Traits>& operator<<(std::basic_ostream<char, Traits>& stream, const version<I1, I2, I3>& value);
```

`to_chars` writes without allocating or adding a null terminator. On success, `ptr` points past the written bytes, and it equals `last` when the version fills the buffer exactly, leaving no room for a terminator. A null, reversed, or undersized buffer returns `value_too_large` without writing.

`version::to_string()` returns the canonical `MAJOR.MINOR.PATCH[-prerelease][+build]` form.

`operator<<` writes to narrow character streams. Numeric base flags are ignored. Width and alignment apply to the whole version.

When available, `std::format("{}", value)` accepts standard string format options, including width, fill, alignment, and precision.

`std::hash<semver::version<...>>` ignores build metadata, just like equality. Versions that compare equal have equal hashes, also across component types.

## Ranges

This library defines the following range syntax. SemVer 2.0.0 does not define ranges.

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

Range bounds must fit the `range_set` component types. Versions tested against a range may use different or wider types and are compared without narrowing. A default-constructed `range_set` contains nothing. Use `*`, `x`, or `X` to match any release.

`parse` leaves `output` unchanged on failure and reports the error code and position in the input. A bound that does not fit returns `std::errc::result_out_of_range`. `try_parse_range` returns `std::nullopt` on a parse error.

Separate constraints with whitespace to require all of them (AND). Join branches with `||` to accept either (OR). All ASCII whitespace is accepted around ranges, between constraints, and after operators. Empty input and empty `||` branches are invalid.

- Use a complete version (`1.2.3`) or a partial version (`1` or `1.2`). Components are decimal integers without leading zeros.
- Comparison operators, `~`, and `^` accept complete or partial versions, except `!=`, which requires a complete version. `~>` and `~=` are spellings of `~`.
- `*`, `x`, and `X` replace a component and every component after it: `1.x`, `1.2.*`, `1.x.x`, or `*.*.*`. A wildcard component counts as omitted, so `>=1.x` means `>=1` and `~1.2.x` means `~1.2`.
- A hyphen range `A - B` matches from `A` through `B` and forms a whole `||` branch. Its ends take no operator other than an optional `=` and may be complete, partial, or wildcard versions. The hyphen needs whitespace on both sides, because `1.2.3-2` is a prerelease.
- Prerelease tags require a complete version. Build metadata is accepted only after a complete version and is ignored, as in precedence: `1.2.3+build` means `1.2.3`.
- A version may start with one lowercase `v`, as in `v1.2.3` or `>=v1.2`. Version parsing does not accept it.

The table shows bounds for the default policy. See [Prerelease matching](#prerelease-matching) for `prerelease_policy::include`.

| Form | Expansion or effect |
| --- | --- |
| `*`, `x`, or `X` | no bounds |
| `>=*`, `<=*`, `=*`, `~*`, or `^*` | no bounds |
| `>*` or `<*` | matches nothing |
| `1.2.3` | `=1.2.3` |
| `1`, `1.x`, or `1.x.x` | `>=1.0.0 <2.0.0-0` |
| `1.2`, `1.2.*`, or `1.2.x` | `>=1.2.0 <1.3.0-0` |
| `>=1.2` | `>=1.2.0` |
| `<2` | `<2.0.0-0` |
| `>1.2` | `>=1.3.0` |
| `<=1.2` | `<1.3.0-0` |
| `=1.2` | same as `1.2` |
| `!=1.2.3` | excludes `1.2.3` by SemVer precedence without enabling prerelease matching |
| `~1` | `>=1.0.0 <2.0.0-0` |
| `~1.2` | `>=1.2.0 <1.3.0-0` |
| `^1.2` | `>=1.2.0 <2.0.0-0` |
| `^0.2.3` | `>=0.2.3 <0.3.0-0` |
| `^0.0.3` | `>=0.0.3 <0.0.4-0` |
| `1.2.3 - 2.3.4` | `>=1.2.3 <=2.3.4` |
| `1.2 - 2` | `>=1.2.0 <3.0.0-0` |
| `* - 2.3` | `<2.4.0-0` |
| `v1.2.3` | same as `1.2.3` |
| `>=1.2.3+build` | same as `>=1.2.3` |

```cpp
const auto range = semver::try_parse_range(" >=1.2 <2 || ~3.1 ");
assert(range);

assert(range->contains(semver::version<>{1, 5, 0}));
assert(!range->contains(semver::version<>{2, 0, 0}));
```

### Prerelease matching

```cpp
enum class prerelease_policy : std::uint8_t {
  exclude,
  include
};
```

By default, a prerelease must satisfy all constraints in a branch that explicitly names a prerelease with the same major, minor, and patch. A `!=` constraint does not enable prerelease matching.

For example, `>=1.2.3-alpha <2` can match `1.2.3-beta`, but not `1.3.0-beta`.

`prerelease_policy::include` removes this filter, so `*`, `x`, and `X` match every version. Shorthand bounds work as follows:

- Partial ranges and partial `>=`, `>`, and `=` constraints start at `-0`. For example, `>=1.2` starts at `1.2.0-0` and `>1.2` starts at `1.3.0-0`.
- Partial `<` and `<=` constraints end at `-0`, so `<2` means `<2.0.0-0` and `<=1.2` means `<1.3.0-0`.
- Partial caret and tilde ranges start at `-0`, so `^1.2` and `~1.2` match `1.2.0-alpha`.
- Hyphen ranges start at `-0` unless the lower end has a prerelease tag, so `1.2.3 - 2.3.4` matches `1.2.3-alpha`. A partial upper end ends at `-0`, as with `<=`.
- Complete comparators and complete caret and tilde ranges keep their release lower bound, so `^0.2.3` and `~1.2.3` do not match `0.2.3-alpha` or `1.2.3-alpha`.

An explicit prerelease tag always remains the exact bound.

Partial, tilde, and caret ranges exclude the next version line and its prereleases. For example, `1.2` ends at `<1.3.0-0`.

### Range text

```cpp
std::string range_set<...>::to_string() const;

to_chars_result to_chars(char* first, char* last, const range_set<...>& range) noexcept;

std::basic_ostream<char, Traits>& operator<<(std::basic_ostream<char, Traits>& os, const range_set<...>& range);
```

`to_string`, `to_chars`, `operator<<`, and `std::formatter` write the expanded comparators, not the original text. Comparators are separated by one space and branches by ` || `. Parsing the text into the same component types gives the same comparators, so matching, `min_version`, and `intersects` give the same answers under both policies. The exception is a default-constructed `range_set`, which has no branches and writes `<0.0.0-0`, a range that also matches nothing. The text can be several times longer than the input, and when it exceeds `SEMVER_MAX_INPUT_LENGTH` it does not parse. A chain of single-digit partial versions grows the most: `9` becomes `>=9 <10.0.0-0` (13 bytes), and `9 9 9` (5 bytes) becomes 41 bytes, so `n` bytes of such input give `7 * n + 6` bytes of text. Size a `to_chars` buffer from `to_string().size()`, or retry with a larger buffer on `value_too_large`.

A lower bound that starts at `-0` under `prerelease_policy::include` is written as the shorthand that produces it: `>=1.2` rather than `>=1.2.0`, or a hyphen range when the lower end has a nonzero patch. Build metadata of bounds is not kept. `to_chars` writes nothing and returns `std::errc::value_too_large` with `ptr == last` when the buffer is too small.

| Range | Text |
| --- | --- |
| `^1.2.3` | `>=1.2.3 <2.0.0-0` |
| `~1.2` | `>=1.2 <1.3.0-0` |
| `1.2` | `>=1.2 <1.3.0-0` |
| `>1.2` | `>=1.3` |
| `^0.2.3` | `>=0.2.3 <0.3.0-0` |
| `1.2.3 - 2` | `1.2.3 - 2` |
| `v1.2.3+build \|\| *` | `1.2.3 \|\| *` |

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

`satisfies` gives the same result as parsing the range into the version's component types and calling `contains`, and returns `false` on a parse error. Bounds must therefore fit the version's types: `satisfies(semver::version<std::uint8_t>{1, 2, 3}, "<256")` is `false` because `256` does not fit. Parse the range with `try_parse_range` into wider types to match such text. Without explicit types `diagnose_range` checks the text for `std::uint32_t` components, so call `diagnose_range<I1, I2, I3>` with the version's types to diagnose a `false` from `satisfies`. It checks the version while parsing, so it does not store the range. The whole text is validated on every call, including the branches after a matching one. To reuse a parsed range, call `range.contains(value, policy)`. `min_satisfying` and `max_satisfying` return `last` when no element matches.

`min_version` returns the lowest matching version that fits the range's component types, or `std::nullopt` if none does. For `range_set<std::uint8_t>`, `>1.2.255` has minimum `1.3.0`, while `>255.255.255` has no representable match.

`intersects` checks whether two ranges share any version. Their component types may differ, and each range applies its own prerelease filter. The shared version need not fit the stored types: two `range_set<std::uint8_t>` values parsed from `>255.255.255` still intersect.

`gtr` returns `true` if the range matches at least one version and `value` is greater than every version it matches. `ltr` is the same with less. A range that matches nothing gives `false` for both. Matched versions are those of `contains` with the given policy, including versions outside the stored types, as in `intersects`. Under the default policy `gtr(1.2.3-beta, ^1)` is `false`: `1.5.0` matches and is greater, although `1.2.3-beta` does not match.

`subset` returns `true` if `dom` matches every version that `sub` matches, with the same policy for both. Their component types may differ. Versions outside the stored types count, as in `intersects`. A range that matches nothing is a subset of any range. Under the default policy `subset(<1, >=0.0.0)` is `true` because `<1` matches no prerelease, while with `prerelease_policy::include` it is `false`.

### Differences from node-semver

The range syntax resembles [node-semver](https://github.com/npm/node-semver), but it is a separate, smaller language. `prerelease_policy::include` corresponds to its `includePrerelease` option. Compared with node-semver 7.8.5:

- This library supports a [smaller range grammar](limitations.md#range-grammar) and adds `!=`. All bounds, including shorthand expansions, must fit the chosen component types.
- With `std::uint64_t` components, bounds above `2^53 - 1` are accepted: `>=9007199254740992` parses into `range_set<std::uint64_t>`. node-semver rejects components above `Number.MAX_SAFE_INTEGER`.
- Numeric prerelease identifiers compare exactly at any length: `1.2.3-9007199254740993` satisfies `>1.2.3-9007199254740992`. node-semver converts them to JavaScript numbers, which compare equal there, so it does not match.
- `^=1.2.3` is invalid here. node-semver reads it as `^1.2.3`.
- A hyphen range accepts `=` before either complete end, as in `=1.2.3 - 2` and `1.2.3 - =2.3.4`. node-semver rejects `=` before a complete lower end. Under the default policy it also rejects `=` before a complete upper end without a prerelease tag.
- OR branches keep their own prerelease rules: `~1.2.3-alpha || *` matches `1.2.3-alpha` by default. node-semver lets `*` absorb the other branches.
- Release lower bounds are retained: `0 >=0.0.0-alpha` does not match `0.0.0-beta` by default. node-semver drops the `0.0.0` lower bound.
- `gtr` and `ltr` compare with every matched version. node-semver `gtr` and `ltr` compare with one bound per side of each branch. They can return `true` for a range that matches nothing, as for `<0.0.0-0`, and `true` for both `gtr` and `ltr`, as for `1.2.3-beta` and `1.x` or for `1.0.0` and `~1.2.3 >=0.0.1`. They can also return `false` where this library returns `true`: for a branch that matches nothing, as in `gtr(3.0.0, ^1 || >=3 <3)`, for a prerelease below every matched version, as in `ltr(0.0.0-alpha, <1.0.0)`, and depending on comparator order, as in `gtr(2.0.0, 1.2.3 - 1.2.3)`.
- `subset` checks every version that `sub` matches against all branches of `dom` together. node-semver requires each branch of `sub` to fit in a single branch of `dom`, so it gives `false` for `>=1 <3` and `>=1 <2 || >=2 <3`. It can also give `false` for a `sub` that matches nothing, as for `<0.0.0-0`, and gives `false` for `<1` and `>=0.0.0` under the default policy. It gives `true` for `1.2.3-0 1.x` and `1.2.3` under the default policy, although `1.2.3-0` matches the first range only.
- `min_version` and `intersects` can differ from node-semver's corresponding queries. See the [comparison tool](../tools/npm-check/README.md#query-differences) for examples.

Version functions with npm counterparts also differ:

- `parse`, `valid`, `try_parse`, and `from_string` accept no prefix and no outer whitespace: `valid("v1.2.3")` and `valid(" 1.2.3 ")` are `false`. node-semver `valid` accepts both and returns `1.2.3`. Use `clean` for such input.
- Versions and ranges may be up to `max_input_length` bytes long (512 by default). node-semver limits a version to 256 characters and does not limit a range.
- With `std::uint64_t` components, a version may have components above `2^53 - 1`. node-semver rejects such a version.
- Comparison and `diff` compare numeric prerelease identifiers of any length exactly. node-semver converts them to a JavaScript number, so `1.2.3-9007199254740993` and `1.2.3-9007199254740992` compare equal there.
- `inc` never returns a version that is not greater than its input: `inc(1.2.3-beta, prerelease, "alpha")` is `std::nullopt`, while node-semver gives `1.2.3-alpha.0` (see [Incrementing](#incrementing)). A tag with `major`, `minor`, or `patch` also gives `std::nullopt`, while node-semver ignores it. node-semver's `identifierBase` argument and `release` increment have no counterpart.
- `inc` increments numeric prerelease identifiers of any length exactly: `1.0.0-9007199254740991` gives `1.0.0-9007199254740992`. node-semver treats identifiers from `2^53 - 1` up as text, so it increments an earlier numeric identifier or appends `.0`.
- `inc` with a tag keeps the incremented prerelease only when the identifier after the tag is numeric. node-semver also keeps it for identifiers that JavaScript reads as a number, such as `1e5` or `0x1`: `inc(1.2.3-alpha.0x1.3, prerelease, "alpha")` gives `1.2.3-alpha.0x1.4` there and `std::nullopt` here.
- `compare_with_build` compares numeric build identifiers exactly and orders metadata that is equal by value as text. node-semver converts them to a JavaScript number and stops at the first pair equal by value, so `1.2.3+99999999999999999999` and `1.2.3+100000000000000000000` compare equal there, and so do `+007.b` and `+7.a`.
- `clean` removes one optional `=` followed by one optional `v` or `V`, with whitespace allowed around each. node-semver removes any run of `=` and lowercase `v`, so it accepts `v=1.2.3` and `vv1.2.3` and rejects `V1.2.3` and `= v 1.2.3`.
- `clean` keeps build metadata: `clean("v1.2.3+ci")` gives `1.2.3+ci`. node-semver gives `1.2.3`.
- `clean`, `coerce`, and ranges accept only ASCII whitespace. node-semver also accepts Unicode spaces such as a no-break space. `coerce_mode::search` skips them like any other text before a number.
- `coerce` reads from the start of the text and does not search for a version inside it: `coerce("version 1.2")` is `std::nullopt`, while node-semver finds `1.2.0`. `coerce_mode::search` finds it. node-semver's `rtl` option has no counterpart.
- `coerce_mode::search` skips a major that does not fit the component type and ends the version before a minor or patch that does not fit, as node-semver does with a number longer than 16 digits. node-semver accepts a component of up to 16 digits and returns `null` when it exceeds `Number.MAX_SAFE_INTEGER`.
- `coerce` accepts leading zeros in the components: `coerce("01.07.02")` gives `1.7.2`. node-semver returns `null` when the first match has a leading zero and does not try later numbers, so `"tag v01.2 then 1.2.3"` gives `null` there and `1.2.0` here with `coerce_mode::search`.
- `coerce` keeps a valid prerelease and build metadata: `coerce("1.2.3-rc.1")` gives `1.2.3-rc.1`. node-semver keeps them only with `includePrerelease` and otherwise gives `1.2.3`. This library keeps the suffix only when the whole rest of the text is a valid suffix. With `includePrerelease`, node-semver keeps the valid start of the suffix: `"pkg@1.2.3-rc.1 released"` gives `1.2.3-rc.1` there and `1.2.3` here.

## Incrementing

```cpp
template <typename I1, typename I2, typename I3>
std::optional<version<I1, I2, I3>> inc(const version<I1, I2, I3>& value, version_change change, std::string_view prerelease = {});
```

```cpp
const semver::version<> current{1, 2, 3};
const auto next = semver::inc(current, semver::version_change::patch);
```

For `major`, `minor`, and `patch`, the prerelease argument must be empty, and a non-empty one returns `std::nullopt`. Other changes accept a complete prerelease tag. Invalid tags, unsupported changes (including `none`), and component overflow return `std::nullopt`.

`major`, `minor`, and `patch` clear both qualifiers. For a release they work like the corresponding `bump_*` member. A prerelease whose components below the requested one are already zero is released instead, as in node-semver: `1.2.3-rc.1` gives `1.2.3` for `patch`, `1.2.0-rc.1` gives `1.2.0` for `minor`, and `1.0.0-rc.1` gives `1.0.0` for `major`. Otherwise the component is bumped: `1.2.3-rc.1` gives `1.3.0` for `minor`. The `bump_*` members always bump, so `bump_patch()` of `1.2.3-rc.1` gives `1.2.4`.

Every change drops build metadata: `inc(1.2.3-rc.1+ci.7, patch)` gives `1.2.3` and `inc(1.2.3-rc.1+ci.7, prerelease)` gives `1.2.3-rc.2`. To keep the metadata of a release, use `without_prerelease()`, which gives `1.2.3+ci.7`.

Prerelease changes follow node-semver. Without a tag, `premajor`, `preminor`, and `prepatch` start the prerelease at `0`. `prerelease` increments the last numeric identifier of the prerelease (`alpha.9` becomes `alpha.10` and `alpha.1.beta` becomes `alpha.2.beta`), or appends `.0` when there is none. Numeric identifiers of any length are incremented exactly. For a release, `prerelease` bumps patch and adds `-0`.

With a tag, `premajor`, `preminor`, and `prepatch` give the tag followed by `.0`: `inc(1.2.3, prepatch, "rc")` gives `1.2.4-rc.0`. `prerelease` first increments as above and keeps the result when it continues the tag with a numeric identifier: `1.2.3-alpha.1` with `alpha` becomes `1.2.3-alpha.2`. Otherwise the result is the tag followed by `.0`: `1.2.3` with `alpha` becomes `1.2.4-alpha.0`, and `1.2.3-alpha` with `beta` becomes `1.2.3-beta.0`.

The result is always greater than the input, or `std::nullopt`. A tag that would not increase the version returns `std::nullopt`, as for `1.2.3-beta` with `alpha` and `1.2.3-alpha.beta` with `alpha`.

## Literals

The `_semver` literal in `semver::literals` parses a version with the same grammar as `parse`:

```cpp
using namespace semver::literals;
const auto v = "1.2.3-alpha"_semver;
#if SEMVER_HAS_CONSTEVAL_LITERAL
static_assert([] { return "1.2.3-alpha"_semver.prerelease_tag() == "alpha"; }());
#endif
```

At run time an invalid literal throws `std::invalid_argument` (`from_string` throws `std::system_error`). Its `what()` shows the literal, the position, and the reason, such as `semver: invalid semver literal "1.2.x" at 4: invalid character`. When `SEMVER_HAS_CONSTEVAL_LITERAL == 1`, the literal also works in constant evaluation, as in the `static_assert` above, and an invalid literal there is a compile error. Letting the returned version escape constant evaluation, even into a `constexpr` variable, is not portable across standard libraries.

## Constants and feature flags

```cpp
#define SEMVER_VERSION_MAJOR ...
#define SEMVER_VERSION_MINOR ...
#define SEMVER_VERSION_PATCH ...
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

Define `SEMVER_CONFIG_FILE` to a quoted header path before including `semver.hpp` to load configuration first. See [limitations](limitations.md#configuration-and-input-size). To report errors without exceptions, see [Exceptions](limitations.md#exceptions).
