# Migration

Upgrade steps per release, newest first. Find your current version and apply every section newer than it. For example, from 0.3.1 apply [1.0.0 from 0.3.x](#upgrading-to-100-from-03x) and then [1.1.0](#upgrading-to-110). Only changes that need action or can change results are listed. See the [changelog](../CHANGELOG.md) for everything else.

## Upgrading to 1.1.0

From 1.0.0 or 1.0.1.

Minimum versions: C++17, GCC 9, Clang 9, Visual Studio 2019, Xcode 16, CMake 3.15.

### Behavior changes

- **`inc` with a prerelease tag** no longer returns a version that is not greater than its input. Otherwise it follows node-semver. A new prerelease with a tag ends with `.0`: `inc(1.2.3, prepatch, "rc")` gives `1.2.4-rc.0` instead of `1.2.4-rc`, and `1.2.3-alpha.1` with `prerelease` and `beta` gives `1.2.3-beta.0` instead of `1.2.3-beta`. A prerelease that continues the tag with a number is incremented: `inc(1.2.3-alpha.1, prerelease, "alpha")` gives `1.2.3-alpha.2` instead of `1.2.3-alpha`. A tag that would lower the version returns `std::nullopt`: `1.2.3-beta` with `alpha` used to give `1.2.3-alpha`. Check callers that pass a tag and expect a value or an exact string.

- **`inc` with `prerelease` and no tag** increments the last numeric identifier, as node-semver does: `1.2.3-alpha.1.beta` gives `1.2.3-alpha.2.beta` instead of `1.2.3-alpha.1.beta.0`.

- **`inc` with `major`, `minor`, or `patch` releases a prerelease** whose components below the requested one are zero, as node-semver does: `inc(1.2.3-rc.1, patch)` gives `1.2.3` instead of `1.2.4`, and `inc(1.0.0-rc.1, major)` gives `1.0.0` instead of `2.0.0`. Releases and other prereleases are bumped as before. To always bump, call `bump_major`, `bump_minor`, or `bump_patch`, which throw `std::overflow_error` where `inc` returns `std::nullopt`.

- **`diff` from a prerelease to a release** names the change that releases the prerelease, as node-semver does: `diff(1.2.3-alpha, 1.2.3)` gives `patch` and `diff(1.0.0-alpha, 1.0.0)` gives `major` instead of `prerelease`. An `X.0.0` prerelease followed by any release gives `major`, also where it gave `minor` or `patch` before: `diff(1.0.0-rc, 1.1.0)` was `minor`. `prerelease` now means two prereleases of the same version. Check code that tests the result for a prerelease.

- **`compare_with_build` orders build metadata like node-semver `compareBuild`** instead of as plain text: numeric identifiers compare by value and sort before alphanumeric ones, so `1.2.3+10` now sorts after `1.2.3+9` and `1.2.3+-1` after `1.2.3+1`. Precedence and the result for identical metadata are unchanged. Re-sort stored lists that rely on the old order.

- **Ranges accept more text.** Ranges that were rejected now parse: hyphen ranges (`1.2.3 - 2.3.4`, also with `=` on an end), `~>` and `~=` as spellings of `~`, partial operands of `>`, `<=`, and `=` (`>1.2`), wildcard operands (`^1.x`, `>=*`, `1.x.x`), a `v` before the version (`v1.2.3`), and build metadata after a complete version (`>=1.2.3+build`). If you rejected such input by checking for a parse error, or relied on `satisfies` returning `false` for it, check the new [grammar](reference.md#ranges). Ranges that were valid in 1.0.x keep their `satisfies`, `contains`, `min_satisfying`, `max_satisfying`, and `min_version` results, except for the lower bounds below.

- **Caret and tilde lower bounds with `prerelease_policy::include`** follow node-semver 7.8.5: only a range with omitted components starts at `-0`. `^0.2.3` and `^0.0.3` no longer match `0.2.3-alpha` and `0.0.3-alpha`, and `min_version` of `^0.2.3` is `0.2.3` instead of `0.2.3-0`. `~1.2` and `~1` now match `1.2.0-alpha` and `1.0.0-alpha`. `intersects`, `min_satisfying`, and `max_satisfying` with `include` follow the same bounds. The default policy is unchanged. To keep the old meaning under both policies, write `^0.2.3` as the hyphen range `0.2.3 - 0.2` (a whole `||` branch) and `~1.2` as `>=1.2.0 <1.3.0-0`.

- **`intersects` finds more overlaps.** It now also reports an overlap above the maximum value of the stored patch type, which 1.0.x missed. For `range_set<std::uint8_t>`, `>2.2.255` and `~2.2.0` share `2.2.256` and now intersect.

- **Error codes for invalid ranges.** Invalid range text is still rejected, but `parse` can report a different `ec` or `ptr` than in 1.0.x. For example, `>4294967295` gives `result_out_of_range` at the start instead of `invalid_argument`. If you show these to users, use `diagnose_range` for the reason and position.

- **`clean` trims all outer ASCII whitespace, and `coerce` skips all leading ASCII whitespace**, not only spaces. Tags read from files or command output, such as `"v1.2.3\n"`, now parse with `clean` instead of giving `std::nullopt`. Input that parsed before gives the same result.

- **Builds without exceptions.** MSVC builds with `/EHs-c-`, or with `cl` and no `/EH` option, used to throw anyway. Errors now call `std::abort()` unless `SEMVER_THROW(msg)` is defined. A `SEMVER_THROW` or `SEMVER_NOEXCEPTION` left over from 0.3.x was ignored by 1.0.x and takes effect again. See [Exceptions](limitations.md#exceptions).

- **The `_semver` literal** is `constexpr` instead of `consteval` and exists in every mode. An invalid literal outside constant evaluation now throws `std::invalid_argument` at run time. In 1.0.x the literal was `consteval`, so an invalid one was a compile error. Inside `static_assert` or another constant evaluation it still is.

- **Exception messages** have a new text. Compare `code()` or use `diagnose` instead of matching `what()`.

- **`std::hash` values** change with the MSVC standard library for components narrower than 64 bits. Recompute stored hash values.

### Compile errors

- **Your own `_semver` fallback** for configurations without the literal (C++17, MSVC, clang-cl, GCC before 14, or Clang with libstdc++ before 13) conflicts with the library literal when it is declared in `semver::literals`, or when both are visible through `using namespace`. Remove it. `#if !SEMVER_HAS_CONSTEVAL_LITERAL` does not exclude it where the flag is still `0`, as in C++17.
- **`SEMVER_MAX_INPUT_LENGTH`** must be a positive integer constant. If you defined it as `-1` for no limit, use a large value instead.
- **The address of `coerce`, `to_chars`, or `operator<<`** needs a target type, because these names are now overloaded. Write `std::optional<semver::version<>> (*f)(std::string_view) = &semver::coerce<>;` or use a lambda instead of `auto f = &semver::coerce<>;`.
- **`valid` and `satisfies(version, text)` are `noexcept`**, and `noexcept` is part of a function type. A pointer without `noexcept` still accepts them. Code that matches their exact type, such as a template specialization, needs `noexcept` added.

### Feature flags

- `SEMVER_HAS_CONSTEXPR` now equals `SEMVER_HAS_CONSTEXPR_RANGES`. It is `0` wherever ranges cannot be evaluated at compile time, including clang-cl, MSVC 2019, libstdc++ before 14 with `_GLIBCXX_DEBUG`, and standard libraries without `constexpr` `std::optional`. To check only version parsing and comparison, use `SEMVER_HAS_CONSTEXPR_CORE`.
- `SEMVER_HAS_CONSTEVAL_LITERAL` now equals `SEMVER_HAS_CONSTEXPR_CORE`. It tells whether the literal works in constant evaluation, not whether it exists.

## Upgrading to 1.0.0 from 1.0.0-rc

From the `v1.0.0-rc` tag or a later snapshot.

### Behavior changes

- **Parsing is transactional.** On failure `parse` leaves the output unchanged. The release candidate reset it and wrote components as it went, so `"1.2"` left `1.2.0`. Check the result before reading the output.

- **Trailing text in ranges is an error.** The release candidate stopped at the first term it did not support and kept the rest of the match, so `>=1.0.0 - 2.0.0` meant `>=1.0.0` and contained `2.5.0`. Now the range is invalid and `satisfies` returns `false`. Since 1.1.0, `1.0.0 - 2.0.0` without the operator is a hyphen range meaning `>=1.0.0 <=2.0.0`.

- **Build metadata in ranges.** The release candidate accepted `>=1.2.3+build`. 1.0.0 and 1.0.1 reject it, and 1.1.0 accepts it again and ignores the metadata.

- **Fixed validation and comparison.** The release candidate rejected prerelease identifiers with a zero after the first digit, such as `rc.105`, `rc.2024`, or `beta05`, and compared unsigned components of `2^31` and above incorrectly. Both are fixed, so such versions are valid and order correctly.

### Compile errors

- **Component types must be unsigned.** Replace `version<int, int, int>` with `version<>` (`std::uint32_t`) or other unsigned types. The defaults changed from `int` to `std::uint32_t`.
- **`prerelease_tag()` and `build_metadata()`** return `std::string_view` instead of `const std::string&`. Construct a `std::string` where you need one, for example for `.c_str()`.
- **`operator<=>`** returns `std::weak_ordering` instead of `std::strong_ordering`, because versions that differ only in build metadata are equivalent.
- **`version_compare_option`** is replaced by `prerelease_policy::{exclude, include}`, used only for range matching: `range_set::contains(v, policy)`.
- **Result types** convert to `bool` explicitly. Write `if (semver::parse(s, v))` or `static_cast<bool>(...)` instead of `bool ok = semver::parse(s, v);`.
- **`[[nodiscard]]`** now marks `parse` and the other result-returning functions. A bare `semver::parse(s, v);` warns, and fails under `-Werror` or `/WX`. Check the result, which also tells whether `v` was written.
- **`detail::compare_parsed`** is internal and changed. Use `compare(lhs, rhs)`.
- **CMake package.** The release candidate reported version `0.3.1` with `AnyNewerVersion`. 1.x reports its own version with same-major compatibility, so request `find_package(semver 1)` or no version.

New API you can use instead of hand-written code: the component constructor `version<>{1, 2, 3}`, `try_parse`, `from_string`, `try_parse_range`, `satisfies` with range text, `clean`, and `coerce`.

## Upgrading to 1.0.0 from 0.3.x

From 0.3.0, 0.3.1, or earlier. The API was rewritten, so start with the compile errors. If you build without exceptions, go directly to 1.1.0: 1.0.0 and 1.0.1 do not compile with `-fno-exceptions`.

### Behavior changes

These compile but can change results. Review stored versions, range strings from configuration files, and `catch` clauses.

- **Exception types.** `from_string` throws `std::system_error` (a `std::runtime_error`) instead of `std::invalid_argument`. Constructors throw `std::out_of_range` or `std::invalid_argument`, and bumps throw `std::overflow_error`. Catch `std::exception`, or use `try_parse` to avoid exceptions.

- **Prereleases in ranges.** 0.3.x let a prerelease match when any comparator in the branch had the same major, minor, and patch, even without a prerelease tag. So `>=1.0.0 <2.0.0` contained `2.0.0-rc.1`, while `>=1.0.0 <3.0.0` did not. Now a prerelease matches only a branch that names a prerelease with the same major, minor, and patch, as in node-semver. Pass `prerelease_policy::include` to match prereleases. See [Prerelease matching](reference.md#prerelease-matching).

- **Invalid ranges.** 0.3.x returned `true` for an empty range and for a trailing `||`, threw or read past the end for some invalid text, and hung on characters it did not know, such as `*`, `^`, `~`, tabs, or `\r`. Now `satisfies` returns `false` for any invalid range. Use `try_parse_range` to tell invalid text from a range that does not match, and `diagnose_range` to report the error position.

- **Prerelease tags.** 0.3.x accepted only `alpha`, `beta`, and `rc` with an optional number, in any letter case. Now any SemVer identifiers are accepted and compared as SemVer requires: case-sensitive ASCII order, so `1.0.0-Beta` is less than `1.0.0-alpha`. In 0.3.0 `1.0.0-rc` was equal to `1.0.0-rc.0`, now it is less.

- **Leading zeros** such as `01.2.3` or `1.0.0-rc.01` are invalid. Use [`coerce`](reference.md#cleaning-and-coercion) for versions like `01.07.02`. `coerce` drops a prerelease that has a leading zero: `coerce("1.0.0-rc.01")` gives `1.0.0`.

- **`from_chars` reads the longest valid prefix.** `"1.2.3abc"` succeeds and `ptr` points to `a`. Use `parse` to require the whole string, or check `ptr == last`.

- **Wider components.** `version<>` stores `std::uint32_t` components instead of `std::uint16_t` (`std::uint8_t` before 0.3.1), so versions such as `1.0.70000` now parse. Choose other unsigned types with `version<I1, I2, I3>`.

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

**`constexpr` versions.** `version` stores its qualifiers in `std::string`, so `constexpr semver::version v{1, 2, 3};` does not compile in C++17. Use `const` or `inline const` instead. In C++20, where `SEMVER_HAS_CONSTEXPR_CORE` is `1`, versions work inside constant evaluation such as `static_assert`, but storing one in a `constexpr` variable is not portable. See [`constexpr` support](limitations.md#constexpr-support).

**CMake package.** The installed package uses same-major compatibility instead of `AnyNewerVersion`, so `find_package(semver 0.3)` no longer finds 1.x. Request `find_package(semver 1)` or no version.

## Parsing user input

Strict parsing rejects many strings that appear in practice. Use the helper that matches the input instead of trimming it by hand:

| Input | Use |
| --- | --- |
| `v1.2.3`, `=1.2.3`, `1.2.3` with outer whitespace (Git tags, user input) | `semver::clean(s)` |
| `1.2`, `v1.2`, `01.07.02`, `1.2.3.4` (drops `.4`) | `semver::coerce(s)` |
| `refs/tags/v1.2.3`, `pkg@1.2.3`, `version 1.2` | `semver::coerce(s, semver::coerce_mode::search)` |
| range text from configuration or plugins | `semver::try_parse_range(s)`, and `semver::diagnose_range(s)` for the error position |

See [Cleaning and coercion](reference.md#cleaning-and-coercion) for the prefixes each function accepts.
