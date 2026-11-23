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

Invalid input reports where and why parsing fails, with a hint when one helps:

```cpp
const auto diagnostic = semver::diagnose("v1.2");
// diagnostic.position == 0, message() is "invalid character", hint_message() is "try semver::coerce".
// semver::from_string("v1.2") throws std::system_error, its what() starts with
// semver: invalid version "v1.2" at 0: invalid character (try semver::coerce)
```

## Features

- SemVer 2.0.0 parsing and validation with configurable input limits.
- Configurable unsigned component types (`version<>` uses `std::uint32_t`).
- Compare versions and match ranges across different component types.
- Wildcard, partial, comparator, tilde (`~`), caret (`^`), and hyphen (`1.2 - 2.3`) ranges. Combine constraints with spaces (AND) or `||` (OR).
- Range matching, intersection checks, minimum-version queries, `gtr`, `ltr`, `subset`, and range text output.
- Parse diagnostics with the error position, reason, and hint (`diagnose`, `diagnose_range`). Exception messages show the input.
- `from_chars`/`to_chars`, streams, `std::hash`, and optional `std::format` support.
- Lenient `clean` and `coerce` for Git tags such as `v1.2.3` and partial versions such as `1.2`.
- Compile-time parsing where the compiler and standard library support it.

## Documentation

- [Reference](doc/reference.md)
- [Limitations](doc/limitations.md)
- [Migration](doc/migration.md) from 0.3.x, 1.0.0-rc, and 1.0.x
- [Examples](example/)
- [Changelog](CHANGELOG.md)

## Integration

Copy [`semver.hpp`](include/semver.hpp), or use a package manager:

- **vcpkg:** `neargye-semver`
- **Conan:** `neargye-semver/x.y.z`
- **CPM:** `CPMAddPackage(GITHUB_REPOSITORY Neargye/semver GIT_TAG vx.y.z)`
- **CMake package:**

  ```cmake
  find_package(semver CONFIG REQUIRED)
  target_link_libraries(your_target PRIVATE semver::semver)
  ```

- **CMake subproject:** `add_subdirectory(semver)` or `FetchContent` provides the same `semver::semver` target.

  ```cmake
  include(FetchContent)
  FetchContent_Declare(semver GIT_REPOSITORY https://github.com/Neargye/semver.git GIT_TAG vx.y.z)
  FetchContent_MakeAvailable(semver)
  target_link_libraries(your_target PRIVATE semver::semver)
  ```

To install the package from a checkout, run `cmake -S . -B build` and then `cmake --install build --prefix <dir>`. The options `SEMVER_OPT_BUILD_TESTS`, `SEMVER_OPT_BUILD_EXAMPLES`, and `SEMVER_OPT_INSTALL` are on in a top-level build and off in a subproject.

More examples are available in [`example/`](example/).
See [`diagnostics_example.cpp`](example/diagnostics_example.cpp) for error positions and reuse of a parsed range.

## Compiler compatibility

semver requires C++17 or newer and supports:

- GCC >= 9
- Clang/LLVM >= 9
- Visual Studio >= 2019
- Xcode >= 16

Compile-time use requires C++20 and depends on the standard library. See [`constexpr` support](doc/limitations.md#constexpr-support).

## [MIT License](LICENSE)
