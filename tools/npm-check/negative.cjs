// Negative controls for check.cjs. Each control replaces probe answers with wrong ones that a documented
// difference would not explain, and check.cjs must report them as unexplained in the expected area.
// The unmutated run must pass first, otherwise the controls prove nothing.
//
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
];

const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'npm-check-negative-'));
function check(name, rows) {
  const out = path.join(dir, name + '.json');
  const extra = [];
  if (rows) {
    const file = path.join(dir, name + '-mutate.json');
    fs.writeFileSync(file, JSON.stringify(rows));
    extra.push('--mutate', file);
  }
  return new Promise((resolve) => {
    const child = cp.spawn(process.execPath, [path.join(__dirname, 'check.cjs'), ...probe, '--out', out, ...extra], { stdio: ['ignore', 'ignore', 'pipe'] });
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
  const results = await Promise.all(controls.map((c, k) => check('control' + k, c.rows)));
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
  fs.rmSync(dir, { recursive: true, force: true });
  process.exit(failed === 0 ? 0 : 1);
})();
