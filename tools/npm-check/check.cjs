// Differential check of include/semver.hpp against the pinned node-semver package.
// Compares range acceptance, matching for both prerelease policies, min_version, and intersects.
// Unexplained differences fail the check. See README.md and doc/reference.md for the supported differences.
//
// Usage: node check.cjs [--probe <path>] [--baseline <path>] [--out <file>] [--seed <n>] [--mutate <file>]
// --mutate replaces probe answers ({"<query>": "<answer>"}), for the negative controls in negative.cjs.
'use strict';
const fs = require('fs');
const cp = require('child_process');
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

function runProbe(executable, lines) {
  const run = cp.spawnSync(executable, { input: lines.join('\n') + '\n', encoding: 'utf8', maxBuffer: 1024 * 1024 * 1024 });
  if (run.error || run.status !== 0)
    throw new Error(`probe ${executable} failed (seed ${seed}): ${run.error || run.status} ${run.stderr || ''}`);
  const out = run.stdout.split(/\r?\n/);
  out.pop();
  if (out.length !== lines.length)
    throw new Error(`probe ${executable} returned ${out.length} rows for ${lines.length} queries (seed ${seed})`);
  return out;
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
  'vv1', 'v*', 'vx', 'v1.x', '~v1.2', '^v1', '!=v1.2.3', '>= v1', 'v 1', '1.2.3-a+b', '^1.2.3+b', '1.2.3+b - 2+c', '1.x+b', '*+b', '1.2.3+', '1.2.3+b..c', '1.2.3+b_c',
  '1.2.3+b+c', '1.2.3 +b', '+b', 'v=1', '=v=1', '1.2.3-rev1+b', '1.2.3-v2+b', '~v1.2.3-rc.v1+meta',
  '1.2.3 - 2.3.4', '1.2 - 2', '* - 1.2.3', '1.2.3-2.3.4', '=1.2.3 - 2', '=1 - 2', '1 - =2', '1.2.3-alpha - 2', '1 - 2.0.0-rc.1', '0 - 0.0.0-beta',
  '0.0.0 - 1', '1.x - 2.x.x', '1.2.3 - *', '* - *', '2 - 1', '1 - 2 || 3', '>=1 1 - 2', '1 - 2 <3', '1 -2', '1- 2', '1 - 2 - 3', 'v1 - v2',
  '1.2.3+b - 2', '1.2.3 - 4294967295.0.0', '4294967295 - 5', '1.2.3  -   2.3.4', '~>1.2', '~=1.2', '==1.2.3', '>=1.2, <2', '>= 1.2.3', '> =1.2.3',
  '>=1.2.3<2', '1.2.3 ||', '|| 1.2.3', '1.2.3 || || 2.0.0', '1.2.3 | 2.0.0', '!=1.2.3', '!=1.2', '^ 1.2', '~ 1.2', '01.2.3',
  '1.2.3-01', '1.2.3-', '1.2.3-alpha..1', '1.2.3-al_pha', '  1.2.3  ', '>=1.2.3  <2.0.0', '1.2.3||2.0.0', '>1.2.3-alpha.0',
  '^0.0.0-0', '~0.0.0-0', '<0.0.0', '<0.0.0-0', '>*', '<*', '>=*', '=*', '^*', '~*', '>x', '~1.x.3', '^*.1', '1.x.x-alpha', '>=1.x.x', '^x.x','<=1.x', '>1.2', '<=1.2', '=1.2',
  '>=1.2.3 <2.0.0 || >=3.0.0', '~1.2.3-alpha || *', '4294967295.0.0', '^4294967295.0.0', '4294967296.0.0', '9007199254740991.0.0', '1.2.3.4', '1.2.3-alpha+build',
];
const versions = [];
for (const core of ['0.0.0', '0.0.1', '0.0.2', '0.1.0', '0.1.1', '0.2.3', '0.2.4', '0.3.0', '1.0.0', '1.1.9', '1.2.0', '1.2.3', '1.2.4', '1.3.0', '2.0.0', '2.0.1', '3.0.0']) {
  for (const pre of ['', '-0', '-alpha', '-alpha.0', '-alpha.1', '-beta', '-rc.1'])
    versions.push(core + pre);
}
versions.push('1.2.3+build.5', '1.2.3-alpha+build');

const npmValid = (r) => npm.validRange(r) !== null && npm.validRange(r, { includePrerelease: true }) !== null;
const npmTest = (r, v, include) => new npm.Range(r, { includePrerelease: include }).test(v);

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
const ranges = [...new Set([...singles, ...edge, ...generated])];

// Known causes are documented in README.md and doc/reference.md.
const OUT_OF_RANGE = 34;
function acceptanceCause(r, ourEc, npmAccepts) {
  if (!npmAccepts)
    return /(^|\s)!=/.test(r) ? '!= is an extension of this library' : null;
  if (ourEc === OUT_OF_RANGE) {
    // Include shorthand-generated bounds, not just the components written in the input.
    const overflow = new npm.Range(r).set.some((branch) => branch.some(({ semver: v }) =>
      [v.major, v.minor, v.patch].some((component) => component > 0xffffffff)));
    return overflow ? 'bound does not fit the component type' : null;
  }
  if (r.trim() === '' || r.split('||').some((b) => b.trim() === ''))
    return 'empty input or empty || branch';
  if (/(^|[\s=<>~^|])v(v|[*xX])/.test(r))
    return 'v before a wildcard or a second v';
  if (/(^|\|\|)\s*=\S*\s+-\s|\s-\s+=/.test(r))
    return '= on a hyphen range end';
  if (/~[>=]/.test(r))
    return '~> and ~=';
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
const hyphenOf = (b) => /^\s*(\S+)\s+-\s+(\S+)\s*$/.exec(b);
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
// Include policy: caret with major 0 starts at -0, partial tilde keeps its release lower bound.
function includeBounds(c) {
  // A v prefix and build metadata do not change the bounds.
  c = c.replace(/^([<>=~^]*)v(?=\d)/, '$1').replace(/\+[0-9A-Za-z.-]*$/, '');
  if (/^\^0\.\d+\.\d+$/.test(c))
    return c + '-0';
  // A wildcard component counts as omitted: ~1.2.x is ~1.2.
  const t = /^~(\d+)(?:\.(\d+))?$/.exec(c.replace(/(\.[*xX])+$/, ''));
  if (!t)
    return c;
  const major = BigInt(t[1]);
  return t[2] === undefined ? `>=${major}.0.0 <${major + 1n}.0.0-0` : `>=${major}.${t[2]}.0 <${major}.${BigInt(t[2]) + 1n}.0-0`;
}
// Expected answer of this library: node-semver per || branch (node-semver lets a * branch absorb the others),
// adjusted by the documented bound differences. A difference is explained only if this library gives that answer.
function expectedMatch(r, v, include) {
  return branchesOf(r).some((b) => include
    ? npmTest(comparatorsOf(b).map(includeBounds).join(' '), v, true)
    : npmTest(b, v, false) && !(keepsZeroBound(b) && isZeroPrerelease(v)));
}
function matchCause(r, v, include, ours) {
  const bs = branchesOf(r);
  const perBranch = bs.some((b) => npmTest(b, v, include));
  const model = expectedMatch(r, v, include);
  if (ours !== model || ours === npmTest(r, v, include))
    return null;
  if (model !== perBranch)
    return include ? 'caret and tilde include lower bounds' : 'node-semver drops a 0.0.0 lower bound';
  return 'a * branch absorbs other branches in node-semver';
}
// All differences at the given versions must be explained, and there must be at least one.
function matchCauses(checks, include) {
  const causes = checks.filter((c) => c.ours !== npmTest(c.range, c.version, include)).map((c) => matchCause(c.range, c.version, include, c.ours));
  return causes.length > 0 && causes.every(Boolean) ? causes[0] : null;
}

const report = { node_semver: installed, node: process.version, seed, counts: {}, causes: { acceptance: {}, matching: {}, min_version: {}, intersects: {} }, unknown: { acceptance: [], matching: [], min_version: [], intersects: [] } };
const record = (area, cause, item) => {
  if (cause)
    report.causes[area][cause] = (report.causes[area][cause] || 0) + 1;
  else
    report.unknown[area].push(item);
};

// 1. Acceptance.
const accept = probe(ranges.map((r) => 'V\t' + r));
const common = [];
ranges.forEach((r, i) => {
  const ec = Number(accept[i][0]);
  const theirs = npmValid(r);
  if ((ec === 0) === theirs) {
    if (theirs)
      common.push(r);
    return;
  }
  record('acceptance', acceptanceCause(r, ec, theirs), { range: r, ours: ec, npm: npm.validRange(r) });
});

// 2. Matching.
const pairs = common.flatMap((r) => versions.map((v) => [r, v]));
const match = probe(pairs.map(([r, v]) => `M\t${r}\t${v}`));
pairs.forEach(([r, v], i) => {
  for (const include of [false, true]) {
    const ours = match[i][include ? 1 : 0] === '1';
    if (ours !== npmTest(r, v, include))
      record('matching', matchCause(r, v, include, ours), { range: r, version: v, include, ours });
  }
});

// 3. min_version: each answer is checked with the other side's matcher.
const mins = probe(common.map((r) => 'N\t' + r));
const minDiffs = [];
common.forEach((r, i) => {
  for (const include of [false, true]) {
    const ours = mins[i][include ? 1 : 0] === '-' ? null : mins[i][include ? 1 : 0];
    const mv = npm.minVersion(r, { includePrerelease: include });
    const theirs = mv ? mv.version : null;
    if (ours !== theirs)
      minDiffs.push({ range: r, include, ours, npm: theirs });
  }
});
// Both answers are also checked with this library's matcher.
const minRows = probe(minDiffs.flatMap((d) => [d.ours, d.npm].filter(Boolean).map((v) => `M	${d.range}	${v}`)));
let minRow = 0;
for (const d of minDiffs) {
  const p = d.include ? 1 : 0;
  const checks = [d.ours, d.npm].filter(Boolean).map((v) => ({ range: d.range, version: v, ours: minRows[minRow++][p] === '1' }));
  const oursInRange = d.ours ? checks[0].ours : null;
  const oursAnswerNpm = d.ours ? npmTest(d.range, d.ours, d.include) : null;
  const npmAnswerOurs = d.npm ? checks[checks.length - 1].ours : null;
  // A matching witness disproves nullopt even when npm's minimum is outside our range.
  const witness = d.ours === null
    ? universe(d.range, '').find((v) => expectedMatch(d.range, v, d.include)) || null
    : null;
  let cause = null;
  if (oursInRange === false || witness !== null)
    cause = null;
  else if (d.ours && oursAnswerNpm && (!d.npm || npm.lt(d.ours, d.npm)))
    cause = d.npm ? 'node-semver minVersion is not minimal' : 'node-semver minVersion returns null for a satisfiable range';
  else
    cause = matchCauses(checks, d.include);
  record('min_version', cause, { ...d, oursAnswerNpm, npmAnswerOurs, witness });
}

// 4. intersects, with brute-force witnesses from a dense universe around every bound of both ranges.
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
// The fixed pair is the target of a negative control.
const iPairs = [['~1.2', '>=2.0.0']];
for (let i = 0; i < 3000; i++)
  iPairs.push([pick(common), pick(common)]);
const inter = probe(iPairs.map(([a, b]) => `I\t${a}\t${b}`));
const interDiffs = [];
iPairs.forEach(([a, b], i) => {
  for (const include of [false, true]) {
    const ours = inter[i][include ? 1 : 0] === '1';
    if (ours !== npm.intersects(a, b, { includePrerelease: include }))
      interDiffs.push({ a, b, include, ours });
  }
});
const witnessQueries = interDiffs.map((d) => universe(d.a, d.b));
const witnessRows = probe(interDiffs.flatMap((d, k) => witnessQueries[k].flatMap((v) => [`M\t${d.a}\t${v}`, `M\t${d.b}\t${v}`])));
let witnessRow = 0;
interDiffs.forEach((d, k) => {
  const p = d.include ? 1 : 0;
  let ourWitness = null;
  const oursAt = new Map();
  for (const v of witnessQueries[k]) {
    const [inA, inB] = [witnessRows[witnessRow][p] === '1', witnessRows[witnessRow + 1][p] === '1'];
    oursAt.set(v, [inA, inB]);
    if (!ourWitness && inA && inB)
      ourWitness = v;
    witnessRow += 2;
  }
  const npmWitness = witnessQueries[k].find((v) => npmTest(d.a, v, d.include) && npmTest(d.b, v, d.include)) || null;
  let cause = null;
  if (d.ours !== Boolean(ourWitness))
    cause = null;
  else if (d.ours && npmWitness)
    cause = 'node-semver intersects is false although its matcher finds a common version';
  else if (!d.ours && !npmWitness)
    cause = 'node-semver intersects is true without a common version';
  else {
    const w = d.ours ? ourWitness : npmWitness;
    const [inA, inB] = oursAt.get(w);
    cause = matchCauses([{ range: d.a, version: w, ours: inA }, { range: d.b, version: w, ours: inB }], d.include);
  }
  record('intersects', cause, { ...d, ourWitness, npmWitness });
});

const unused = [...mutations.keys()].filter((q) => !mutated.has(q));
if (unused.length > 0) {
  console.error('mutated queries were not sent: ' + JSON.stringify(unused));
  process.exit(2);
}

report.counts = {
  ranges: ranges.length, common: common.length, versions: versions.length,
  matching: pairs.length * 2, min_version: common.length * 2, intersects: iPairs.length * 2,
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
