# Limitations

## Component types

`version<I1, I2, I3>` and `range_set<I1, I2, I3>` take unsigned integer types. The default is `std::uint32_t`.

- Not supported: `bool` and `const` or `volatile` types. Character types such as `char16_t` compile, as in 1.0.x, but are outside the supported interface.
- The parser reads `major`, `minor`, and `patch` as unsigned values of up to 64 bits, even with a wider component type. Numeric prerelease and build identifiers can use any number of digits within the input length limit.
- Use a wider type when a component or a range bound can exceed `UINT32_MAX`.

Out-of-range values:

| Operation | Result |
| --- | --- |
| constructor | throws `std::out_of_range` |
| `try_make`, `try_parse` | `std::nullopt` |
| `parse` | `std::errc::result_out_of_range` |
| `bump_major`, `bump_minor`, `bump_patch` | throws `std::overflow_error` |
| `inc` | `std::nullopt` |

`inc` and `bump_*` also differ for prereleases. See [Incrementing](reference.md#incrementing).

Range bounds must fit the `range_set` types, including bounds generated from shorthand:

- `range_set<std::uint8_t>` rejects `255`, because its upper bound is `<256.0.0-0`.
- `satisfies` parses the range in the version's types, so a `version<std::uint8_t>` never satisfies `<256`.
- To test a narrow version against such a range, parse the range with wider types and call `contains`.

## Configuration and input size

`SEMVER_MAX_INPUT_LENGTH` limits parser input. The default is 512 bytes.

- The limit covers the whole input, including prefixes and whitespace. Longer input is rejected before parsing.
- For `from_chars`, the limit covers the entire `[first, last)` buffer, even when the version occupies only the first few bytes. If a larger buffer contains a delimited version field, pass the bounds of that field.
- It must be a positive integer constant expression that fits `std::size_t`. Zero, a negative value, or a value that does not fit fails to compile.
- The configured value is `semver::max_input_length`.
- The limit applies only to parsing. A version built with a constructor, `try_make`, or `inc` can be longer, and so can range text. Such text does not parse back.

Define the macro before including the header, or put it in a configuration header:

```cpp
#define SEMVER_CONFIG_FILE "my_semver_config.hpp"
#include <semver.hpp>
```

```cpp
// my_semver_config.hpp
#define SEMVER_MAX_INPUT_LENGTH 1024
```

Use the same configuration, language standard, standard library mode (including `_GLIBCXX_DEBUG`), and `NDEBUG` setting in every translation unit that includes `semver.hpp`.

`clean`, `coerce`, and ranges accept only ASCII whitespace. Unicode spaces such as a no-break space are invalid characters. `coerce_mode::search` skips them like any other text before a number.

## Exceptions

By default these operations throw:

| Operation | Exception | Cause |
| --- | --- | --- |
| `version` constructors | `std::out_of_range` | a negative component or one that does not fit its type. The message names it, such as `semver: minor out of range` |
| `version` constructors | `std::invalid_argument` | an invalid prerelease or build identifier |
| `from_string` | `std::system_error` | any parse error. `code()` holds the `ec` of `parse`. `what()` shows the input, position, reason, and hint |
| `_semver` literal | `std::invalid_argument` | any parse error, including a component that does not fit `std::uint32_t`. `what()` shows the literal, position, and reason |
| `bump_major`, `bump_minor`, `bump_patch` | `std::overflow_error` | the bumped component would overflow |

To handle invalid input without exceptions, use `parse` for an error code, `try_parse` or `try_parse_range` for an optional result, and `diagnose` or `diagnose_range` for the reason. These and all other functions that return a result never throw for invalid input and never call `SEMVER_THROW`: `from_chars`, `valid`, `satisfies`, `clean`, `coerce`, `inc`, `try_make`, and the range queries.

Operations that allocate can still throw. In MSVC iterator-debug builds, allocation failure in a `noexcept` container constructor calls `std::terminate`.

### Builds without exceptions

With `-fno-exceptions`, MSVC `/EHs-c-`, `cl` without an `/EH` option, or `SEMVER_NOEXCEPTION` defined, these errors call `std::abort()`.

To use your own handler, define `SEMVER_THROW(msg)` before including `semver.hpp`, either directly or in the configuration header. The library calls it for the errors listed above, even when compiler exceptions are enabled.

```cpp
// my_semver_config.hpp
[[noreturn]] void report_semver_error(const char* message);
#define SEMVER_THROW(msg) report_semver_error(msg)
```

The handler contract:

- The handler must never return. Otherwise the caller continues with an invalid value: `from_string("1.2")` gives `0.1.0`, and `version<std::uint8_t>{300, 2, 3}` gives `44.2.3`.
- Use a single call to a `[[noreturn]]` function so the macro can appear inside `constexpr` functions.
- `msg` is a fixed string literal such as `semver: invalid version`, without the input. Call `diagnose` or `diagnose_range` for the position and reason.

## Range grammar

Range syntax is defined by this library, not by SemVer 2.0.0. See [Ranges](reference.md#ranges) for the supported forms and [Differences from node-semver](reference.md#differences-from-node-semver) when porting ranges from npm.

Common reasons for rejection:

| Rule | Rejected examples |
| --- | --- |
| Every input and every `\|\|` branch needs a term | empty text, whitespace only, `\|\|`, `>=1 \|\|`, `\|\| >=1` |
| Use a supported operator and prefix | `==1`, `^=1`, `~>=1`, `> =1`, `V1.2.3`, `vv1.2.3`, `v=1.2.3`, `vx` |
| Separate terms with whitespace, write decimals without leading zeros | `1, 2`, `01.2.3` |
| A hyphen range occupies a whole branch. Put whitespace on both sides of the hyphen. Only `=` may prefix an endpoint as an operator | `1 -2`, `~1 - 2`, `1 - 2 <3`, `>=1 2 - 3` |
| Qualifiers need a complete version, build metadata appears once | `1.2-alpha`, `1.2+build`, `1.x+build`, `1.2.3+b+c`, `1.2.3 +b` |
| Only wildcards follow a wildcard | `1.x.3`, `~1.x.3`, `1.x.x-alpha` |
| `!=` needs a complete version | `!=1.2`, `!=*` |

Other range facts:

- `*`, `x`, and `X` match every release by default and every version with `prerelease_policy::include`. A default-constructed `range_set` matches nothing.
- `min_version` returns only versions that fit the range's types. `intersects`, `gtr`, `ltr`, and `subset` also count versions beyond them.
- These five queries can be slow for ranges with many constraints, OR branches, or long prereleases. Keep `SEMVER_MAX_INPUT_LENGTH` modest for untrusted input.
- See [Prerelease matching](reference.md#prerelease-matching) for how prereleases affect bounds.

## System `major` and `minor` macros

`semver.hpp` undefines the system macros `major` and `minor` when present, so they do not conflict with `version::major()` and `version::minor()`.

## `constexpr` support

Runtime use needs only C++17. Compile-time use needs C++20 and support from the standard library. Check these flags (`0` or `1`):

| Flag | Covers | Also requires |
| --- | --- | --- |
| `SEMVER_HAS_CONSTEXPR_CORE` | `version` itself: construction, parsing, `diagnose`, comparison, `diff`, and text output | `__cpp_lib_constexpr_string >= 201907L` |
| `SEMVER_HAS_CONSTEXPR_OPTIONAL` | `try_parse`, `try_make`, `clean`, `coerce`, and `inc` | the core flag and `__cpp_lib_optional >= 202106L` |
| `SEMVER_HAS_CONSTEXPR_RANGES` | range parsing, matching, and queries | the optional flag and `__cpp_lib_constexpr_vector >= 201907L` |
| `SEMVER_HAS_CONSTEXPR` | same as `SEMVER_HAS_CONSTEXPR_RANGES` | |
| `SEMVER_HAS_CONSTEVAL_LITERAL` | `"..."_semver` in constant evaluation. The literal exists in every mode | same as `SEMVER_HAS_CONSTEXPR_CORE` |

Known configurations where a flag is `0` although the language supports the feature:

| Configuration | Flags that are `0` |
| --- | --- |
| GCC 9 to 11, any compiler with libstdc++ before 12, or the old libstdc++ string ABI (`_GLIBCXX_USE_CXX11_ABI=0`) | all |
| Clang with libstdc++ before 13 | all |
| a standard library without `constexpr` `std::optional` (`__cpp_lib_optional` below `202106L`) | `SEMVER_HAS_CONSTEXPR_OPTIONAL`, `SEMVER_HAS_CONSTEXPR_RANGES` |
| clang-cl with the MSVC standard library | `SEMVER_HAS_CONSTEXPR_OPTIONAL`, `SEMVER_HAS_CONSTEXPR_RANGES` |
| Visual Studio 2019 (MSVC before 19.30) | `SEMVER_HAS_CONSTEXPR_OPTIONAL`, `SEMVER_HAS_CONSTEXPR_RANGES` |
| libstdc++ before 14 with `_GLIBCXX_DEBUG` | `SEMVER_HAS_CONSTEXPR_RANGES` |

Visual Studio 2019 keeps the functions behind `SEMVER_HAS_CONSTEXPR_OPTIONAL` and `SEMVER_HAS_CONSTEXPR_RANGES` declared `constexpr`, as in 1.0.x. Calls that assign no version and store no range comparator still work at compile time:

- `coerce` and `satisfies`
- a failed `try_parse` or `clean`
- `inc` on overflow
- a `try_parse_range` that rejects its first term

Other calls are not guaranteed to work there.

In libstdc++ debug mode before 14, range functions also stay declared `constexpr`, so a `constexpr` function that calls them still compiles.
