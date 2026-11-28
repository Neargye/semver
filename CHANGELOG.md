# Changelog

## 1.1.0

### Changed

- `inc` can promote a prerelease to a release. A patch increment on `1.2.3-rc.1` now gives `1.2.3`.
- `inc` now starts a new `rc` prerelease at `rc.0` and advances `rc.1` to `rc.2`. A tag change that would lower or repeat the version returns `std::nullopt`.
- `diff` now reports the release level when a prerelease becomes stable. For `1.0.0-rc.1` to `1.0.0`, it returns `major`.
- `compare_with_build` sorts numeric build identifiers by value, so `1.2.3+9` comes before `1.2.3+10`.
- With `prerelease_policy::include`, `~1.2` now matches `1.2.0-alpha` and `^0.2.3` excludes `0.2.3-alpha`.
- Minimum supported compilers are GCC 9, Clang 9, Visual Studio 2019, and Xcode 16.

### Added

- Ranges accept forms such as `1.2 - 2.3`, `^1.x`, and `>1.2`. Parsed ranges can also be printed.
- `gtr` and `ltr` check whether a version lies above or below a range. `subset` checks whether one range is contained in another.
- `diagnose` and `diagnose_range` show where parsing failed and why.
- `coerce_mode::search` extracts versions from text such as `refs/tags/v1.2.3`.
- `try_make` builds a version from components and returns `std::nullopt` instead of throwing.

### Fixed

- `intersects` detects overlaps beyond the largest version the component types can store.
- Fixed compile-time version and range operations on GCC and Clang.

See the [migration guide](doc/migration.md#upgrading-to-110) for upgrade examples and other compatibility changes.

## 1.0.1

- Fixed compilation after Windows headers define the `min` and `max` macros ([#63](https://github.com/Neargye/semver/issues/63)).
- CMake installations now include the project license.

## 1.0.0

- SemVer parsing and validation, cleaning and coercion, comparison, serialization, hashing, streams, and optional C++20 formatting.
- Configurable unsigned component types with checked construction and mixed-type comparison.
- Documented version ranges, increments, intersection checks, and minimum-version queries.
- Dependency-free single header with the installable `semver::semver` CMake target.

Upgrade steps from 0.3.x and 1.0.0-rc to 1.0.0 are in [doc/migration.md](doc/migration.md).

Requires C++17. CMake integration requires CMake 3.15+.
