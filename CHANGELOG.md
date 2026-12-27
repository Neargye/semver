# Changelog

## 1.1.0

See the [migration guide](doc/migration.md#upgrading-to-110) for changes that can affect your code.

### Added

- `diagnose` and `diagnose_range` report the position, the reason, and a hint for invalid text.
- Range forms such as `1.2 - 2.3`, `^1.x`, `>1.2`, `^=1.2`, and `==1.2.3`.
- `valid_range`, `gtr`, `ltr`, `subset`, and printing of ranges.
- `coerce_mode::search` finds a version in text such as `refs/tags/v1.2.3`.
- `try_make` builds a version from components without exceptions.
- `SEMVER_THROW(msg)` and `SEMVER_NOEXCEPTION` for builds without exceptions.

### Changed

- `clean` and `coerce` skip all ASCII whitespace, not only spaces.
- `from_string` errors show the input, the position, and the reason.
- `std::hash` values for components narrower than 64 bits on MSVC and on 32-bit targets with libc++.
- Minimum compilers are GCC 9, Clang 9, Visual Studio 2019, and Xcode 16.

### Fixed

- `intersects` finds overlaps beyond the largest version the component types can store.
- Compile-time version and range operations on GCC and Clang.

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
