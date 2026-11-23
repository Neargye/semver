// Differential check of include/semver.hpp against the pinned node-semver package.
// Compares range acceptance, matching for both prerelease policies, min_version, intersects, gtr, ltr, and subset.
// Unexplained differences fail the check, and so does a query answer that a brute-force witness disproves.
// See README.md and doc/reference.md for the supported differences.
//
// Usage: node check.cjs [--probe <path>] [--baseline <path>] [--out <file>] [--seed <n>] [--mutate <file>]
// --mutate replaces probe answers ({"<query>": "<answer>"}), for the negative controls in negative.cjs.
'use strict';
const fs = require('fs');
const cp = require('child_process');
const os = require('os');
const path = require('path');
const npm = require('semver');

const args = process.argv.slice(2);
const option = (name, fallback) => {
  const i = args.indexOf(name);
  if (i < 0)
    return fallback;
  if (i + 1 === args.length || args[i + 1].startsWith('--')) {
    console.error(`missing value for ${name}`);
    process.exit(2);
  }
  return args[i + 1];
};
const probePath = path.resolve(option('--probe', path.join(__dirname, process.platform === 'win32' ? 'probe.exe' : 'probe')));
const baselineOption = option('--baseline', null);
const baselinePath = baselineOption === null ? null : path.resolve(baselineOption);
const outPath = option('--out', null);
const seed = Number(option('--seed', 20261027)) >>> 0;
const mutateOption = option('--mutate', null);
const mutations = mutateOption === null ? new Map() : new Map(Object.entries(JSON.parse(fs.readFileSync(mutateOption, 'utf8'))));
const mutated = new Set();
let baselineRows = 0;

const pinned = require('./package.json').dependencies.semver;
const installed = require('semver/package.json').version;
if (installed !== pinned) {
  console.error(`node-semver ${installed} is installed, but ${pinned} is pinned; run "npm ci"`);
  process.exit(2);
}

// Queries and answers go through files: large piped input or output can come back truncated on Windows.
function runProbe(executable, lines) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'npm-check-probe-'));
  try {
    const inPath = path.join(dir, 'in.txt');
    const outPath = path.join(dir, 'out.txt');
    fs.writeFileSync(inPath, lines.join('\n') + '\n');
    const inFd = fs.openSync(inPath, 'r');
    const outFd = fs.openSync(outPath, 'w');
    let run;
    try {
      run = cp.spawnSync(executable, { stdio: [inFd, outFd, 'pipe'], encoding: 'utf8' });
    } finally {
      fs.closeSync(inFd);
      fs.closeSync(outFd);
    }
    if (run.error || run.status !== 0)
      throw new Error(`probe ${executable} failed (seed ${seed}): ${run.error || run.status} ${run.stderr || ''}`);
    const out = fs.readFileSync(outPath, 'utf8').split(/\r?\n/);
    out.pop();
    if (out.length !== lines.length)
      throw new Error(`probe ${executable} returned ${out.length} rows for ${lines.length} queries (seed ${seed})`);
    return out;
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
}

function probe(lines) {
  if (lines.length === 0)
    return [];
  const out = runProbe(probePath, lines);
  lines.forEach((l, i) => {
    if (mutations.has(l)) {
      out[i] = mutations.get(l);
      mutated.add(l);
    }
  });
  if (baselinePath !== null) {
    const baseline = runProbe(baselinePath, lines);
    for (let i = 0; i < out.length; ++i) {
      if (out[i] !== baseline[i]) {
        const failure = { seed, baseline: baselinePath, probe: probePath, query: lines[i], expected: baseline[i], actual: out[i], identicalRowsBeforeFailure: baselineRows + i };
        console.error('baseline mismatch: ' + JSON.stringify(failure));
        if (outPath)
          fs.writeFileSync(outPath, JSON.stringify({ baselineMismatch: failure }, null, 2) + '\n');
        process.exit(1);
      }
    }
    baselineRows += lines.length;
  }
  return out.map((l) => l.split('\t'));
}

let state = seed;
const next = () => (state = (Math.imul(state, 1664525) + 1013904223) >>> 0);
const pick = (a) => a[next() % a.length];

// Inputs.
const ops = ['', '=', '>', '>=', '<', '<=', '^', '~'];
const operands = [
  '0.0.0', '0.0.1', '0.1.0', '0.2.3', '1.0.0', '1.2.3', '1.2.4', '2.0.0', '0.0.0-0', '1.2.3-0', '1.2.3-alpha', '1.2.3-alpha.1', '2.0.0-rc.1', '0.2.3-beta',
  '0', '0.0', '0.1', '1', '1.2', '2',
  '*', 'x', 'X', '0.x', '1.x', '1.X', '1.2.x', '1.2.*', '0.0.x', '1.x.x', 'x.x',
  'v1.2.3', 'v1.2', 'v0', '1.2.3+build', '0.2.3+b.1', '1.2.3-alpha+b',
];
const singles = ops.flatMap((op) => operands.map((o) => op + o));
// Forms at or outside the edge of the documented grammar.
const edge = [
  '', ' ', '1.x.x', '*.*.*', '1.x.3', '*.2', 'v1.2.3', '=v1.2.3', '>=v1.2', 'V1.2.3', '1.2.3+build', '>=1.2.3+b.1', '1.2+b',
  'vv1', 'v*', 'vx', 'v1.x', '~v1.2', '^v1', '>= v1', 'v 1', '1.2.3-a+b', '^1.2.3+b', '1.2.3+b - 2+c', '1.x+b', '*+b', '1.2.3+', '1.2.3+b..c', '1.2.3+b_c',
  '1.2.3+b+c', '1.2.3 +b', '+b', 'v=1', '=v=1', '1.2.3-rev1+b', '1.2.3-v2+b', '~v1.2.3-rc.v1+meta',
  '1.2.3 - 2.3.4', '1.2 - 2', '* - 1.2.3', '1.2.3-2.3.4', '=1 - 2', '1 - =2', '1.2.3-alpha - 2', '1 - 2.0.0-rc.1', '0 - 0.0.0-beta',
  '0.0.0 - 1', '1.x - 2.x.x', '1.2.3 - *', '* - *', '2 - 1', '1 - 2 || 3', '>=1 1 - 2', '1 - 2 <3', '1 -2', '1- 2', '1 - 2 - 3', 'v1 - v2',
  '1.2.3+b - 2', '1.2.3 - 4294967295.0.0', '4294967295 - 5', '1.2.3  -   2.3.4', '~>1.2', '~=1.2', '~> 1.2', '~>=1.2', '1.2.3 - =v2', '=1.2 - =2', '1 - =2.3.4-rc.1', '==1.2.3', '>=1.2, <2', '>= 1.2.3', '> =1.2.3',
  '>=1.2.3<2', '1.2.3 ||', '|| 1.2.3', '1.2.3 || || 2.0.0', '1.2.3 | 2.0.0', '!=1.2', '^ 1.2', '~ 1.2', '01.2.3',
  '1.2.3-01', '1.2.3-', '1.2.3-alpha..1', '1.2.3-al_pha', '  1.2.3  ', '>=1.2.3  <2.0.0', '1.2.3||2.0.0', '>1.2.3-alpha.0',
  '^0.0.0-0', '~0.0.0-0', '<0.0.0', '<0.0.0-0', '>*', '<*', '>=*', '=*', '^*', '~*', '>x', '~1.x.3', '^*.1', '1.x.x-alpha', '>=1.x.x', '^x.x','<=1.x', '>1.2', '<=1.2', '=1.2',
  '>=1.2.3 <2.0.0 || >=3.0.0', '~1.2.3-alpha || *', '4294967295.0.0', '^4294967295.0.0', '4294967296.0.0', '9007199254740991.0.0', '1.2.3.4', '1.2.3-alpha+build',
  '4294967296 || *', '* || ^4294967296',
  '!=1.2.3 !=1.x', '^=1.2.3', '^=1.2', '^=1.2 >=1.2.3', '1||^=1.2.3',
];
// These fixed cases must parse even when node-semver rejects them.
const acceptedExtensions = new Set([
  '!=v1.2.3', '!=1.2.3', '1||!=1.2.3', '>=1.2.3||!=2.0.0', '!= 1.2.3', '!=1.2.3-rc.1 !=2.0.0+b',
  '=1.2.3 - 2', '1 - =2.3.4',
]);
const versions = [];
for (const core of ['0.0.0', '0.0.1', '0.0.2', '0.1.0', '0.1.1', '0.2.3', '0.2.4', '0.3.0', '1.0.0', '1.1.9', '1.2.0', '1.2.3', '1.2.4', '1.3.0', '2.0.0', '2.0.1', '3.0.0']) {
  for (const pre of ['', '-0', '-alpha', '-alpha.0', '-alpha.1', '-beta', '-rc.1'])
    versions.push(core + pre);
}
versions.push('1.2.3+build.5', '1.2.3-alpha+build');

const npmValid = (r) => npm.validRange(r) !== null && npm.validRange(r, { includePrerelease: true }) !== null;
// One Range object per range and policy: the witness checks test the same range at many versions.
const npmRanges = [new Map(), new Map()];
const npmRange = (r, include) => {
  const cache = npmRanges[include ? 1 : 0];
  if (!cache.has(r))
    cache.set(r, new npm.Range(r, { includePrerelease: include }));
  return cache.get(r);
};
const npmTest = (r, v, include) => npmRange(r, include).test(v);

// Generated ranges use only comparators that both sides accept, so a rejected form cannot hide matching.
const singleAccept = probe(singles.map((r) => 'V\t' + r));
const commonSingles = singles.filter((r, i) => singleAccept[i][0] === '0' && npmValid(r));
const generated = [];
for (let i = 0; i < 4000; i++) {
  const branches = [];
  for (let b = 1 + (next() % 3); b > 0; b--) {
    const cs = [];
    for (let c = 1 + (next() % 3); c > 0; c--)
      cs.push(pick(commonSingles));
    branches.push(cs.join(' '));
  }
  generated.push(branches.join(' || '));
}
// Hyphen ranges are whole branches of two bare operands.
const bareOperands = commonSingles.filter((r) => /^v?[\d*xX]/.test(r));
for (let i = 0; i < 1000; i++) {
  const branches = [];
  for (let b = 1 + (next() % 2); b > 0; b--)
    branches.push(next() % 3 === 0 ? pick(commonSingles) : `${pick(bareOperands)} - ${pick(bareOperands)}`);
  generated.push(branches.join(' || '));
}
const ranges = [...new Set([...singles, ...edge, ...acceptedExtensions, ...generated])];

// Known causes are documented in README.md and doc/reference.md.
const OUT_OF_RANGE = 34;
// != is an extension only as a comparator with a complete version. The range with = in place of every != must be
// one that node-semver accepts, so a partial operand or another rejected form next to != stays unexplained.
const withoutNotEqual = (r) => {
  const plain = r.replace(/(^|\s|\|\|)!=(?=\s*v?\d+\.\d+\.\d+(?![.\d]))/g, '$1=');
  return plain !== r && !plain.includes('!=') ? plain : null;
};
// node-semver reads ^=1.2.3 as ^1.2.3 and this library rejects it. The rejection is explained only if this library
// accepts the range without that = (caretEc is its error code there) and node-semver reads both texts alike.
const withoutCaretEquals = (r) => r.replace(/(^|\s|\|\|)\^=/g, '$1^');
function acceptanceCause(r, ourEc, npmAccepts, caretEc) {
  if (!npmAccepts) {
    const plain = withoutNotEqual(r);
    if (plain !== null && npmValid(plain))
      return '!= is an extension of this library';
    return /(^|\|\|)\s*=\s*v?\d+\.\d+\.\d+\S*\s+-\s|\s-\s+=\s*v?\d+\.\d+\.\d+(?![-.\d])/.test(r) ? '= before a complete hyphen end' : null;
  }
  if (ourEc === OUT_OF_RANGE) {
    // Include shorthand-generated bounds, not just the components written in the input. Check each || branch
    // separately: npm collapses a set with a * branch to *, which hides an overflowing bound in another branch.
    const overflow = r.split('||').some((text) => new npm.Range(text).set.some((branch) => branch.some(({ semver: v }) =>
      [v.major, v.minor, v.patch].some((component) => component > 0xffffffff))));
    return overflow ? 'bound does not fit the component type' : null;
  }
  const caret = withoutCaretEquals(r);
  if (caret !== r && caretEc === 0 && [false, true].every((include) =>
    npm.validRange(caret, { includePrerelease: include }) === npm.validRange(r, { includePrerelease: include })))
    return 'node-semver reads ^= as ^';
  if (r.trim() === '' || r.split('||').some((b) => b.trim() === ''))
    return 'empty input or empty || branch';
  if (/(^|[\s=<>~^|])v(v|[*xX])/.test(r))
    return 'v before a wildcard or a second v';
  if (/~>=|~\s+[>=]/.test(r))
    return '~>= or whitespace after ~';
  if (/[<>=]\s+=/.test(r))
    return 'whitespace inside an operator';
  if (/(^|[\s=<>~^|])v?(?!\d+\.\d+\.\d+)[\dxX*][\dxX*.]*\+/.test(r))
    return 'build metadata on a partial or wildcard version';
  if (/(^|\s)\+|\+[0-9A-Za-z.-]*\+/.test(r))
    return 'detached or repeated build metadata';
  if (/(^|[\s=<>~^|])v=/.test(r))
    return 'v=';
  if (/(^|[\s~^<>=]|\d\.)[*xX](\.[*xX])*(\.\d|-)/.test(r))
    return 'numeric component or qualifier after a wildcard';
  return null;
}

const branchesOf = (r) => r.split(/\s*\|\|\s*/);
const hyphenOf = (b) => /^\s*=?\s*(\S+)\s+-\s+=?\s*(\S+)\s*$/.exec(b);
const comparatorsOf = (b) => b.trim().split(/\s+/).reduce((acc, t) => {
  if (acc.length && /^[<>=~^]+$/.test(acc[acc.length - 1]))
    acc[acc.length - 1] += t;
  else
    acc.push(t);
  return acc;
}, []);
// A full wildcard operand, alone or after an operator that keeps it a wildcard. >* and <* are not wildcards: they match nothing on both sides.
const isWildcard = (c) => /^(>=|<=|=|~|\^)?[*xX](\.[*xX]){0,2}$/.test(c);
// node-semver removes a >=0.0.0 lower bound under the default policy, also from expansions such as 0, 0.x, ^0.0, and ~0.
// This library keeps it, so a 0.0.0 prerelease fails such a branch.
// A hyphen range keeps its lower end as a >= bound.
const lowerBoundsOf = (b) => {
  const h = hyphenOf(b);
  return h ? (isWildcard(h[1]) ? [] : ['>=' + h[1]]) : comparatorsOf(b);
};
const keepsZeroBound = (b) => lowerBoundsOf(b).some((c) => {
  if (c.startsWith('<') || isWildcard(c))
    return false;
  const e = new npm.Range(c).range;
  return e === '' || e === '*' || e.startsWith('<');
});
const isZeroPrerelease = (v) => {
  const p = npm.parse(v);
  return p.major === 0 && p.minor === 0 && p.patch === 0 && p.prerelease.length > 0;
};
// Expected answer of this library: node-semver per || branch (node-semver lets a * branch absorb the others),
// adjusted by the documented 0.0.0 lower bound under the default policy. A difference is explained only if this
// library gives that answer.
const expectedBranches = [new Map(), new Map()];
function expectedMatch(r, v, include) {
  const cache = expectedBranches[include ? 1 : 0];
  if (!cache.has(r))
    cache.set(r, branchesOf(r).map((b) => ({ range: npmRange(b, include), zeroBound: !include && keepsZeroBound(b) })));
  return cache.get(r).some((b) => b.range.test(v) && !(b.zeroBound && isZeroPrerelease(v)));
}
function matchCause(r, v, include, ours) {
  const bs = branchesOf(r);
  const perBranch = bs.some((b) => npmTest(b, v, include));
  const model = expectedMatch(r, v, include);
  if (ours !== model || ours === npmTest(r, v, include))
    return null;
  if (model !== perBranch)
    return 'node-semver drops a 0.0.0 lower bound';
  return 'a * branch absorbs other branches in node-semver';
}
// All differences at the given versions must be explained, and there must be at least one.
function matchCauses(checks, include) {
  const causes = checks.filter((c) => c.ours !== npmTest(c.range, c.version, include)).map((c) => matchCause(c.range, c.version, include, c.ours));
  return causes.length > 0 && causes.every(Boolean) ? causes[0] : null;
}

const report = { node_semver: installed, node: process.version, seed, counts: {}, causes: { acceptance: {}, matching: {}, min_version: {}, intersects: {}, outside: {}, subset: {} }, unknown: { acceptance: [], matching: [], min_version: [], intersects: [], outside: [], subset: [] } };
const record = (area, cause, item) => {
  if (cause)
    report.causes[area][cause] = (report.causes[area][cause] || 0) + 1;
  else
    report.unknown[area].push(item);
};

// 1. Acceptance.
const accept = probe(ranges.map((r) => 'V\t' + r));
const caretRanges = ranges.filter((r) => withoutCaretEquals(r) !== r);
const caretAccept = probe(caretRanges.map((r) => 'V\t' + withoutCaretEquals(r)));
const caretEc = new Map(caretRanges.map((r, i) => [r, Number(caretAccept[i][0])]));
const common = [];
// Accepted here and by node-semver only with includePrerelease (such as 1 - =2.3.4): matching is compared under include.
const includeOnly = new Set();
ranges.forEach((r, i) => {
  const ec = Number(accept[i][0]);
  const theirs = npmValid(r);
  if (ec !== 0 && acceptedExtensions.has(r))
    return record('acceptance', null, { range: r, ours: ec, npm: npm.validRange(r) });
  if (ec === 0 && npm.validRange(r) === null && npm.validRange(r, { includePrerelease: true }) !== null)
    includeOnly.add(r);
  if ((ec === 0) === theirs) {
    if (theirs)
      common.push(r);
    return;
  }
  record('acceptance', acceptanceCause(r, ec, theirs, caretEc.get(r)), { range: r, ours: ec, npm: npm.validRange(r) });
});

// 2. Matching.
const pairs = [...common, ...includeOnly].flatMap((r) => versions.map((v) => [r, v]));
const match = probe(pairs.map(([r, v]) => `M\t${r}\t${v}`));
pairs.forEach(([r, v], i) => {
  for (const include of includeOnly.has(r) ? [true] : [false, true]) {
    const ours = match[i][include ? 1 : 0] === '1';
    if (ours !== npmTest(r, v, include) || ours !== expectedMatch(r, v, include))
      record('matching', matchCause(r, v, include, ours), { range: r, version: v, include, ours });
  }
});

// node-semver is not an oracle for the queries below, and it can be wrong in the same way as this library. Every
// answer is therefore checked, not only the differences: against brute-force witnesses from a dense universe around
// every bound, under this library's matcher and under the expected one.
function universe(a, b) {
  const cores = new Set(['0.0.0']);
  for (const m of `${a} ${b}`.matchAll(/(\d+)(?:\.(\d+))?(?:\.(\d+))?/g)) {
    const [x, y, z] = [Number(m[1]), Number(m[2] || 0), Number(m[3] || 0)];
    for (const c of [[x, y, z], [x, y, z + 1], [x, y + 1, 0], [x + 1, 0, 0]])
      cores.add(c.join('.'));
  }
  const vs = [];
  for (const c of cores)
    for (const p of ['', '-0', '-0.0', '-alpha', '-alpha.0', '-alpha.1', '-alpha.2', '-beta', '-rc.1', '-rc.2'])
      vs.push(c + p);
  // Prerelease bounds of the ranges themselves and the versions right after them: an overlap can be a single
  // prerelease such as 1.2.3-rev1 that the fixed tags above do not reach.
  for (const m of `${a} ${b}`.matchAll(/(\d+\.\d+\.\d+)-([0-9A-Za-z.-]+)/g))
    for (const v of [`${m[1]}-${m[2]}`, `${m[1]}-${m[2]}.0`])
      if (npm.valid(v) && !vs.includes(v))
        vs.push(v);
  return vs;
}
const FAR = '9007199254740991.0.0';
// The probe parses std::uint32_t components. Versions above them use the node-semver model on both sides.
const fits = (x) => { const p = npm.parse(x); return [p.major, p.minor, p.patch].every((c) => c <= 0xffffffff); };

// 3. min_version: the answer must be in the range, and no matched version of the universe may be lower.
// The answer rows are large. The block lets them be collected before the next section.
{
  const mins = probe(common.map((r) => 'N\t' + r));
  const minAnswers = common.map((r, i) => [false, true].map((include) => {
    const ours = mins[i][include ? 1 : 0];
    const mv = npm.minVersion(r, { includePrerelease: include });
    return { range: r, include, ours: ours === '-' ? null : ours, npm: mv ? mv.version : null };
  }));
  // min_version returns representable versions only, so a version that does not fit is not a witness.
  const minUniverse = common.map((r, i) =>
    [...new Set([...universe(r, ''), ...minAnswers[i].flatMap((d) => [d.ours, d.npm]).filter(Boolean)])].filter(fits));
  const minRows = probe(common.flatMap((r, i) => minUniverse[i].map((v) => `M\t${r}\t${v}`)));
  let minRow = 0;
  common.forEach((r, i) => {
    const rows = new Map(minUniverse[i].map((v) => [v, minRows[minRow++]]));
    for (const d of minAnswers[i]) {
      const expected = (v) => expectedMatch(r, v, d.include);
      const oursAt = (v) => (rows.has(v) ? rows.get(v)[d.include ? 1 : 0] === '1' : expected(v));
      const oursInRange = d.ours ? oursAt(d.ours) && expected(d.ours) : null;
      // A matched version below the answer, or any matched version when there is no answer.
      const witness = minUniverse[i].find((v) => (d.ours === null || npm.lt(v, d.ours)) && (oursAt(v) || expected(v))) || null;
      if (d.ours === d.npm && oursInRange !== false && witness === null)
        continue;
      const checks = [d.ours, d.npm].filter(Boolean).map((v) => ({ range: r, version: v, ours: oursAt(v) }));
      const oursAnswerNpm = d.ours ? npmTest(r, d.ours, d.include) : null;
      const npmAnswerOurs = d.npm ? checks[checks.length - 1].ours : null;
      let cause = null;
      if (oursInRange === false || witness !== null)
        cause = null;
      else if (d.ours && oursAnswerNpm && (!d.npm || npm.lt(d.ours, d.npm)))
        cause = d.npm ? 'node-semver minVersion is not minimal' : 'node-semver minVersion returns null for a satisfiable range';
      else
        cause = matchCauses(checks, d.include);
      record('min_version', cause, { ...d, oursInRange, oursAnswerNpm, npmAnswerOurs, witness });
    }
  });
}

// 4. intersects: the answer must be true exactly when the universe around the bounds of both ranges, plus one
// version far above them, has a common version.
// The fixed pairs are the targets of negative controls. node-semver is wrong for the second and the third one.
const iPairs = [['~1.2', '>=2.0.0'], ['<=0.0.0-0', '<1.0.0'], ['1.2.3-alpha', '^1.2.3-alpha']];
for (let i = 0; i < 3000; i++)
  iPairs.push([pick(common), pick(common)]);
// The answer rows are large. The block lets them be collected before the next section.
{
  const inter = probe(iPairs.map(([a, b]) => `I\t${a}\t${b}`));
  const interUniverse = iPairs.map(([a, b]) => [...universe(a, b), FAR]);
  const interRows = probe(iPairs.flatMap(([a, b], k) => interUniverse[k].filter(fits).flatMap((v) => [`M\t${a}\t${v}`, `M\t${b}\t${v}`])));
  let interRow = 0;
  iPairs.forEach(([a, b], i) => {
    // For each version: [ours in a, ours in b] per policy.
    const at = interUniverse[i].map((v) => {
      const rows = fits(v) ? [interRows[interRow++], interRows[interRow++]] : null;
      return { v, ours: [0, 1].map((p) => (rows ? [rows[0][p] === '1', rows[1][p] === '1'] : [expectedMatch(a, v, p === 1), expectedMatch(b, v, p === 1)])) };
    });
    for (const include of [false, true]) {
      const p = include ? 1 : 0;
      const ours = inter[i][p] === '1';
      const npmAnswer = npm.intersects(a, b, { includePrerelease: include });
      const shared = (inA, inB) => (at.find(({ v, ours: o }) => inA(v, o[p][0]) && inB(v, o[p][1])) || {}).v || null;
      const ourWitness = shared((v, o) => o, (v, o) => o);
      const expectedWitness = shared((v) => expectedMatch(a, v, include), (v) => expectedMatch(b, v, include));
      if (ours === npmAnswer && ours === Boolean(ourWitness) && ours === Boolean(expectedWitness))
        continue;
      const npmWitness = shared((v) => npmTest(a, v, include), (v) => npmTest(b, v, include));
      let cause = null;
      if (ours !== Boolean(ourWitness) || ours !== Boolean(expectedWitness))
        cause = null;
      else if (ours && npmWitness)
        cause = 'node-semver intersects is false although its matcher finds a common version';
      else if (!ours && !npmWitness)
        cause = 'node-semver intersects is true without a common version';
      else {
        const w = ours ? ourWitness : npmWitness;
        const [inA, inB] = at.find((m) => m.v === w).ours[p];
        cause = matchCauses([{ range: a, version: w, ours: inA }, { range: b, version: w, ours: inB }], include);
      }
      record('intersects', cause, { a, b, include, ours, npm: npmAnswer, ourWitness, expectedWitness, npmWitness });
    }
  });
}

// 5. gtr and ltr. node-semver outside() is a heuristic, so each answer is checked against all matched versions of a
// dense universe around the bounds and the version, plus one far above them, under both matchers.
const oPairs = [['^1', '1.2.3-beta'], ['<0.0.0-0', '0.0.0'], ['1.2.3 - 1.2.3', '2.0.0'], ['<1.0.0', '0.0.0-alpha']];
for (let i = 0; i < 3000; i++)
  oPairs.push([pick(common), pick(versions)]);
const outside = probe(oPairs.map(([r, v]) => `G\t${r}\t${v}`));
// Every answer is checked, not only the differences: node-semver can be wrong in the same way.
const outsideUniverse = oPairs.map(([r, v]) => [...universe(r, v), FAR]);
const outsideRows = probe(oPairs.flatMap(([r], k) => outsideUniverse[k].filter(fits).map((x) => `M\t${r}\t${x}`)));
let outsideRow = 0;
oPairs.forEach(([r, v], i) => {
  const matched = [[], []];
  for (const x of outsideUniverse[i]) {
    const row = fits(x) ? outsideRows[outsideRow++] : null;
    for (const p of [0, 1]) {
      const theirs = expectedMatch(r, x, p === 1);
      matched[p].push({ x, ours: row ? row[p] === '1' : theirs, theirs, raw: npmTest(r, x, p === 1) });
    }
  }
  for (const include of [false, true]) {
    const options = { includePrerelease: include };
    const npmAnswers = [npm.gtr(v, r, options), npm.ltr(v, r, options)];
    ['gtr', 'ltr'].forEach((fn, k) => {
      const ours = outside[i][k * 2 + (include ? 1 : 0)] === '1';
      const beyond = (x) => (fn === 'gtr' ? !npm.lt(x, v) : !npm.gt(x, v));
      const exact = (side) => {
        const xs = matched[include ? 1 : 0].filter((m) => m[side]).map((m) => m.x);
        return xs.length > 0 && !xs.some(beyond);
      };
      if (ours !== npmAnswers[k] || ours !== exact('ours') || ours !== exact('theirs'))
        classifyOutside({ fn, range: r, version: v, include, ours, npm: npmAnswers[k], exactOurs: exact('ours'), exactNpm: exact('theirs'),
          exactRaw: exact('raw'), npmMatched: matched[include ? 1 : 0].filter((m) => m.theirs).length,
          witness: (matched[include ? 1 : 0].find((m) => m.theirs !== m.raw) || {}).x });
    });
  }
});
function classifyOutside(d) {
  let cause = null;
  const unmatchedPrerelease = npm.prerelease(d.version) && !expectedMatch(d.range, d.version, d.include);
  if (d.ours !== d.exactOurs || d.ours !== d.exactNpm)
    cause = null;
  else if (d.npm === d.exactRaw && d.witness)
    // node-semver agrees with its own matcher, so the matchers differ at a version.
    cause = matchCause(d.range, d.witness, d.include, expectedMatch(d.range, d.witness, d.include));
  else if (d.npm && expectedMatch(d.range, d.version, d.include) && matchCause(d.range, d.version, d.include, true))
    cause = `node-semver ${d.fn} is true for a matched version that its matcher rejects: ${matchCause(d.range, d.version, d.include, true)}`;
  else if (d.npm && d.npmMatched === 0)
    cause = `node-semver ${d.fn} is true for a range that matches nothing`;
  else if (!d.npm && branchesOf(d.range).some((b) => !universe(b, d.version).some((x) => expectedMatch(b, x, d.include))))
    cause = `node-semver ${d.fn} is false because of a branch that matches nothing`;
  else if (d.npm && unmatchedPrerelease)
    cause = `node-semver ${d.fn} is true for an unmatched prerelease between matched versions`;
  else if (!d.npm && unmatchedPrerelease)
    cause = `node-semver ${d.fn} is false for an unmatched prerelease beyond every matched version`;
  else if (branchesOf(d.range).some((b) => hyphenOf(b) || comparatorsOf(b).length > 1))
    cause = `node-semver ${d.fn} is ${d.npm} because it compares with one bound of a branch with several bounds`;
  record('outside', cause, d);
}

// 6. subset, checked like gtr and ltr against the dense universe around the bounds of both ranges.
// The fixed pairs are the targets of negative controls.
const sPairs = [['>=1 <3', '>=1 <2 || >=2 <3'], ['^1', '~1.2.3'], ['1.2.3-0 1.x', '1.2.3']];
for (let i = 0; i < 3000; i++)
  sPairs.push([pick(common), pick(common)]);
const subsets = probe(sPairs.map(([a, b]) => `S\t${a}\t${b}`));
const subsetUniverse = sPairs.map(([a, b]) => [...universe(a, b), FAR]);
const subsetRows = probe(sPairs.flatMap(([a, b], k) => subsetUniverse[k].filter(fits).flatMap((x) => [`M\t${a}\t${x}`, `M\t${b}\t${x}`])));
let subsetRow = 0;
sPairs.forEach(([a, b], i) => {
  // For each version: [ours in a, ours in b] per policy.
  const at = subsetUniverse[i].map((x) => {
    const rows = fits(x) ? [subsetRows[subsetRow++], subsetRows[subsetRow++]] : null;
    return { x, ours: [0, 1].map((p) => (rows ? [rows[0][p] === '1', rows[1][p] === '1'] : [expectedMatch(a, x, p === 1), expectedMatch(b, x, p === 1)])) };
  });
  for (const include of [false, true]) {
    const p = include ? 1 : 0;
    const ours = subsets[i][p] === '1';
    const npmAnswer = npm.subset(a, b, { includePrerelease: include });
    const escape = (inA, inB) => (x) => inA(x) && !inB(x);
    const ourEscape = at.find(({ ours: o }) => o[p][0] && !o[p][1]);
    const exactOurs = !ourEscape;
    const exactModel = !at.some(({ x }) => escape((y) => expectedMatch(a, y, include), (y) => expectedMatch(b, y, include))(x));
    if (ours !== npmAnswer || ours !== exactOurs || ours !== exactModel)
      classifySubset({ sub: a, dom: b, include, ours, npm: npmAnswer, exactOurs, exactModel, at: at.map(({ x, ours: o }) => ({ x, inA: o[p][0], inB: o[p][1] })) });
  }
});
function classifySubset(d) {
  const { at, ...item } = d;
  const xs = at.map((m) => m.x);
  let cause = null;
  if (d.ours !== d.exactOurs || d.ours !== d.exactModel)
    cause = null;
  else if (d.npm === !xs.some((x) => npmTest(d.sub, x, d.include) && !npmTest(d.dom, x, d.include))) {
    // node-semver subset agrees with its own matcher, so the matchers differ at a version.
    const w = at.find((m) => (m.inA && !m.inB) !== (npmTest(d.sub, m.x, d.include) && !npmTest(d.dom, m.x, d.include)));
    cause = w ? matchCauses([{ range: d.sub, version: w.x, ours: w.inA }, { range: d.dom, version: w.x, ours: w.inB }], d.include) : null;
  } else if (d.ours && !at.some((m) => m.inA))
    cause = 'node-semver subset is false for a range that matches nothing';
  else if (d.ours && branchesOf(d.sub).some((s) => !branchesOf(d.dom).some((t) =>
    !xs.some((x) => expectedMatch(s, x, d.include) && !expectedMatch(t, x, d.include)))))
    cause = 'node-semver subset needs one branch of dom for each branch of sub';
  else if (d.ours && npm.subset(branchesOf(d.sub).filter((s) => xs.some((x) => expectedMatch(s, x, d.include))).join(' || '), d.dom, { includePrerelease: d.include }))
    cause = 'node-semver subset is false because of a branch of sub that matches nothing';
  else if (d.ours)
    cause = 'node-semver subset is false although its matcher finds no version of sub outside dom';
  else
    cause = 'node-semver subset is true although its matcher finds a version of sub outside dom';
  record('subset', cause, item);
}

const unused = [...mutations.keys()].filter((q) => !mutated.has(q));
if (unused.length > 0) {
  console.error('mutated queries were not sent: ' + JSON.stringify(unused));
  process.exit(2);
}

report.counts = {
  ranges: ranges.length, common: common.length, versions: versions.length,
  matching: pairs.length * 2 - includeOnly.size * versions.length, include_only: includeOnly.size, min_version: common.length * 2, intersects: iPairs.length * 2, outside: oPairs.length * 4, subset: sPairs.length * 2,
};
if (baselinePath !== null)
  report.baseline = { path: baselinePath, probe: probePath, identicalRows: baselineRows };
if (mutations.size > 0)
  report.mutated = [...mutated];
if (outPath)
  fs.writeFileSync(outPath, JSON.stringify(report, null, 2) + '\n');
console.log(`node-semver ${installed}, node ${process.version}, seed ${seed}`);
console.log(JSON.stringify({ counts: report.counts, causes: report.causes }, null, 2));
if (baselinePath !== null)
  console.log(`baseline: ${baselineRows} identical query rows`);
if (mutations.size > 0)
  console.log(`mutated: ${mutations.size} probe answers`);
let unknown = 0;
for (const [area, list] of Object.entries(report.unknown)) {
  unknown += list.length;
  if (list.length === 0)
    continue;
  console.log(`unexplained ${area}: ${list.length}`);
  for (const u of list.slice(0, 10))
    console.log('  ' + JSON.stringify(u));
}
process.exit(unknown === 0 ? 0 : 1);
