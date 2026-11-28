[![GitHub releases](https://img.shields.io/github/release/Neargye/semver.svg)](https://github.com/Neargye/semver/releases)
[![vcpkg package](https://img.shields.io/badge/vcpkg-package-blueviolet)](https://github.com/microsoft/vcpkg/tree/master/ports/neargye-semver)
[![Conan package](https://img.shields.io/badge/Conan-package-blueviolet)](https://conan.io/center/recipes/neargye-semver)
[![License](https://img.shields.io/github/license/Neargye/semver.svg)](LICENSE)

Header-only C++17 library for [Semantic Versioning 2.0.0](https://semver.org). Parse, validate, compare, format, and increment versions, or match them against version ranges. No dependencies.

```cpp
#include <cassert>
#include <semver.hpp>

int main() {
  const auto version = semver::from_string("1.2.3");
  assert(version.major() == 1);

  const auto range = semver::try_parse_range("^1.2");
  if (!range)
    return 1;

  assert(range->contains(version));
}
```

Use `clean` for a version tag, `coerce` for partial versions, and `coerce_mode::search` to extract a version from a longer string. `diagnose` explains why text is not a version.

```cpp
const auto tag = semver::clean("v1.2.3\n");  // 1.2.3
const auto partial = semver::coerce("1.2");  // 1.2.0
const auto found = semver::coerce("refs/tags/v1.2.3", semver::coerce_mode::search); // 1.2.3

const auto error = semver::diagnose("v1.2");
// error.position == 0, error.message() is "invalid character",
// error.hint_message() is "try semver::coerce"
```

## Features

- Strict SemVer 2.0.0 parsing with a configurable input limit, plus `clean` and `coerce` for tags and partial versions.
- Error position, reason, and hint for invalid text (`diagnose`, `diagnose_range`).
- Match ranges such as `^1.2`, `1.x`, and `1.2 - 2.3`. Combine constraints with whitespace (AND) or `||` (OR).
- Find the lowest matching version, check whether a version lies above or below a range and whether ranges overlap or contain one another, and print a parsed range.
- Unsigned component types of your choice. Versions of different types compare directly.
- `from_chars` and `to_chars`, streams, `std::hash`, and `std::format` where available.
- Compile-time use where the compiler and standard library support it.

## Documentation

| Document | Contents |
| --- | --- |
| [Reference](doc/reference.md) | the whole API with examples |
| [Limitations](doc/limitations.md) | component types, input limit, exceptions, range grammar, `constexpr` support |
| [Migration](doc/migration.md) | upgrading from 0.3.x, 1.0.0-rc, and 1.0.x |
| [Examples](example/) | basic use, ranges, and [parse diagnostics](example/diagnostics_example.cpp) |
| [Changelog](CHANGELOG.md) | changes in each release |

## Integration

Copy [`semver.hpp`](include/semver.hpp) into your project's include path, or use one of the integrations below. Replace `vx.y.z` with a release tag and `x.y.z` with the package version.

- **vcpkg:** `neargye-semver`
- **Conan:** `neargye-semver/x.y.z`
- **CPM:** `CPMAddPackage(GITHUB_REPOSITORY Neargye/semver GIT_TAG vx.y.z)`
- **CMake package** (CMake 3.15 or newer):

  ```cmake
  find_package(semver CONFIG REQUIRED)
  target_link_libraries(your_target PRIVATE semver::semver)
  ```

- **CMake subproject:** `add_subdirectory(semver)` or `FetchContent` gives the same `semver::semver` target.

  ```cmake
  include(FetchContent)
  FetchContent_Declare(semver GIT_REPOSITORY https://github.com/Neargye/semver.git GIT_TAG vx.y.z)
  FetchContent_MakeAvailable(semver)
  target_link_libraries(your_target PRIVATE semver::semver)
  ```

To install from a checkout:

```sh
cmake -S . -B build
cmake --install build --prefix <dir>
```

After editing `semver.hpp`, configure or build again so the install step picks up the updated header.

`SEMVER_OPT_BUILD_TESTS`, `SEMVER_OPT_BUILD_EXAMPLES`, and `SEMVER_OPT_INSTALL` are `ON` in a top-level build and `OFF` in a subproject.

## Compiler compatibility

C++17 or newer with:

- GCC 9 or newer
- Clang 9 or newer
- Visual Studio 2019 or newer
- Xcode 16 or newer

Compile-time version parsing and range matching require C++20 and standard library support. See the [feature flags](doc/limitations.md#constexpr-support) for each operation.

## [MIT License](LICENSE)
