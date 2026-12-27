# Limitations

## Component types

`version` and `range_set` take unsigned integer types for major, minor, and patch. The default is `std::uint32_t`.

- `bool` and `const` or `volatile` types do not compile. Character types compile but are not supported.
- Parsed components have up to 64 bits, even with a wider type. Numeric prerelease and build identifiers can have any length within the input limit.
- Range bounds must fit the types of the range, including computed ones: `^255` needs `<256.0.0-0`, so `range_set<std::uint8_t>` rejects it.
- `satisfies` parses the range with the types of the version, so a `version<std::uint8_t>` never satisfies `<256`. Parse such a range with wider types and call `contains`.

A component that does not fit:

| Operation | Result |
| --- | --- |
| constructors | throw `std::out_of_range` |
| `bump_major`, `bump_minor`, `bump_patch` | throw `std::overflow_error` |
| `parse`, `from_chars` | `std::errc::result_out_of_range` |
| functions that return `std::optional` | `std::nullopt` |

## Configuration and input size

`SEMVER_MAX_INPUT_LENGTH` limits parser input. The default is 512 bytes, and the value is available as `semver::max_input_length`.

- The limit covers the whole input, including prefixes, whitespace, and all of `[first, last)` for `from_chars`. Longer input is rejected before parsing.
- It must be an integer constant. `-1` means no limit.
- A version built from components and printed range text can be longer. Such text does not parse back.

Define the macros before including the header, or put them in a configuration header:

```cpp
#define SEMVER_CONFIG_FILE "my_semver_config.hpp"
#include <semver.hpp>
```

```cpp
// my_semver_config.hpp
#define SEMVER_MAX_INPUT_LENGTH 1024
```

Use the same configuration, language standard, standard library mode (including `_GLIBCXX_DEBUG`), and `NDEBUG` setting in every file that includes `semver.hpp`.

### Mixing header versions

Build a whole program, including its static libraries, with one version of `semver.hpp`. Functions from different versions share symbol names, and the linker keeps one of them without a warning. A program that mixes 1.0.x and 1.1.0 can crash or give wrong results, even if no `semver` type passes between the files.

### Compatibility within 1.x

Later 1.x releases keep code that uses the documented API compiling, but may:

- add values to `parse_error` and `parse_hint`, so keep a `default` branch in a `switch`
- accept range text that is invalid now
- change message texts, hash values, and symbol names

### Whitespace

`clean`, `coerce`, and ranges accept only ASCII whitespace. A no-break space is an invalid character.

## Exceptions

| Operation | Exception | Cause |
| --- | --- | --- |
| constructors | `std::out_of_range` | a component is negative or does not fit |
| constructors | `std::invalid_argument` | an invalid prerelease or build identifier |
| `from_string` | `std::system_error` | any parse error. `code()` is the `ec` of `parse` |
| `bump_major`, `bump_minor`, `bump_patch` | `std::overflow_error` | the component would overflow |

`what()` of `from_string` shows the input, the position, and the reason.

All other functions report invalid input through their result. Operations that allocate can still throw `std::bad_alloc`. In MSVC iterator-debug builds, an allocation failure in a `noexcept` container constructor calls `std::terminate`.

### Builds without exceptions

With `-fno-exceptions`, clang-cl without `/EHsc`, or `SEMVER_NOEXCEPTION` defined, these errors call `std::abort()`. `cl` without an `/EH` option still throws, as in 1.0.x, so define `SEMVER_NOEXCEPTION` for it.

To use your own handler, define `SEMVER_THROW(msg)`. It is called for the errors above, even when exceptions are enabled:

```cpp
// my_semver_config.hpp
[[noreturn]] void report_semver_error(const char* message);
#define SEMVER_THROW(msg) report_semver_error(msg)
```

- The handler must never return. Otherwise the caller continues with a wrong value: `from_string("1.2")` gives `0.1.0`, and `version<std::uint8_t>{300, 2, 3}` gives `44.2.3`.
- Use a single call to a `[[noreturn]]` function, so that the macro is valid in `constexpr` functions.
- `msg` is a fixed string literal without the input. Call `diagnose` or `diagnose_range` for the details.

## Range grammar

SemVer 2.0.0 does not define ranges. See the supported [syntax](reference.md#syntax) and the [differences from node-semver](reference.md#differences-from-node-semver).

| Rule | Rejected examples |
| --- | --- |
| Every input and every `\|\|` branch needs a term | empty text, `\|\|`, `>=1 \|\|` |
| One operator per term, at most one `v` | `^>1`, `>==1`, `===1`, `V1.2.3`, `vv1.2.3`, `v=1.2.3`, `vx` |
| Whitespace separates terms, numbers have no leading zeros | `1, 2`, `01.2.3` |
| A hyphen range is a whole branch with whitespace around the hyphen. Its ends take no operator except `=` | `1 -2`, `~1 - 2`, `1 - 2 <3` |
| Prerelease and build metadata need a complete version | `1.2-alpha`, `1.x+build`, `1.2.3 +b` |
| Only wildcards follow a wildcard | `1.x.3` |
| `!=` needs a complete version | `!=1.2`, `!=*` |

`min_version`, `intersects`, `gtr`, `ltr`, and `subset` can be slow for ranges with many comparators, branches, or long prereleases. Keep `SEMVER_MAX_INPUT_LENGTH` modest for untrusted input.

## System `major` and `minor` macros

`semver.hpp` undefines the system macros `major` and `minor`, which would break `version::major()` and `version::minor()`. If you need `<sys/sysmacros.h>`, include it before `semver.hpp`.

## `constexpr` support

Compile-time use needs C++20 and support from the standard library. Check these flags (`0` or `1`):

| Flag | Covers | Also requires |
| --- | --- | --- |
| `SEMVER_HAS_CONSTEXPR_CORE` | `version`: construction, parsing, `diagnose`, comparison, `diff`, text output | `__cpp_lib_constexpr_string >= 201907L` |
| `SEMVER_HAS_CONSTEXPR_OPTIONAL` | `try_parse`, `try_make`, `clean`, `coerce`, `inc` | the core flag and `__cpp_lib_optional >= 202106L` |
| `SEMVER_HAS_CONSTEXPR_RANGES` | `range_set`, range queries, `diagnose_range`, `valid_range` | the optional flag and `__cpp_lib_constexpr_vector >= 201907L` |
| `SEMVER_HAS_CONSTEXPR` | same as `SEMVER_HAS_CONSTEXPR_RANGES` | |
| `SEMVER_HAS_CONSTEVAL_LITERAL` | the `_semver` literal | the core flag, `consteval`, and Clang, clang-cl, or GCC 14 with libstdc++ 14 |

A `version` works inside constant evaluation, such as `static_assert`, but storing one in a `constexpr` variable is not portable.

A flag is `0` in these configurations, although the language supports the feature:

| Configuration | Flags |
| --- | --- |
| GCC 9 to 11, libstdc++ before 12, Clang with libstdc++ before 13, `_GLIBCXX_USE_CXX11_ABI=0` | all three |
| Visual Studio 2019, clang-cl, a standard library without `constexpr` `std::optional` | `OPTIONAL`, `RANGES` |
| libstdc++ before 14 with `_GLIBCXX_DEBUG` | `RANGES` |

Visual Studio 2019, clang-cl, and libstdc++ debug mode keep these functions declared `constexpr`, so your own `constexpr` function that calls them still compiles.
