# npm-check

Differential check of `include/semver.hpp` against a pinned [node-semver](https://github.com/npm/node-semver) (`package.json`, `package-lock.json`). It compares range acceptance, matching with both prerelease policies, `min_version`, and `intersects` on about 3 800 fixed and generated ranges.

node-semver is an oracle for acceptance and matching where the two languages agree. Differences must follow the [documented semantics](../../doc/reference.md#differences-from-node-semver), otherwise the check exits with 1. Overflow exceptions require an unrepresentable bound. Matching uses node-semver per OR branch, adjusted for the documented `0.0.0` lower bound under the default policy. Query checks also search a bounded set of witnesses, so a passing run is not an exhaustive proof.

Requires Node.js 18 or newer and a C++17 compiler. From this directory:

```sh
npm ci
c++ -std=c++17 -O2 -I../../include probe.cpp -o probe
node check.cjs
```

On Windows, name the binary `probe.exe`, or pass another path with `--probe <path>`. `--out <file>` writes the full report as JSON, and `--seed <n>` changes the generated ranges.

Update the pinned version only together with a review of the new differences.

## Negative controls

```sh
node negative.cjs
```

The script requires a clean run, then injects wrong answers through `--mutate <file>`. Controls cover false overflow, matching differences, missing or invalid minima, and incorrect intersection witnesses. Each must exit with 1 and identify the injected error. `negative.cjs` fails if any control is missed and accepts `--probe <path>`.

## Query differences

node-semver 7.8.5 is not an oracle for `min_version` or `intersects`:

| Range and policy | This library's minimum | node-semver's minimum |
|---|---|---|
| `*`, include prereleases | `0.0.0-0` | `0.0.0` |
| `>0.0.0-0`, default | `0.0.0-0.0` | `0.0.0` |
| `>=2 \|\| 1 0.2.3`, default | `2.0.0` | `null` |

Under the default policy, `=2.0.0-rc.1` and `^2.0.0-rc.1 || ^2 <=0.2.3-beta` share `2.0.0-rc.1`, but node-semver reports no intersection. Conversely, it reports an intersection for `<=0.0.0-0` and `<1.0.0`, which share no version. These cases have explicit C++ regressions.

## Compare with a baseline

Build a second `probe.cpp` executable against the header you want to preserve, then pass its path:

```sh
node check.cjs --probe ./probe --baseline /path/to/baseline-probe --seed 20261027 --out comparison.json
```

Every query is sent to both executables. The first differing response prints the seed, query, and both answers, is saved to `--out` when supplied, and causes exit code 1. Execution and protocol errors also fail the check.

Use the exact pre-change header and comparable platform settings. Numeric `std::errc` values can differ across platforms, and intentional release changes are not automatically accepted. This mode covers the generated queries, not every input or API.
