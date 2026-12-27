[![GitHub releases](https://img.shields.io/github/release/Neargye/semver.svg)](https://github.com/Neargye/semver/releases)
[![vcpkg package](https://img.shields.io/badge/vcpkg-package-blueviolet)](https://github.com/microsoft/vcpkg/tree/master/ports/neargye-semver)
[![Conan package](https://img.shields.io/badge/Conan-package-blueviolet)](https://conan.io/center/recipes/neargye-semver)
[![License](https://img.shields.io/github/license/Neargye/semver.svg)](LICENSE)

Header-only C++17 library for [Semantic Versioning 2.0.0](https://semver.org). Parse, compare, format, and increment versions, and match them against npm-style ranges. No dependencies.

```cpp
#include <cassert>
#include <semver.hpp>

int main() {
  const auto version = semver::from_string("1.2.3");
  assert(version.major() == 1);

  const auto range = semver::try_parse_range("^1.2");
  assert(range && range->contains(version));
}
```

Read versions that are not strict SemVer:

```cpp
const auto tag = semver::clean("v1.2.3\n");  // 1.2.3
const auto partial = semver::coerce("1.2");  // 1.2.0
const auto found = semver::coerce("refs/tags/v1.2.3", semver::coerce_mode::search); // 1.2.3
```

Explain an error in a range from a user or a configuration file:

```cpp
const auto error = semver::diagnose_range(">=1.2 <2.x.1");
// error.position, error.message(), error.hint_message()
```

## Features

- Strict SemVer 2.0.0 parsing with an input limit, plus `clean` and `coerce` for tags and partial versions.
- Ranges such as `^1.2`, `1.x`, `1.2 - 2.3`, and `>=1.2 <2 || 3.x`, matched as in node-semver except for the [documented differences](doc/reference.md#differences-from-node-semver).
- Range queries: lowest matching version, overlap, subset, and whether a version lies above or below a range.
- Position, reason, and hint for invalid text.
- Component types of your choice.
- `from_chars`, `to_chars`, streams, `std::hash`, and `std::format` where available.

## Documentation

| Document | Contents |
| --- | --- |
| [Reference](doc/reference.md) | the whole API with examples |
| [Limitations](doc/limitations.md) | limits, exceptions, compatibility, range grammar, `constexpr` support |
| [Migration](doc/migration.md) | upgrading from 0.3.x, 1.0.0-rc, and 1.0.x |
| [Examples](example/) | basic use, ranges, and diagnostics |
| [Changelog](CHANGELOG.md) | changes in each release |

## Integration

Copy [`semver.hpp`](include/semver.hpp) into your include path, or use a package. Replace `vx.y.z` with a release tag and `x.y.z` with its version.

- **vcpkg:** `neargye-semver`
- **Conan:** `neargye-semver/x.y.z`
- **CPM:** `CPMAddPackage(GITHUB_REPOSITORY Neargye/semver GIT_TAG vx.y.z)`
- **CMake package** (CMake 3.15 or newer):

  ```cmake
  find_package(semver 1 CONFIG REQUIRED)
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

`SEMVER_OPT_BUILD_TESTS`, `SEMVER_OPT_BUILD_EXAMPLES`, and `SEMVER_OPT_INSTALL` are `ON` in a top-level build and `OFF` in a subproject.

## Compiler compatibility

C++17 with GCC 9, Clang 9, Visual Studio 2019, Xcode 16, or newer.

Compile-time parsing needs C++20 and standard library support. See [`constexpr` support](doc/limitations.md#constexpr-support).

## [MIT License](LICENSE)
