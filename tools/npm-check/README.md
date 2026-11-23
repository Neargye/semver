# npm-check

Differential check of `include/semver.hpp` against a pinned [node-semver](https://github.com/npm/node-semver) (`package.json`, `package-lock.json`). It compares range acceptance, matching with both prerelease policies, `min_version`, `intersects`, `gtr`, `ltr`, and `subset` on about 4 600 fixed and generated ranges. A second script, `versions.cjs`, compares the version functions.

node-semver is an oracle for acceptance and matching where the two languages agree. Differences must follow the [documented semantics](../../doc/reference.md#differences-from-node-semver), otherwise the check exits with 1. Overflow exceptions require an unrepresentable bound. A range with `!=` is explained only if every `!=` precedes a complete version and node-semver accepts the range with `=` in their place. A rejected `^=` range is explained only if this library accepts it without that `=`. A range that node-semver accepts only with `includePrerelease`, such as `1 - =2.3.4`, is matched under that policy only. Matching uses node-semver per OR branch, adjusted for the documented `0.0.0` lower bound under the default policy. Query checks also search a bounded set of witnesses, so a passing run is not an exhaustive proof.

Requires Node.js 18 or newer and a C++17 compiler. From this directory:

```sh
npm ci
c++ -std=c++17 -O2 -I../../include probe.cpp -o probe
node check.cjs
node versions.cjs
```

On Windows, name the binary `probe.exe`, or pass another path with `--probe <path>`. `--out <file>` writes the full report as JSON, and `--seed <n>` changes the generated ranges of `check.cjs`.

Update the pinned version only together with a review of the new differences.

## Version functions

`versions.cjs` sends about 470 000 queries for `compare`, `diff`, `compare_with_build`, `inc`, `clean`, and `coerce` in both modes, with `std::uint64_t` components. The inputs are fixed lists, generated versions and tags, and every string of up to five characters over a small alphabet.

The check has two layers. Every answer must equal a model of the [documented behavior](../../doc/reference.md) that the script computes with exact integers. Every difference between that model and node-semver must then have one of the documented causes, such as a tag with `major`, a result that would not be greater than the input, numbers above 2^53 - 1, kept build metadata, or the stricter prefix and suffix rules of `clean` and `coerce`. The script prints the number of differences per cause. It exits with 1 on an answer outside the model, on a difference without a cause, and on a cause that explains nothing.

## Negative controls

```sh
node negative.cjs
```

The script requires a clean run, then injects wrong answers through `--mutate <file>`. Controls cover false overflow, `!=` with a partial version, `^=` rejected for another reason, matching differences, missing or invalid minima, incorrect intersection witnesses, and wrong `min_version`, `intersects`, `gtr`, `ltr`, or `subset` answers, including ones that node-semver shares. Each must exit with 1 and identify the injected error. For `versions.cjs` it injects wrong answers of the version functions, most of them the answers of node-semver, and then disables each documented cause with `--without <function>:<cause>`. Every run must fail on exactly the affected function. `negative.cjs` fails if any control is missed and accepts `--probe <path>`.

## Query differences

node-semver 7.8.5 is not an oracle for `min_version`, `intersects`, `gtr`, `ltr`, or `subset`:

| Range and policy | This library's minimum | node-semver's minimum |
|---|---|---|
| `*`, include prereleases | `0.0.0-0` | `0.0.0` |
| `>0.0.0-0`, default | `0.0.0-0.0` | `0.0.0` |
| `>=2 \|\| 1 0.2.3`, default | `2.0.0` | `null` |

Under the default policy, `=2.0.0-rc.1` and `^2.0.0-rc.1 || ^2 <=0.2.3-beta` share `2.0.0-rc.1`, but node-semver reports no intersection. Conversely, it reports an intersection for `<=0.0.0-0` and `<1.0.0`, which share no version. These cases have explicit C++ regressions.

The check verifies every `min_version` and `intersects` answer of this library, including the ones node-semver shares, against a dense set of versions around the bounds. A minimum must match its range, and no matched version of the set may be lower. `intersects` must be `true` exactly when the set has a common version.

node-semver `gtr` and `ltr` compare with one lower and one upper bound per branch. The check therefore verifies every answer of this library against all matched versions of a dense set around the bounds and the version, plus `9007199254740991.0.0`, under both matchers:

| Version, range, default policy | This library `gtr`, `ltr` | node-semver `gtr`, `ltr` |
|---|---|---|
| `1.2.3-beta`, `1.x` | `false`, `false` | `true`, `true` |
| `1.0.0`, `~1.2.3 >=0.0.1` | `false`, `true` | `true`, `true` |
| `0.0.0`, `<0.0.0-0` | `false`, `false` | `true`, `false` |
| `3.0.0`, `^1 \|\| >=3 <3` | `true`, `false` | `false`, `false` |
| `2.0.0`, `1.2.3 - 1.2.3` | `true`, `false` | `false`, `true` |
| `0.0.0-alpha`, `<1.0.0` | `false`, `true` | `true`, `false` |

`subset` answers are checked the same way, against the versions of the dense set that `sub` matches and `dom` does not:

| Sub, dom, default policy | This library | node-semver |
|---|---|---|
| `>=1 <3`, `>=1 <2 \|\| >=2 <3` | `true` | `false` |
| `<0.0.0-0`, `1.x` | `true` | `false` |
| `<1`, `>=0.0.0` | `true` | `false` |
| `1.2.3-0 1.x`, `1.2.3` | `false` | `true` |

## Compare with a baseline

Build a second `probe.cpp` executable against the header you want to preserve, then pass its path:

```sh
node check.cjs --probe ./probe --baseline /path/to/baseline-probe --seed 20261027 --out comparison.json
```

Every query is sent to both executables. The first differing response prints the seed, query, and both answers, is saved to `--out` when supplied, and causes exit code 1. Execution and protocol errors also fail the check.

Use the exact pre-change header and comparable platform settings. Numeric `std::errc` values can differ across platforms, and intentional release changes are not automatically accepted. This mode covers the generated queries, not every input or API.
