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

Real-world input and errors:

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
- Ranges: wildcards, comparators, `~`, `^`, and hyphens (`1.2 - 2.3`), joined with spaces (AND) and `||` (OR).
- Range queries: `min_version`, `intersects`, `gtr`, `ltr`, `subset`, and range text output.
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

Copy [`semver.hpp`](include/semver.hpp), or use a package manager:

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

The install step copies the header as it was at configure time. After editing `semver.hpp`, configure or build again before installing.

`SEMVER_OPT_BUILD_TESTS`, `SEMVER_OPT_BUILD_EXAMPLES`, and `SEMVER_OPT_INSTALL` are `ON` in a top-level build and `OFF` in a subproject.

## Compiler compatibility

C++17 or newer with:

- GCC 9 or newer
- Clang 9 or newer
- Visual Studio 2019 or newer
- Xcode 16 or newer

Compile-time use needs C++20 and a capable standard library. See [`constexpr` support](doc/limitations.md#constexpr-support).

## [MIT License](LICENSE)
