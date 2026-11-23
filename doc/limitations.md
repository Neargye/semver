# Limitations

## Component types

- `version<I1, I2, I3>` and `range_set<I1, I2, I3>` require unsigned integer types without `const` or `volatile`. `bool` is not supported.
- Numbers in version and range text are limited to 64 bits, also with a wider component type. Character types such as `char16_t` compile, as in 1.0.x, but are not a supported component type.
- The default component type is `std::uint32_t`. Use a wider type when a version or parsed range bound can exceed `UINT32_MAX`.
- Constructors throw `std::out_of_range` for negative values or values that do not fit. `try_make` returns `std::nullopt` instead.
- All range bounds must fit the chosen types, including bounds generated from shorthand. For example, `"255"` fails for `range_set<std::uint8_t>` because it needs the upper bound `<256.0.0-0`. Versions tested against a parsed range may use wider types. `satisfies` parses the range in the version's types, so a version with `std::uint8_t` components does not satisfy `"<256"`.
- Bump operations throw `std::overflow_error`, while `inc` reports overflow with `std::nullopt`. The results differ too: `inc` with `major`, `minor`, or `patch` releases a prerelease whose lower components are zero (`inc(1.2.3-rc.1, patch)` gives `1.2.3`, `bump_patch()` gives `1.2.4`). `inc` with a prerelease change returns `std::nullopt` for a tag that would not increase the version, and `inc` with `major`, `minor`, or `patch` returns `std::nullopt` for any tag. See [Incrementing](reference.md#incrementing).

## Configuration and input size

`SEMVER_MAX_INPUT_LENGTH` limits parser input to `512` bytes by default, including prefixes and surrounding whitespace. Longer input is rejected before parsing. For `from_chars` the limit applies to the whole range `[first, last)`, even when the version is a short prefix of it. Define it as a positive integer constant expression that fits `std::size_t`. Zero, a negative value, or a value that does not fit fails to compile. Its value is also available as `semver::max_input_length`.

Override it directly or through a configuration header:

```cpp
#define SEMVER_CONFIG_FILE "my_semver_config.hpp"
#include <semver.hpp>
```

```cpp
// my_semver_config.hpp
#define SEMVER_MAX_INPUT_LENGTH 1024
```

Use the same configuration, language standard, standard library mode (including `_GLIBCXX_DEBUG`), and `NDEBUG` setting in every translation unit that includes `semver.hpp`.

Prerelease and build metadata count toward the same input limit. The limit applies only to parsing: a version built by a constructor, `try_make`, or `inc` can be longer, and its text then does not parse back. The same holds for range text, which is usually longer than the range it came from.

`clean`, `coerce`, and ranges accept only ASCII whitespace. Unicode spaces such as a no-break space are invalid characters. `coerce_mode::search` skips them like any other text before a number.

## Exceptions

Constructors, bump operations, `from_string`, and the `_semver` literal report errors with exceptions by default:

| Operation | Exception | Cause |
| --- | --- | --- |
| `version` constructors | `std::out_of_range` | a negative component or one that does not fit its type. The message names it, such as `semver: minor out of range` |
| `version` constructors | `std::invalid_argument` | an invalid prerelease or build identifier |
| `from_string` | `std::system_error` | any parse error. `code()` holds the `ec` of `parse`, such as `std::errc::result_out_of_range` for a component that does not fit. `what()` shows the input, position, reason, and hint |
| `_semver` literal | `std::invalid_argument` | any parse error, including a component that does not fit `std::uint32_t`. `what()` shows the literal, position, and reason |
| `bump_major`, `bump_minor`, `bump_patch` | `std::overflow_error` | the bumped component would overflow |

Define `SEMVER_THROW(msg)` before including `semver.hpp`, directly or in the configuration header, to call your own handler instead of every `throw`. It receives the error message as a string literal and must not return. The literal does not contain the input: `from_string` passes `semver: invalid version`. Call `diagnose` for the position and reason. If it returns, the library continues with an invalid value: `from_string("1.2")` then gives `0.1.0`, and `version<std::uint8_t>{300, 2, 3}` gives `44.2.3`. The handler can be one expression or several statements, but it is expanded inside `constexpr` functions, so a single call to a `[[noreturn]]` function is recommended:

```cpp
// my_semver_config.hpp
[[noreturn]] void report_semver_error(const char* message);
#define SEMVER_THROW(msg) report_semver_error(msg)
```

Without exception support (`-fno-exceptions`, `/EHs-c-` with MSVC, or `cl` without an `/EH` option), or when `SEMVER_NOEXCEPTION` is defined, these errors call `std::abort()` unless `SEMVER_THROW` is defined. The result-returning API (`parse`, `try_parse`, `from_chars`, `valid`, `diagnose`, `satisfies`, `coerce`, `clean`, `inc`, `try_make`, and range queries) reports invalid input without calling the handler. Allocation failures follow the rules of the standard library.

## Range grammar

Supported forms are listed under [Ranges](reference.md#ranges). Range syntax is defined by this library, not by SemVer 2.0.0.

Unsupported forms include:

- empty or ASCII-whitespace-only inputs
- empty union branches such as `||`, `>=1 ||`, or `|| >=1`
- `==`, commas, and leading-zero numeric components
- prefixes such as `~>=1.2.3`, `^=1.2.3`, `V1.2.3`, `vv1.2.3`, or `v` before a wildcard (`vx`)
- whitespace inside an operator, such as `> =1.2.3`
- hyphen ranges combined with other constraints, such as `>=1 2 - 3` or `1 - 2 <3`, or with an operator other than `=` on an end, such as `~1 - 2`
- a hyphen without whitespace on both sides, such as `1 -2`
- build metadata on partial or wildcard versions, such as `1.2+build` or `1.x+build`
- repeated or detached build metadata, such as `1.2.3+b+c` or `1.2.3 +b`
- `v=` as in `v=1.2.3`
- qualifiers on partial versions such as `1.2-alpha`
- numeric components or qualifiers after a wildcard, such as `1.x.3`, `~1.x.3`, or `1.x.x-alpha`
- partial or wildcard operands for `!=`, such as `!=1.2` or `!=*`

See [Differences from node-semver](reference.md#differences-from-node-semver) for forms and results that differ from npm.

`min_version` returns the lowest matching version that fits the range's component types, or `std::nullopt` if none does. `intersects` checks whether a common version exists, even outside those types. `gtr`, `ltr`, and `subset` count such versions too.

`min_version`, `intersects`, `gtr`, `ltr`, and `subset` can be expensive for ranges with many constraints, OR branches, or long prereleases. Keep `SEMVER_MAX_INPUT_LENGTH` modest for untrusted input.

`*`, `x`, and `X` match every release by default and every version with `prerelease_policy::include`. A default-constructed `range_set` contains nothing.

See [Prerelease matching](reference.md#prerelease-matching) for how prereleases affect range bounds.

## System `major` and `minor` macros

`semver.hpp` undefines the system macros `major` and `minor` when present, so they do not conflict with `version::major()` and `version::minor()`.

## `constexpr` support

Compile-time use requires C++20 and depends on the compiler and standard library. Check these flags (`0` or `1`):

- `SEMVER_HAS_CONSTEXPR_CORE`: basic version operations.
- `SEMVER_HAS_CONSTEXPR_OPTIONAL`: `try_parse`, `try_make`, `clean`, `coerce`, and `inc`.
- `SEMVER_HAS_CONSTEXPR_RANGES`: range operations.
- `SEMVER_HAS_CONSTEXPR`: same as `SEMVER_HAS_CONSTEXPR_RANGES`.
- `SEMVER_HAS_CONSTEVAL_LITERAL`: the `"..."_semver` literal. It equals `SEMVER_HAS_CONSTEXPR_CORE`. The literal itself is available in every mode.

Runtime use requires only C++17.

Known configurations where a flag is `0` although the language supports the feature:

- GCC 9 to 11, or any compiler with libstdc++ before 12: all compile-time flags, because their `std::string` is not `constexpr` (`__cpp_lib_constexpr_string` below `201907L`).
- libstdc++ with the old string ABI (`_GLIBCXX_USE_CXX11_ABI=0`): all compile-time flags, for the same reason.
- Clang with libstdc++ before 13: all compile-time flags.
- MSVC before 19.30 (Visual Studio 2019): `SEMVER_HAS_CONSTEXPR_OPTIONAL` and `SEMVER_HAS_CONSTEXPR_RANGES`. Core operations and `coerce` stay available. Other functions of these groups can still be evaluated at compile time when they assign no version and store no range comparator, as in 1.0.x: a failed `try_parse` or `clean`, `inc` on overflow, `satisfies`, and a `try_parse_range` that rejects its first term. Other calls are not guaranteed to work there.
- clang-cl with the MSVC standard library: `SEMVER_HAS_CONSTEXPR_OPTIONAL` and `SEMVER_HAS_CONSTEXPR_RANGES`.
- libstdc++ before 14 with `_GLIBCXX_DEBUG`: `SEMVER_HAS_CONSTEXPR_RANGES`. Range functions stay declared `constexpr`, as in 1.0.x, so a `constexpr` function that calls them still compiles.

## SemVer precedence

Build metadata does not affect SemVer precedence. Comparison operators, ranges, and `std::hash` ignore it.

`compare_with_build` uses build metadata to break ties. Use it for ordering builds, not for SemVer precedence.

## Formatting

`std::format` is available when supported by the standard library. It accepts the same format options as `std::string_view`.

`to_chars` does not append a null terminator. The caller must provide enough space for the complete serialized version.
