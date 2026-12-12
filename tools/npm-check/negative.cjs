// Negative controls: clean runs pass, malformed rows, wrong answers, and disabled explanations fail.
// Usage: node negative.cjs [--probe <path>]
'use strict';
const fs = require('fs');
const os = require('os');
const cp = require('child_process');
const path = require('path');

const args = process.argv.slice(2);
const i = args.indexOf('--probe');
const probe = i < 0 ? [] : ['--probe', path.resolve(args[i + 1])];

const controls = [
  { name: 'v= accepted like node-semver', area: 'acceptance', rows: { 'V\tv=1': '0' },
    found: (u) => u.range === 'v=1' && u.ours === 0 },
  { name: 'complete != range rejected', area: 'acceptance', rows: { 'V\t!=1.2.3-rc.1 !=2.0.0+b': '22' },
    found: (u) => u.range === '!=1.2.3-rc.1 !=2.0.0+b' },
  { name: 'wildcard absorbs a matching prerelease branch', area: 'matching', rows: { 'M\t~1.2.3-alpha || *\t1.2.3-beta': '0\t1' },
    found: (u) => u.range === '~1.2.3-alpha || *' && u.version === '1.2.3-beta' && !u.include },
  { name: 'valid range rejected as overflow', area: 'acceptance', rows: { 'V\t1.2.3': '34' },
    found: (u) => u.range === '1.2.3' },
  { name: 'representable shorthand rejected as overflow', area: 'acceptance', rows: { 'V\t~1.2': '34' },
    found: (u) => u.range === '~1.2' },
  { name: 'min_version missing for a satisfiable range', area: 'min_version', rows: { 'N\t~1.2': '1.2.0\t-' },
    found: (u) => u.range === '~1.2' && u.include && u.witness !== null },
  { name: 'tilde include, wrong upper bound', area: 'matching', rows: { 'M\t~1.2\t2.0.0': '0\t1' },
    found: (u) => u.range === '~1.2' && u.version === '2.0.0' && u.include },
  { name: 'caret include, prerelease below a complete lower bound', area: 'matching', rows: { 'M	^0.2.3	0.2.3-alpha': '0	1' },
    found: (u) => u.range === '^0.2.3' && u.version === '0.2.3-alpha' && u.include },
  { name: 'caret include, release rejected', area: 'matching', rows: { 'M\t^0.2.3\t0.2.4': '1\t0' },
    found: (u) => u.range === '^0.2.3' && u.version === '0.2.4' && u.include },
  { name: 'zero bound, wrong direction', area: 'matching', rows: { 'M\t>=0.0.0\t0.0.0-alpha': '1\t0' },
    found: (u) => u.range === '>=0.0.0' && u.version === '0.0.0-alpha' && !u.include },
  { name: '* branch, prerelease admitted', area: 'matching', rows: { 'M\t~1.2.3-alpha || *\t1.2.4-alpha': '1\t1' },
    found: (u) => u.range === '~1.2.3-alpha || *' && u.version === '1.2.4-alpha' && !u.include },
  { name: 'min_version outside its range', area: 'min_version', rows: { 'N\t^0.2.3': '0.2.3\t0.3.0' },
    found: (u) => u.range === '^0.2.3' && u.include },
  { name: 'intersects with a wrong witness', area: 'intersects', rows: { 'M\t~1.2\t2.0.0': '0\t1', 'I\t~1.2\t>=2.0.0': '0\t1' },
    found: (u) => u.a === '~1.2' && u.b === '>=2.0.0' && u.include },
  { name: 'gtr agrees with node-semver for an unmatched prerelease', area: 'outside', rows: { 'G\t^1\t1.2.3-beta': '1\t0\t1\t0' },
    found: (u) => u.range === '^1' && u.version === '1.2.3-beta' && !u.include && u.npm === u.ours },
  { name: 'ltr true for a range that matches nothing', area: 'outside', rows: { 'G\t<0.0.0-0\t0.0.0': '0\t0\t1\t0' },
    found: (u) => u.fn === 'ltr' && u.range === '<0.0.0-0' && !u.include },
  { name: 'subset agrees with node-semver across dom branches', area: 'subset', rows: { 'S\t>=1 <3\t>=1 <2 || >=2 <3': '0\t0' },
    found: (u) => u.sub === '>=1 <3' && u.npm === u.ours },
  { name: 'subset true for a wider range', area: 'subset', rows: { 'S\t^1\t~1.2.3': '1\t1' },
    found: (u) => u.sub === '^1' && u.dom === '~1.2.3' },
  { name: 'subset agrees with node-semver for a prerelease of sub', area: 'subset', rows: { 'S\t1.2.3-0 1.x\t1.2.3': '1\t0' },
    found: (u) => u.sub === '1.2.3-0 1.x' && !u.include && u.npm === u.ours },
  { name: 'min_version agrees with node-semver above a matched prerelease', area: 'min_version', rows: { 'N\t*': '0.0.0\t0.0.0' },
    found: (u) => u.range === '*' && u.include && u.npm === u.ours && u.witness === '0.0.0-0' },
  { name: 'min_version agrees with node-semver above a matched prerelease, default policy', area: 'min_version', rows: { 'N\t>0.0.0-0': '0.0.0\t0.0.0-0.0' },
    found: (u) => u.range === '>0.0.0-0' && !u.include && u.npm === u.ours && u.witness === '0.0.0-0.0' },
  { name: 'intersects agrees with node-semver without a common version', area: 'intersects', rows: { 'I\t<=0.0.0-0\t<1.0.0': '1\t1' },
    found: (u) => u.a === '<=0.0.0-0' && u.b === '<1.0.0' && !u.include && u.npm === u.ours && u.ourWitness === null },
  { name: 'intersects agrees with node-semver despite a common version', area: 'intersects', rows: { 'I\t1.2.3-alpha\t^1.2.3-alpha': '0\t1' },
    found: (u) => u.a === '1.2.3-alpha' && u.b === '^1.2.3-alpha' && !u.include && u.npm === u.ours && u.ourWitness === '1.2.3-alpha' },
  { name: '!= with a partial version accepted', area: 'acceptance', rows: { 'V\t!=1.2': '0' },
    found: (u) => u.range === '!=1.2' && u.ours === 0 },
  { name: '!= with a wildcard accepted after a complete !=', area: 'acceptance', rows: { 'V\t!=1.2.3 !=1.x': '0' },
    found: (u) => u.range === '!=1.2.3 !=1.x' && u.ours === 0 },
  { name: '^= rejected as overflow', area: 'acceptance', rows: { 'V\t^=1.2.3': '34' },
    found: (u) => u.range === '^=1.2.3' },
  { name: '^= range rejected without the = too', area: 'acceptance', rows: { 'V\t^1.2 >=1.2.3': '22' },
    found: (u) => u.range === '^=1.2 >=1.2.3' },
];

// Wrong answers of the version functions, most of them the answers of node-semver.
const versionControls = [
  { name: 'inc lowers a prerelease to a lower tag', query: ['inc', '1.2.3-beta', 'prerelease', 'alpha'], answer: '1.2.3-alpha.0' },
  { name: 'inc ignores a tag with major', query: ['inc', '1.2.3', 'major', 'alpha'], answer: '2.0.0' },
  { name: 'inc major bumps a prerelease of a major', query: ['inc', '1.0.0-rc.1', 'major', ''], answer: '2.0.0' },
  { name: 'inc starts a tag without .0', query: ['inc', '1.2.3', 'prepatch', 'rc'], answer: '1.2.4-rc' },
  { name: 'diff equal for numbers beyond 2^53', query: ['diff', '1.2.3-9007199254740993', '1.2.3-9007199254740992'], answer: 'none' },
  { name: 'diff premajor for a release of a prerelease', query: ['diff', '1.0.0-alpha', '1.0.0'], answer: 'prerelease' },
  { name: 'compare equal for numbers beyond 2^53', query: ['compare', '1.2.3-9007199254740993', '1.2.3-9007199254740992'], answer: '0' },
  { name: 'compare_with_build equal for a leading zero', query: ['compare_with_build', '1.2.3+1', '1.2.3+001'], answer: '0' },
  { name: 'clean drops build metadata', query: ['clean', 'v1.2.3+ci'], answer: '1.2.3' },
  { name: 'clean accepts v=', query: ['clean', 'v=1.2.3'], answer: '1.2.3' },
  { name: 'coerce searches by default', query: ['coerce', 'version 1.2'], answer: '1.2.0' },
  { name: 'coerce_search keeps the start of a suffix', query: ['coerce_search', 'pkg@1.2.3-rc.1 released'], answer: '1.2.3-rc.1' },
  { name: 'coerce_search rejects a leading zero', query: ['coerce_search', '01.07.02'], answer: 'null' },
];

const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'npm-check-negative-'));
function check(name, rows, script = 'check.cjs', more = []) {
  const out = path.join(dir, name + '.json');
  const extra = [];
  if (rows) {
    const file = path.join(dir, name + '-mutate.json');
    fs.writeFileSync(file, JSON.stringify(rows));
    extra.push('--mutate', file);
  }
  return new Promise((resolve) => {
    const child = cp.spawn(process.execPath, [path.join(__dirname, script), ...probe, '--out', out, ...extra, ...more], { stdio: ['ignore', 'ignore', 'pipe'] });
    let stderr = '';
    child.stderr.on('data', (d) => (stderr += d));
    child.on('close', (status) => resolve({ status, stderr, report: fs.existsSync(out) ? JSON.parse(fs.readFileSync(out, 'utf8')) : null }));
  });
}

(async () => {
  const clean = await check('clean', null);
  if (clean.status !== 0) {
    console.error(`the unmutated check failed with ${clean.status}: ${clean.stderr}`);
    process.exit(2);
  }
  const query = 'M\t1.2.3\t2.0.0';
  const malformed = await check('malformed-row', { [query]: 'ERROR' });
  if (malformed.status !== 1 || !malformed.stderr.includes(`invalid probe response for ${JSON.stringify(query)}`))
    throw new Error(`malformed matcher response was not diagnosed: ${malformed.stderr}`);

  // A few at a time: many parallel probes with large inputs can fail to spawn on Windows.
  const results = [];
  for (let k = 0; k < controls.length; k += 4)
    results.push(...await Promise.all(controls.slice(k, k + 4).map((c, j) => check('control' + (k + j), c.rows))));
  let failed = 0;
  controls.forEach((c, k) => {
    const r = results[k];
    const caught = r.status === 1 && r.report && r.report.unknown[c.area].some(c.found);
    if (!caught) {
      ++failed;
      console.log(`NOT CAUGHT: ${c.name} (exit ${r.status}) ${r.stderr}`);
    } else {
      console.log(`caught: ${c.name}`);
    }
  });

  const versions = await check('versions', null, 'versions.cjs');
  if (versions.status !== 0) {
    console.error(`the unmutated version check failed with ${versions.status}: ${versions.stderr}`);
    process.exit(2);
  }
  // One run for all wrong answers: each must be reported as a difference from the documented model.
  const rows = Object.fromEntries(versionControls.map((c) => [JSON.stringify(c.query), c.answer]));
  const wrong = await check('versions-mutated', rows, 'versions.cjs');
  for (const c of versionControls) {
    const caught = wrong.status === 1 && wrong.report &&
      wrong.report.unknown.model.some((u) => JSON.stringify([u.fn, ...u.args]) === JSON.stringify(c.query) && u.ours === c.answer);
    if (!caught) {
      ++failed;
      console.log(`NOT CAUGHT: ${c.name} (exit ${wrong.status}) ${wrong.stderr}`);
    } else {
      console.log(`caught: ${c.name}`);
    }
  }
  // One run disables one cause of every function: its differences must be left unexplained.
  const lists = Object.entries(versions.report.causes).map(([fn, list]) => Object.entries(list).map(([cause, entry]) => ({ fn, cause, count: entry.count })));
  const rounds = [];
  for (let k = 0; lists.some((list) => k < list.length); ++k)
    rounds.push(lists.filter((list) => k < list.length).map((list) => list[k]));
  const disabled = await Promise.all(rounds.map((round, k) => check('without' + k, null, 'versions.cjs', ['--without', round.map((c) => `${c.fn}:${c.cause}`).join(',')])));
  rounds.forEach((round, k) => {
    const r = disabled[k];
    const sound = r.status === 1 && r.report && r.report.unknown.model.length === 0 && r.report.unknown.node_semver.every((u) => round.some((c) => c.fn === u.fn));
    for (const c of round) {
      const left = r.report ? r.report.unknown.node_semver.filter((u) => u.fn === c.fn).length : 0;
      if (!sound || left === 0 || left > c.count) {
        ++failed;
        console.log(`NOT CAUGHT: ${c.fn} without ${c.cause} (exit ${r.status}, ${left} of ${c.count} differences left) ${r.stderr}`);
      } else {
        console.log(`caught: ${c.fn} without ${c.cause}, ${left} of ${c.count} differences left unexplained`);
      }
    }
  });
  fs.rmSync(dir, { recursive: true, force: true });
  process.exit(failed === 0 ? 0 : 1);
})();
