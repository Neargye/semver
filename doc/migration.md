# Migration

If you use 1.0.0 or 1.0.1, start with [1.1.0](#upgrading-to-110). For an older release, first follow the guide for [0.3.x](#upgrading-to-100-from-03x) or [1.0.0-rc](#upgrading-to-100-from-100-rc). The [changelog](../CHANGELOG.md) lists new features.

## Upgrading to 1.1.0

The library requires C++17. The minimum supported toolchains are now GCC 9, Clang 9, Visual Studio 2019, and Xcode 16 (1.0.x documented GCC 7, Clang 6, and Apple Clang 10). CMake integration requires CMake 3.15 or newer.

### Changed results

These examples show how prerelease increments, release classification, and build ordering changed. They follow node-semver 7.8.5 in common cases. A successful `inc` always produces a higher version. See the [reference](reference.md#differences-from-node-semver) for differences.

| Call | 1.0.x | 1.1.0 |
| --- | --- | --- |
| `inc(1.2.3, prepatch, "rc")` | `1.2.4-rc` | `1.2.4-rc.0` |
| `inc(1.2.3-alpha.1, prerelease, "beta")` | `1.2.3-beta` | `1.2.3-beta.0` |
| `inc(1.2.3-alpha.1, prerelease, "alpha")` | `1.2.3-alpha` | `1.2.3-alpha.2` |
| `inc(1.2.3-beta, prerelease, "alpha")` | `1.2.3-alpha` | `std::nullopt` |
| `inc(1.2.3-alpha.1.beta, prerelease)` | `1.2.3-alpha.1.beta.0` | `1.2.3-alpha.2.beta` |
| `inc(1.2.3-rc.1, patch)` | `1.2.4` | `1.2.3` |
| `inc(1.0.0-rc.1, major)` | `2.0.0` | `1.0.0` |
| `diff(1.2.3-alpha, 1.2.3)` | `prerelease` | `patch` |
| `diff(1.0.0-alpha, 1.0.0)` | `prerelease` | `major` |
| `diff(1.0.0-rc, 1.1.0)` | `minor` | `major` |
| `compare_with_build(1.2.3+10, 1.2.3+9)` | `-1` | `1` |
| `compare_with_build(1.2.3+-1, 1.2.3+1)` | `-1` | `1` |

What to check:

- **`inc` with a tag.** Update expected version strings and handle `std::nullopt` when a tag would lower or repeat the version.
- **`inc` with `major`, `minor`, or `patch`.** On a prerelease, `patch` drops the tag. `minor` does the same when patch is zero, and `major` when both minor and patch are zero. To always increment the component, use `bump_major`, `bump_minor`, or `bump_patch`. On overflow these throw `std::overflow_error`.
- **`diff`.** `prerelease` now means two prereleases of the same version. An `X.0.0` prerelease followed by any newer release gives `major`. Update code that tests for `prerelease` or infers the change from the core.
- **`compare_with_build`.** Numeric build identifiers compare by value and sort before alphanumeric ones. Re-sort stored lists. Precedence and the result for identical metadata are unchanged.

### Ranges

- **More range forms are valid.** If you use range parsing to validate configuration, it now accepts inputs such as `1.2 - 2`, `>1.2`, `^1.x`, and `>=v1.2.3+build`. See the [range syntax](reference.md#syntax) for the full list.
- **Previously valid ranges** keep their `satisfies`, `contains`, `min_satisfying`, `max_satisfying`, and `min_version` results, except for the bounds below.
- **Caret and tilde with `prerelease_policy::include`** start at `-0` only when components are omitted, as in node-semver 7.8.5. The default policy is unchanged.

  | Range, `include` policy | 1.0.x | 1.1.0 | To keep the 1.0.x result, write |
  | --- | --- | --- | --- |
  | `^0.2.3` | matches `0.2.3-alpha`, `min_version` is `0.2.3-0` | no match, `min_version` is `0.2.3` | `0.2.3 - 0.2` as a whole branch |
  | `^0.0.3` | matches `0.0.3-alpha` | no match | `0.0.3 - 0.0.3` |
  | `~1.2` | no match for `1.2.0-alpha` | matches | `>=1.2.0 <1.3.0-0` |
  | `~1` | no match for `1.0.0-alpha` | matches | `>=1.0.0 <2.0.0-0` |

  `intersects`, `min_satisfying`, and `max_satisfying` follow the same bounds.
- **`intersects` finds more overlaps**, including versions above the largest stored patch. With `std::uint8_t` components, `>2.2.255` and `~2.2.0` now intersect at `2.2.256`.
- **Error codes.** Invalid ranges are still rejected, but `parse` can report a different `ec` or `ptr`. For example, `>4294967295` now gives `result_out_of_range` at the start instead of `invalid_argument`. Use `diagnose_range` to show the reason.

### Input, errors, and hashes

- **Whitespace.** `clean` trims all outer ASCII whitespace and `coerce` skips all leading ASCII whitespace, not only spaces. `clean("v1.2.3\n")` now gives `1.2.3` instead of `std::nullopt`. Input that parsed before gives the same result.
- **Builds without exceptions.** MSVC with `/EHs-c-`, or `cl` without an `/EH` option, used to throw anyway. Errors now call `std::abort()` unless `SEMVER_THROW(msg)` is defined. A `SEMVER_THROW` or `SEMVER_NOEXCEPTION` left over from 0.3.x was ignored by 1.0.x and takes effect again. See [Exceptions](limitations.md#exceptions).
- **The `_semver` literal** is `constexpr` instead of `consteval` and exists in every mode. An invalid literal at run time now throws `std::invalid_argument`. In constant evaluation, such as `static_assert`, it is still a compile error.
- **Exception messages** have changed. For `from_string`, compare the `std::system_error` code. For a parse position and reason, call `diagnose` or `diagnose_range`.
- **`std::hash`** values change on the MSVC standard library for components narrower than 64 bits. Recompute stored hashes.

### Compile errors

- **Your own `_semver` fallback**, written for configurations where 1.0.x had no literal (C++17, MSVC, clang-cl, GCC before 14, Clang with libstdc++ before 13), conflicts with the library literal when it is declared in `semver::literals` or both are visible through `using namespace`. Remove it. Guarding it with `#if !SEMVER_HAS_CONSTEVAL_LITERAL` does not help, because the flag stays `0` in C++17 and other configurations without compile-time support.
- **`SEMVER_MAX_INPUT_LENGTH`** must be a positive integer constant. If you defined it as `-1` for no limit, use a large value.
- **Taking the address of `coerce`, `to_chars`, or `operator<<`** needs a target type, because these names are now overloaded. Write `std::optional<semver::version<>> (*f)(std::string_view) = &semver::coerce<>;` or use a lambda instead of `auto f = &semver::coerce<>;`.
- **`valid` and `satisfies(version, text)` are `noexcept`**, which is part of the function type. A pointer without `noexcept` still accepts them. Code that matches their exact type, such as a template specialization, needs `noexcept` added.

### Feature flags

- **`SEMVER_HAS_CONSTEXPR`** now equals `SEMVER_HAS_CONSTEXPR_RANGES`. It is `0` wherever ranges cannot be evaluated at compile time, including Visual Studio 2019, clang-cl, libstdc++ before 14 with `_GLIBCXX_DEBUG`, and standard libraries without `constexpr` `std::optional`. Use `SEMVER_HAS_CONSTEXPR_CORE` to check only version parsing and comparison. See [`constexpr` support](limitations.md#constexpr-support).
- **`SEMVER_HAS_CONSTEVAL_LITERAL`** now equals `SEMVER_HAS_CONSTEXPR_CORE`. It tells whether the literal works in constant evaluation, not whether it exists.

## Upgrading to 1.0.0 from 1.0.0-rc

From the `v1.0.0-rc` tag or a later snapshot.

### Behavior changes

- **Parsing is transactional.** On failure `parse` leaves the output unchanged. The release candidate reset it and wrote components as it went, so `"1.2"` left `1.2.0`. Check the result before reading the output.
- **Trailing text in ranges is an error.** The release candidate stopped at the first unsupported term and kept the match so far, so `>=1.0.0 - 2.0.0` meant `>=1.0.0` and contained `2.5.0`. Now the range is invalid and `satisfies` returns `false`. Since 1.1.0, `1.0.0 - 2.0.0` without the operator is a hyphen range meaning `>=1.0.0 <=2.0.0`.
- **Build metadata in ranges.** The release candidate accepted `>=1.2.3+build`. 1.0.0 and 1.0.1 reject it. 1.1.0 accepts it again and ignores the metadata.
- **Fixed validation and comparison.** The release candidate rejected prerelease identifiers with a zero after the first digit, such as `rc.105`, `rc.2024`, or `beta05`, and compared unsigned components of `2^31` and above incorrectly. Such versions are now valid and order correctly.

### Compile errors

- **Component types must be unsigned.** The defaults changed from `int` to `std::uint32_t`. Replace `version<int, int, int>` with `version<>` or other unsigned types.
- **`prerelease_tag()` and `build_metadata()`** return `std::string_view` instead of `const std::string&`. Construct a `std::string` where you need one, for example for `.c_str()`.
- **`operator<=>`** returns `std::weak_ordering` instead of `std::strong_ordering`, because versions that differ only in build metadata are equivalent.
- **`version_compare_option`** is replaced by `prerelease_policy::{exclude, include}`, used only for range matching: `range_set::contains(v, policy)`.
- **Result types** convert to `bool` explicitly. Write `if (semver::parse(s, v))` or `static_cast<bool>(...)` instead of `bool ok = semver::parse(s, v);`.
- **`[[nodiscard]]`** marks `parse` and the other result-returning functions. A bare `semver::parse(s, v);` warns, and fails under `-Werror` or `/WX`. Check the result, which also tells whether `v` was written.
- **`detail::compare_parsed`** is internal and changed. Use `compare(lhs, rhs)`.
- **CMake package.** The release candidate reported version `0.3.1` with `AnyNewerVersion`. 1.x reports its own version with same-major compatibility, so request `find_package(semver 1)` or no version.

New API that can replace hand-written code: the component constructor `version<>{1, 2, 3}`, `try_parse`, `from_string`, `try_parse_range`, `satisfies` with range text, `clean`, and `coerce`.

## Upgrading to 1.0.0 from 0.3.x

From 0.3.0, 0.3.1, or earlier. The API was rewritten, so start with the compile errors. If you build without exceptions, go directly to 1.1.0: 1.0.0 and 1.0.1 do not compile with `-fno-exceptions`.

### Behavior changes

These compile but can change results. Review stored versions, range strings from configuration files, and `catch` clauses.

- **Exception types.** `from_string` throws `std::system_error` (a `std::runtime_error`) instead of `std::invalid_argument`. Constructors throw `std::out_of_range` or `std::invalid_argument`, and bumps throw `std::overflow_error`. Catch `std::exception`, or use `try_parse` to avoid exceptions.
- **Prereleases in ranges.** 0.3.x let a prerelease match when any comparator in the branch had the same major, minor, and patch, even without a prerelease tag. So `>=1.0.0 <2.0.0` contained `2.0.0-rc.1`, while `>=1.0.0 <3.0.0` did not. Now a prerelease matches only a branch that names a prerelease with the same major, minor, and patch, as in node-semver. Pass `prerelease_policy::include` to match prereleases. See [Prerelease matching](reference.md#prerelease-matching).
- **Invalid ranges.** 0.3.x returned `true` for an empty range and a trailing `||`, threw or read past the end for some invalid text, and hung on characters it did not know, such as `*`, `^`, `~`, tabs, or `\r`. Now `satisfies` returns `false` for any invalid range. Use `try_parse_range` to tell invalid text from a range without a match, and `diagnose_range` for the error position.
- **Prerelease tags.** 0.3.x accepted only `alpha`, `beta`, and `rc` with an optional number, in any letter case. Now any SemVer identifiers are accepted and compared in case-sensitive ASCII order, so `1.0.0-Beta` is less than `1.0.0-alpha`. In 0.3.0 `1.0.0-rc` was equal to `1.0.0-rc.0`, now it is less.
- **Leading zeros** such as `01.2.3` or `1.0.0-rc.01` are invalid. Use [`coerce`](reference.md#cleaning-and-coercion) for versions like `01.07.02`. `coerce` drops a prerelease with a leading zero: `coerce("1.0.0-rc.01")` gives `1.0.0`.
- **`from_chars` reads the longest valid prefix.** `"1.2.3abc"` succeeds and `ptr` points to `a`. Use `parse` to require the whole string, or check `ptr == last`.
- **Wider components.** `version<>` stores `std::uint32_t` instead of `std::uint16_t` (`std::uint8_t` before 0.3.1), so versions such as `1.0.70000` now parse. Choose other unsigned types with `version<I1, I2, I3>`.

### Compile errors

`version` is now a class template. Write `semver::version<>` where a type is needed. `semver::version v{1, 2, 3};` deduces the template arguments.

| 0.3.x | 1.x |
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
| `max_version_string_length` | no fixed maximum. Use `v.to_string()`, or retry `to_chars` with a larger buffer on `value_too_large` |
| `semver_version` (`semver_verion` in 0.3.0) | `library_version` |
| `SEMVER_THROW(msg)` (0.3.1), `SEMVER_NOEXCEPTION` (0.3.0) | the same macros from 1.1.0. `SEMVER_THROW` must not return (see [Exceptions](limitations.md#exceptions)) |
| implicit `operator bool` of `from_chars_result` and `to_chars_result` | explicit. Use `if (result)` or `static_cast<bool>(result)` |
| `operator<=>` returns `std::strong_ordering` | `std::weak_ordering`, because build metadata is ignored |
| `std::wostream << v` | narrow streams only. Convert `v.to_string()` |

**`constexpr` versions.** `version` stores its qualifiers in `std::string`, so `constexpr semver::version v{1, 2, 3};` does not compile in C++17. Use `const` or `inline const`. In C++20, where `SEMVER_HAS_CONSTEXPR_CORE` is `1`, versions work inside constant evaluation such as `static_assert`, but storing one in a `constexpr` variable is not portable. See [`constexpr` support](limitations.md#constexpr-support).

**CMake package.** The installed package uses same-major compatibility instead of `AnyNewerVersion`, so `find_package(semver 0.3)` no longer finds 1.x. Request `find_package(semver 1)` or no version.

## Parsing user input

Use `clean` for tags such as `v1.2.3`, `coerce` for partial versions such as `1.2`, and `coerce` with `coerce_mode::search` for text such as `refs/tags/v1.2.3`. For a range, use `try_parse_range` and call `diagnose_range` if it fails. See [cleaning and coercion](reference.md#cleaning-and-coercion).
