# bench

Microbenchmark of `include/semver.hpp`: version parsing (valid, invalid, long prerelease, maximum components), `from_chars` prefix recovery, `valid`, `coerce`, `clean`, serialization, comparison, hashing, `inc`, range parsing, `contains` with both policies, `satisfies`, `min_version`, `intersects`, and `max_satisfying`.

Every build uses the same generated inputs. Each case reports median and minimum time per operation, interquartile spread, allocations per operation, and the number of successes. The CSV records a result checksum for each case, excluding platform-dependent hash values. It also records an input digest so `--baseline` can warn if the inputs changed.

No dependencies besides a C++17 compiler. From the repository root, with output in the ignored `build-bench` directory:

```sh
mkdir -p build-bench
c++ -std=c++17 -O2 -DNDEBUG -Iinclude tools/bench/bench.cpp -o build-bench/bench
build-bench/bench --check
build-bench/bench --csv build-bench/current.csv
```

From a Visual Studio developer command prompt:

```bat
if not exist build-bench mkdir build-bench
cl /nologo /std:c++17 /O2 /DNDEBUG /EHsc /Iinclude tools\bench\bench.cpp /Fobuild-bench\ /Fe:build-bench\bench.exe
```

Use Release builds only: debug or checked standard libraries (`_GLIBCXX_DEBUG`, `_ITERATOR_DEBUG_LEVEL`) change both time and allocations, and the tool prints a warning for them.

Options:

- `--check` runs one pass per case without timing. It exits with status 1 if a case with an expected success count gives a different count.
- `--filter <text>` runs only cases whose name contains the text, for example `--filter range`. If no case matches, the program exits with status 2 before opening the CSV file.
- `--reps <n>` sets the number of timed batches (default 15). `--min-ms <n>` sets the minimum batch duration (default 20).
- `--csv <file>` writes the results. If opening, writing, or closing the file fails, the program exits with status 2. `--baseline <file>` compares with a previous CSV.
- `--list` prints the case names.

## Compare with a baseline

Build the same `bench.cpp` against the header before and after the change, with the same compiler and flags:

```sh
mkdir -p build-bench/base
git show master:include/semver.hpp > build-bench/base/semver.hpp
c++ -std=c++17 -O2 -DNDEBUG -Ibuild-bench/base tools/bench/bench.cpp -o build-bench/bench-base
c++ -std=c++17 -O2 -DNDEBUG -Iinclude tools/bench/bench.cpp -o build-bench/bench
build-bench/bench-base --csv build-bench/base.csv
build-bench/bench --baseline build-bench/base.csv
```

The last column divides the current median by the baseline median. A ratio above `1` means the current build took longer. If you see `results differ`, the success count or result checksum changed. Check the results before comparing timings. To compare with the published 1.0.1 header, use `v1.0.1` in place of `master`.

Timing is noisy. Use an idle machine on mains power, run baseline and candidate alternately several times, and treat a ratio within the reported spread as no difference. Repeat on GCC, Clang, and MSVC before claiming an improvement. Allocation counts are deterministic for a given standard library, but they depend on its small-string buffer, so compare them only within one toolchain.

The comparison case uses equal numeric components to measure short, long, and numeric prerelease ordering. The corpus is synthetic. It covers short and long prereleases, OR branches, prerelease bounds, and `!=` exclusions, but not the distribution of real ranges. `tools/npm-check` holds a larger range corpus for correctness, not for timing.
