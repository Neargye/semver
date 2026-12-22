# Migration

From 1.0.0 or 1.0.1, start with [1.1.0](#upgrading-to-110). From an older release, first follow the guide for [0.3.x](#upgrading-to-100-from-03x) or [1.0.0-rc](#upgrading-to-100-from-100-rc). The [changelog](../CHANGELOG.md) lists new features.

## Upgrading to 1.1.0

Code that uses the documented API compiles without changes, and calls that succeeded before give the same results.

1. Rebuild everything that includes `semver.hpp`, including static libraries. A program that [mixes versions of the header](limitations.md#mixing-header-versions) links but can crash.
2. If you store or accept range strings, read [new input that is valid](#new-input-that-is-valid).

Minimum toolchains are now GCC 9, Clang 9, Visual Studio 2019, and Xcode 16. Older ones are no longer tested.

### New input that is valid

- **Ranges** such as `1.2 - 2`, `>1.2`, `^1.x`, `^=1.2`, and `==1.2.3` were errors in 1.0.x. This matters if you use range parsing to validate configuration.
- **Whitespace.** `clean` and `coerce` skip all ASCII whitespace, not only spaces: `clean("v1.2.3\n")` gives `1.2.3`.

### Other changes

- **`intersects`** also finds overlaps above the largest stored patch: with `std::uint8_t`, `>2.2.255` and `~2.2.0` intersect at `2.2.256`.
- **Error codes** of invalid ranges can differ. `>4294967295` now gives `result_out_of_range`.
- **Exception messages** have changed. Compare `code()`, or call `diagnose`.
- **`std::hash`** values change for components narrower than 64 bits on MSVC and on 32-bit targets with libc++. Recompute stored hashes.
- **`SEMVER_THROW` and `SEMVER_NOEXCEPTION`** from 0.3.x were ignored by 1.0.x and take effect again. See [exceptions](limitations.md#exceptions).
- **`SEMVER_HAS_CONSTEXPR`** now equals `SEMVER_HAS_CONSTEXPR_RANGES`, so it is `0` where ranges cannot be evaluated at compile time. Use `SEMVER_HAS_CONSTEXPR_CORE` for parsing and comparison.
- **The address of `coerce`, `to_chars`, or `operator<<`** needs a target type, because these names are now overloaded. Use a lambda.
- **`valid` and `satisfies(version, text)` are `noexcept`.** Only code that matches their exact function type needs a change.
- **New functions `gtr`, `ltr`, and `subset`.** An unqualified call to your own function with one of these names can select the library function or become ambiguous. Add your namespace to such calls.

## Upgrading to 1.0.0 from 1.0.0-rc

### Behavior changes

- **Parsing is transactional.** On failure `parse` leaves the output unchanged. The release candidate wrote components as it went.
- **Trailing text in ranges is an error.** The release candidate stopped at the first unsupported term, so `>=1.0.0 - 2.0.0` meant `>=1.0.0`. Now it is invalid. `1.0.0 - 2.0.0` is a hyphen range since 1.1.0.
- **Build metadata in ranges**, as in `>=1.2.3+build`, is an error in 1.0.0 and 1.0.1. 1.1.0 accepts and ignores it.
- **Fixed validation and comparison.** Prerelease identifiers with a zero after the first digit, such as `rc.105`, are valid. Components of `2^31` and above order correctly.

### Compile errors

- **Component types must be unsigned.** Replace `version<int, int, int>` with `version<>`.
- **`prerelease_tag()` and `build_metadata()`** return `std::string_view`. Construct a `std::string` where you need one.
- **`operator<=>`** returns `std::weak_ordering`.
- **`version_compare_option`** is replaced by `prerelease_policy`, used only for range matching.
- **Result types** convert to `bool` explicitly. Write `if (semver::parse(s, v))`.
- **`[[nodiscard]]`** marks `parse` and other functions that return a result.
- **CMake package.** The release candidate reported version `0.3.1` with `AnyNewerVersion`. Request `find_package(semver 1)` or no version.

## Upgrading to 1.0.0 from 0.3.x

The API was rewritten, so start with the compile errors. If you build without exceptions, go directly to 1.1.0: 1.0.x does not compile with `-fno-exceptions`.

### Behavior changes

These compile but can change results:

- **Exception types.** `from_string` throws `std::system_error` instead of `std::invalid_argument`. Constructors throw `std::out_of_range` or `std::invalid_argument`. Use `try_parse` to avoid exceptions.
- **Prereleases in ranges.** In 0.3.x `>=1.0.0 <2.0.0` contained `2.0.0-rc.1`. Now a prerelease matches only a branch that names a prerelease of the same major, minor, and patch. Pass `prerelease_policy::include` to match prereleases. See [prerelease matching](reference.md#prerelease-matching).
- **Invalid ranges.** 0.3.x returned `true`, threw, or hung for some invalid text. Now `satisfies` returns `false`. Use `try_parse_range` to tell invalid text from a range without a match.
- **Prerelease tags.** 0.3.x accepted only `alpha`, `beta`, and `rc` with an optional number, in any letter case. Now any SemVer identifiers are accepted and compared with case: `1.0.0-Beta` is less than `1.0.0-alpha`. `1.0.0-rc` is less than `1.0.0-rc.0`, in 0.3.0 they were equal.
- **Leading zeros** such as `01.2.3` are invalid. Use [`coerce`](reference.md#cleaning-and-coercion).
- **`from_chars` reads the longest valid prefix.** Use `parse` to require the whole string, or check `ptr == last`.
- **Wider components.** `version<>` stores `std::uint32_t` instead of `std::uint16_t` (`std::uint8_t` before 0.3.1).

### Compile errors

`version` is now a class template. Write `semver::version<>` where a type is needed.

| 0.3.x | 1.0.0 and later |
| --- | --- |
| `version{"1.2.3"}`, `"1.2.3"_version` | `semver::from_string("1.2.3")`, `"1.2.3"_semver` with `using namespace semver::literals` |
| `v.from_string(s)` | `v = semver::from_string(s)` (throws) |
| `v.from_string_noexcept(s)` | `semver::parse(s, v)` |
| `semver::from_string_noexcept(s)` | `semver::try_parse(s)` |
| `v.major`, `v.minor`, `v.patch` | `v.major()`, `v.minor()`, `v.patch()` |
| `v.prerelease_type`, `v.prerelease_number`, `enum prerelease` | `v.prerelease_tag()` (for example `"rc.1"`), `v.is_prerelease()` |
| `version{1, 2, 3, prerelease::rc, 1}` | `semver::version<>{1, 2, 3, "rc.1"}` |
| `semver::to_string(v)` | `v.to_string()` |
| `v.from_chars(first, last)`, `v.to_chars(first, last)` | `semver::from_chars(first, last, v)`, `semver::to_chars(first, last, v)` |
| `equal_to`, `less`, and the other named comparisons | `==`, `<`, and the other operators, or `compare` |
| `compare(a, b, comparators_option::exclude_prerelease)` | `compare(a.without_prerelease(), b.without_prerelease())` |
| `range::satisfies(v, r, satisfies_option::include_prerelease)` | `satisfies(v, r, prerelease_policy::include)` |
| `max_version_string_length` | no fixed maximum, use `v.to_string()` |
| `semver_version` (`semver_verion` in 0.3.0) | `library_version` |
| `SEMVER_THROW(msg)`, `SEMVER_NOEXCEPTION` | the same macros from 1.1.0. See [exceptions](limitations.md#exceptions) |
| implicit `operator bool` of the result types | explicit: `if (result)` |
| `std::wostream << v` | narrow streams only |
| `constexpr version v{1, 2, 3};` | `const semver::version<> v{1, 2, 3};` |
| `find_package(semver 0.3)` | `find_package(semver 1)` or no version |
