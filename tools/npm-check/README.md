# npm-check

`check.cjs` compares the C++ range parser and matcher with the pinned [node-semver](https://github.com/npm/node-semver) package. It exercises about 4,600 fixed and generated ranges under both prerelease policies. It also checks `min_version`, `intersects`, `gtr`, `ltr`, and `subset` against candidate versions. `versions.cjs` checks version operations such as `diff` and `inc`.

For syntax and matching, node-semver supplies the expected result wherever the two libraries agree. An unexplained difference makes the check exit with status 1. Each permitted difference must satisfy its own condition. For example, an overflow requires a bound that cannot be represented, and a `!=` operand must be a complete version.

Matching is checked per OR branch, accounting for the `0.0.0` lower bound under the default policy. A range that node-semver accepts only with `includePrerelease` is compared only under that policy. The [reference](../../doc/reference.md#differences-from-node-semver) lists the exceptions, and the [query examples](#query-differences) show how candidate versions are used.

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

`versions.cjs` sends about 470,000 queries using `std::uint64_t` components. It checks `compare`, `diff`, `compare_with_build`, `inc`, `clean`, and both modes of `coerce`. Inputs include fixed examples, generated versions and tags, and every string of up to five characters over a small alphabet.

Each C++ answer must match a model of the [documented behavior](../../doc/reference.md) that uses exact integers. The script then compares the model with node-semver and counts differences by cause. It exits with status 1 if a C++ answer disagrees with the model, a difference has no documented cause, or a documented cause has no example in the run.

## Negative controls

```sh
node negative.cjs
```

The script requires a clean run, then injects wrong answers through `--mutate <file>`. Controls cover accepting `v=1` like node-semver, false overflow, `!=` with a partial version, `^=` rejected for another reason, matching differences, missing or invalid minima, incorrect intersection witnesses, and wrong `min_version`, `intersects`, `gtr`, `ltr`, or `subset` answers, including ones that node-semver shares. Each must exit with 1 and identify the injected error. For `versions.cjs` it injects wrong answers of the version functions, most of them the answers of node-semver, and then disables each documented cause with `--without <function>:<cause>`. Every run must fail on exactly the affected function. `negative.cjs` fails if any control is missed and accepts `--probe <path>`.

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
