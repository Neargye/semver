# bench

Microbenchmark of `include/semver.hpp`: version parsing (valid, invalid, long prerelease, maximum components), `from_chars` prefix recovery, `valid`, `coerce`, `clean`, serialization, comparison, hashing, `inc`, range parsing, `contains` with both policies, `satisfies`, `min_version`, `intersects`, and `max_satisfying`.

Inputs come from a fixed generator that does not depend on the standard library, so every build sees the same corpus. Each case reports the median and minimum time per operation, the interquartile spread, allocations per operation, and the number of successful operations. A checksum of all results goes to the CSV file. It excludes hash values, which depend on the platform, so it is comparable across compilers. The first output line ends with a digest of the corpus. The CSV stores it too, and `--baseline` warns when the two runs used different inputs.

No dependencies besides a C++17 compiler. From the repository root, with output in the ignored `build-bench` directory:

```sh
mkdir -p build-bench
c++ -std=c++17 -O2 -DNDEBUG -Iinclude tools/bench/bench.cpp -o build-bench/bench
build-bench/bench --check
build-bench/bench --csv build-bench/current.csv
```

MSVC:

```bat
cl /nologo /std:c++17 /O2 /DNDEBUG /EHsc /Iinclude tools\bench\bench.cpp /Fobuild-bench\ /Fe:build-bench\bench.exe
```

Use Release builds only: debug or checked standard libraries (`_GLIBCXX_DEBUG`, `_ITERATOR_DEBUG_LEVEL`) change both time and allocations, and the tool prints a warning for them.

Options:

- `--check` runs one pass per case without timing. It fails with exit code 1 if a case expected to always succeed (or always fail) does not, which catches a broken corpus before anything is measured.
- `--filter <text>` runs only cases whose name contains the text, for example `--filter range`.
- `--reps <n>` sets the number of timed batches (default 15). `--min-ms <n>` sets the minimum batch duration (default 20).
- `--csv <file>` writes the results. `--baseline <file>` compares with a previous CSV.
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

The last column then shows `current / baseline` of the medians. `results differ` means that the success count or the checksum changed, so the change altered observable results, or the two headers are not comparable for that case. The public API used here is the same in v1.0.1.

Timing is noisy. Use an idle machine on mains power, run baseline and candidate alternately several times, and treat a ratio within the reported spread as no difference. Repeat on GCC, Clang, and MSVC before claiming an improvement. Allocation counts are deterministic for a given standard library, but they depend on its small-string buffer, so compare them only within one toolchain.

The comparison case uses equal numeric components to measure short, long, and numeric prerelease ordering. The corpus is synthetic. It covers short and long prereleases, OR branches, prerelease bounds, and `!=` exclusions, but not the distribution of real ranges. `tools/npm-check` holds a larger range corpus for correctness, not for timing.
