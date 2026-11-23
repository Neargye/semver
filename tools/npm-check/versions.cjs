// Differential check of the version functions of include/semver.hpp against the pinned node-semver package:
// compare, diff, compare_with_build, inc, clean, and coerce in both modes.
// Every answer must equal a model of the documented behavior, written here with exact integers. Every difference
// between that model and node-semver must have a cause from doc/reference.md. Anything else fails the check, and so
// does a cause that explains nothing.
//
// Usage: node versions.cjs [--probe <path>] [--out <file>] [--mutate <file>] [--without <function>:<cause>,...]
// --mutate replaces probe answers ({"<query>": "<answer>"}, the query is the JSON array of function and arguments),
// --without disables the listed causes. Both serve the negative controls in negative.cjs.
'use strict';
const fs = require('fs');
const cp = require('child_process');
const os = require('os');
const path = require('path');
const npm = require('semver');
const { safeRe: npmRe, t: npmToken } = require('semver/internal/re');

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
const outPath = option('--out', null);
const mutateOption = option('--mutate', null);
const mutations = mutateOption === null ? new Map() : new Map(Object.entries(JSON.parse(fs.readFileSync(mutateOption, 'utf8'))));
const without = option('--without', null);

const pinned = require('./package.json').dependencies.semver;
const installed = require('semver/package.json').version;
if (installed !== pinned) {
  console.error(`node-semver ${installed} is installed, but ${pinned} is pinned; run "npm ci"`);
  process.exit(2);
}

// Model of the documented behavior with std::uint64_t components.
const U64 = (1n << 64n) - 1n;
const SAFE = BigInt(Number.MAX_SAFE_INTEGER);
const MAX_INPUT = 512;
const NPM_MAX_INPUT = 256;
const IDENTIFIER = '(?:0|[1-9]\\d*|\\d*[a-zA-Z-][0-9a-zA-Z-]*)';
const PRERELEASE = new RegExp(`^${IDENTIFIER}(?:\\.${IDENTIFIER})*$`);
const BUILD = /^[0-9a-zA-Z-]+(?:\.[0-9a-zA-Z-]+)*$/;
// The semver.org regular expression.
const VERSION = /^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)(?:-((?:0|[1-9]\d*|\d*[a-zA-Z-][0-9a-zA-Z-]*)(?:\.(?:0|[1-9]\d*|\d*[a-zA-Z-][0-9a-zA-Z-]*))*))?(?:\+([0-9a-zA-Z-]+(?:\.[0-9a-zA-Z-]+)*))?$/;
const SPACE = ' \t\n\r\v\f';
const NUMERIC = /^\d+$/;

const bytes = (s) => Buffer.byteLength(s, 'utf8');
const trimStart = (s) => { let i = 0; while (i < s.length && SPACE.includes(s[i])) ++i; return s.slice(i); };
const trimEnd = (s) => { let n = s.length; while (n > 0 && SPACE.includes(s[n - 1])) --n; return s.slice(0, n); };

function parse(s) {
  if (bytes(s) > MAX_INPUT)
    return null;
  const m = VERSION.exec(s);
  if (!m)
    return null;
  const core = [BigInt(m[1]), BigInt(m[2]), BigInt(m[3])];
  if (core.some((c) => c > U64))
    return null;
  return { core, pre: m[4] === undefined ? [] : m[4].split('.'), build: m[5] === undefined ? [] : m[5].split('.') };
}
const format = (v) => v.core.join('.') + (v.pre.length ? '-' + v.pre.join('.') : '') + (v.build.length ? '+' + v.build.join('.') : '');
const order = (a, b) => (a < b ? -1 : a > b ? 1 : 0);

function compareIdentifiers(a, b) {
  const an = NUMERIC.test(a);
  const bn = NUMERIC.test(b);
  if (an !== bn)
    return an ? -1 : 1;
  return an ? order(BigInt(a), BigInt(b)) : order(a, b);
}

function compare(a, b) {
  for (let i = 0; i < 3; ++i) {
    if (a.core[i] !== b.core[i])
      return order(a.core[i], b.core[i]);
  }
  if (a.pre.length === 0 || b.pre.length === 0)
    return order(b.pre.length === 0 ? 0 : 1, a.pre.length === 0 ? 0 : 1);
  for (let i = 0; i < Math.min(a.pre.length, b.pre.length); ++i) {
    const c = compareIdentifiers(a.pre[i], b.pre[i]);
    if (c !== 0)
      return c;
  }
  return order(a.pre.length, b.pre.length);
}

// Build identifiers compare like prerelease identifiers, numbers by value. Text breaks the remaining ties.
function compareWithBuild(a, b) {
  const c = compare(a, b);
  if (c !== 0)
    return c;
  for (let i = 0; i < Math.min(a.build.length, b.build.length); ++i) {
    const d = compareIdentifiers(a.build[i], b.build[i]);
    if (d !== 0)
      return d;
  }
  if (a.build.length !== b.build.length)
    return order(a.build.length, b.build.length);
  return order(a.build.join('.'), b.build.join('.'));
}

const CHANGES = ['none', 'major', 'minor', 'patch', 'premajor', 'preminor', 'prepatch', 'prerelease'];
const PLAIN = ['major', 'minor', 'patch'];

// node-semver diff with exact comparison.
function diff(a, b) {
  const c = compare(a, b);
  if (c === 0)
    return 'none';
  const [high, low] = c > 0 ? [a, b] : [b, a];
  if (low.pre.length > 0 && high.pre.length === 0) {
    if (low.core[1] === 0n && low.core[2] === 0n)
      return 'major';
    if (low.core.every((x, i) => x === high.core[i]))
      return low.core[1] !== 0n && low.core[2] === 0n ? 'minor' : 'patch';
  }
  const prefix = high.pre.length > 0 ? 'pre' : '';
  for (let i = 0; i < 3; ++i) {
    if (a.core[i] !== b.core[i])
      return prefix + PLAIN[i];
  }
  return 'prerelease';
}

// The last numeric identifier plus one, or .0 appended when there is none.
function incrementPrerelease(ids) {
  const out = ids.slice();
  for (let i = out.length - 1; i >= 0; --i) {
    if (NUMERIC.test(out[i])) {
      out[i] = String(BigInt(out[i]) + 1n);
      return out;
    }
  }
  out.push('0');
  return out;
}

function inc(v, change, tag) {
  if (!CHANGES.includes(change) || change === 'none')
    return null;
  if (tag !== '' && (PLAIN.includes(change) || !PRERELEASE.test(tag)))
    return null;

  let [major, minor, patch] = v.core;
  const prerelease = v.pre.length > 0;
  const release = () => ({ core: [major, minor, patch], pre: [], build: [] });
  // A prerelease whose lower components are zero is released, as in node-semver.
  if (prerelease && (change === 'patch' || (change === 'minor' && patch === 0n) || (change === 'major' && minor === 0n && patch === 0n)))
    return release();

  if (change === 'major' || change === 'premajor') {
    if (major === U64)
      return null;
    [major, minor, patch] = [major + 1n, 0n, 0n];
  } else if (change === 'minor' || change === 'preminor') {
    if (minor === U64)
      return null;
    [minor, patch] = [minor + 1n, 0n];
  } else if (change !== 'prerelease' || !prerelease) {
    if (patch === U64)
      return null;
    patch += 1n;
  }
  if (PLAIN.includes(change))
    return release();

  let ids = change === 'prerelease' && prerelease ? incrementPrerelease(v.pre) : ['0'];
  if (tag !== '') {
    const tagIds = tag.split('.');
    const continues = ids.length > tagIds.length && tagIds.every((id, i) => ids[i] === id) && NUMERIC.test(ids[tagIds.length]);
    if (!continues)
      ids = [...tagIds, '0'];
  }
  const next = { core: [major, minor, patch], pre: ids, build: [] };
  // The result is always greater than the input.
  return compare(v, next) < 0 ? next : null;
}

function stripPrefixes(s) {
  s = trimStart(s);
  if (s.startsWith('='))
    s = trimStart(s.slice(1));
  if (s.startsWith('v') || s.startsWith('V'))
    s = trimStart(s.slice(1));
  return s;
}

function clean(s) {
  if (bytes(s) > MAX_INPUT)
    return null;
  return parse(trimEnd(stripPrefixes(s)));
}

// MAJOR[.MINOR[.PATCH]] with leading zeros at the start of s. A suffix is kept only if it is valid to the end.
function coerceAt(s, search) {
  let p = 0;
  let overflow = false;
  const component = () => {
    const m = /^\d+/.exec(s.slice(p));
    if (!m)
      return null;
    const n = BigInt(m[0]);
    if (n > U64) {
      overflow = true;
      return null;
    }
    p += m[0].length;
    return n;
  };

  const core = [component(), 0n, 0n];
  if (core[0] === null)
    return null;
  for (let i = 1; i < 3 && s[p] === '.'; ++i) {
    const saved = p++;
    const n = component();
    if (n === null) {
      if (!search && overflow)
        return null;
      p = saved;
      break;
    }
    core[i] = n;
  }

  const result = { core, pre: [], build: [] };
  if (s[p] !== '-' && s[p] !== '+')
    return result;
  let pre = [];
  let build = [];
  if (s[p] === '-') {
    const plus = s.indexOf('+', p);
    const text = s.slice(p + 1, plus < 0 ? s.length : plus);
    if (!PRERELEASE.test(text))
      return result;
    pre = text.split('.');
    p = plus < 0 ? s.length : plus;
  }
  if (s[p] === '+') {
    const text = s.slice(p + 1);
    if (!BUILD.test(text))
      return result;
    build = text.split('.');
  }
  return { core, pre, build };
}

function coerce(s) {
  if (bytes(s) > MAX_INPUT)
    return null;
  s = stripPrefixes(s);
  return /^\d/.test(s) ? coerceAt(s, false) : null;
}

function coerceSearch(s) {
  if (bytes(s) > MAX_INPUT)
    return null;
  for (let i = 0; i < s.length; ++i) {
    if (!/\d/.test(s[i]) || (i > 0 && /\d/.test(s[i - 1])))
      continue;
    const v = coerceAt(s.slice(i), true);
    if (v)
      return v;
  }
  return null;
}

const text = (v) => (v === null ? 'null' : format(v));
const models = {
  compare: ([a, b]) => String(compare(parse(a), parse(b))),
  diff: ([a, b]) => diff(parse(a), parse(b)),
  compare_with_build: ([a, b]) => String(compareWithBuild(parse(a), parse(b))),
  inc: ([v, change, tag]) => text(inc(parse(v), change, tag)),
  clean: ([s]) => text(clean(s)),
  coerce: ([s]) => text(coerce(s)),
  coerce_search: ([s]) => text(coerceSearch(s)),
};

// node-semver answers in the same notation, or undefined where node-semver cannot read the arguments.
const npmTry = (f) => {
  try {
    const r = f();
    return r === null || r === undefined ? 'null' : String(r);
  } catch {
    return 'null';
  }
};
const npmReads = (v) => npmTry(() => npm.parse(v)) !== 'null';
const npmCoerce = (s) => npmTry(() => { const r = npm.coerce(s, { includePrerelease: true }); return r === null ? null : r.version; });
const npmAnswers = {
  compare: ([a, b]) => (npmReads(a) && npmReads(b) ? String(npm.compare(a, b)) : undefined),
  diff: ([a, b]) => (npmReads(a) && npmReads(b) ? npm.diff(a, b) || 'none' : undefined),
  compare_with_build: ([a, b]) => (npmReads(a) && npmReads(b) ? String(npm.compareBuild(a, b)) : undefined),
  inc: ([v, change, tag]) => (npmReads(v) ? npmTry(() => npm.inc(v, change, tag === '' ? undefined : tag)) : undefined),
  clean: ([s]) => npmTry(() => npm.clean(s)),
  coerce: ([s]) => npmCoerce(s),
  coerce_search: ([s]) => npmCoerce(s),
};

// Documented causes of a difference between the model and node-semver, see "Differences from node-semver" in
// doc/reference.md. The first cause that holds explains the row. Each takes the arguments, the model answer, and the
// node-semver answer.
const large = (ids) => ids.some((id) => NUMERIC.test(id) && BigInt(id) >= SAFE);
const prefixOf = (s) => /^[=vV \t\n\r\v\f]*/.exec(trimStart(s))[0];
// The numbers of the first place where node-semver coerce reads a version.
const npmCoerceNumbers = (s) => { const m = s.match(npmRe[npmToken.COERCEFULL]); return m ? [m[2], m[3], m[4]].filter((x) => x !== undefined) : []; };
const buildKept = (a, model, theirs) => theirs !== 'null' && model.includes('+') && model.split('+')[0] === theirs;
const coerceCauses = [
  // Input is limited to 512 bytes. node-semver limits the version that it reads to 256 characters.
  ['length', ([s]) => bytes(s) > NPM_MAX_INPUT],
  // The suffix is kept, and so is the build metadata that node-semver drops from its text.
  ['build_kept', buildKept],
  // Leading zeros are accepted. node-semver gives null when its first match has one.
  ['leading_zero', ([s], model, theirs) => theirs === 'null' && npmCoerceNumbers(s).some((n) => /^0\d/.test(n))],
  // node-semver skips a number longer than 16 digits and rejects a component above 2^53 - 1.
  ['long_number', ([s]) => /\d{17}/.test(s) || npmCoerceNumbers(s).some((n) => BigInt(n) > SAFE)],
  // node-semver keeps the valid start of a suffix. This library keeps a suffix only when it is valid to the end.
  ['partial_suffix', (a, model, theirs) => theirs !== 'null' && theirs.includes('-') && model === theirs.split('-')[0]],
];
const causes = {
  // Numeric identifiers from 2^53 - 1 up compare exactly.
  compare: [['exact_number', (a) => a.some((v) => large(parse(v).pre))]],
  diff: [['exact_number', (a) => a.some((v) => large(parse(v).pre))]],
  compare_with_build: [
    ['exact_number', (a) => a.some((v) => large(parse(v).pre) || large(parse(v).build))],
    // Numeric build identifiers compare by value, then as text. node-semver stops at the first pair equal by value.
    ['build_leading_zero', (a) => a.some((v) => parse(v).build.some((id) => /^0\d+$/.test(id)))],
  ],
  inc: [
    // A tag with major, minor, or patch gives no result. node-semver ignores the tag.
    ['tag_with_plain_change', ([, change, tag], model) => tag !== '' && PLAIN.includes(change) && model === 'null'],
    // The result is never lower than or equal to the input. node-semver lowers a prerelease to a tag that sorts below it.
    ['not_greater', ([v, change, tag], model, theirs) =>
      change === 'prerelease' && tag !== '' && model === 'null' && theirs !== 'null' && compare(parse(theirs), parse(v)) <= 0],
    // node-semver treats numeric identifiers from 2^53 - 1 up as text.
    ['exact_number', ([v, change]) => change === 'prerelease' && large(parse(v).pre)],
    // node-semver keeps an identifier that JavaScript reads as a number, such as 0x1 or 1e3, after the tag.
    ['javascript_number', ([v, change, tag]) => change === 'prerelease' && tag !== '' && parse(v).pre.some((id) => !NUMERIC.test(id) && !isNaN(id))],
  ],
  clean: [
    // node-semver limits a version to 256 characters.
    ['length', ([s]) => bytes(s) > NPM_MAX_INPUT],
    // Only ASCII whitespace is trimmed. node-semver also trims Unicode spaces.
    ['unicode_space', ([s]) => s.trim() !== trimEnd(trimStart(s))],
    // node-semver rejects components above 2^53 - 1.
    ['large_number', (a, model, theirs) => theirs === 'null' && model !== 'null' && parse(model).core.some((c) => c > SAFE)],
    ['build_kept', buildKept],
    // One optional = and one optional v or V, whitespace allowed around each. node-semver removes any run of = and v.
    ['prefix', ([s], model, theirs) => (model === 'null') !== (theirs === 'null') && !['', 'v', '=', '=v'].includes(prefixOf(s))],
  ],
  // The default mode reads from the start of the text. node-semver searches for the first number.
  coerce: [['no_search', ([s], model) => model === 'null' && !/^\d/.test(stripPrefixes(s))], ...coerceCauses],
  coerce_search: coerceCauses,
};
for (const item of without === null ? [] : without.split(',')) {
  const [fn, name] = item.split(':');
  const before = (causes[fn] || []).length;
  causes[fn] = (causes[fn] || []).filter(([n]) => n !== name);
  if (causes[fn].length === before) {
    console.error(`unknown cause ${item}`);
    process.exit(2);
  }
}

// Inputs.
function* strings(alphabet, maxLength) {
  const index = [];
  for (let length = 0; length <= maxLength; ++length) {
    index.length = length;
    index.fill(0);
    for (;;) {
      yield index.map((i) => alphabet[i]).join('');
      let p = length - 1;
      while (p >= 0 && ++index[p] === alphabet.length)
        index[p--] = 0;
      if (p < 0)
        break;
    }
  }
}

const cores = ['0.0.0', '0.0.1', '0.1.0', '1.0.0', '1.2.3', '1.2.0', '1.0.3', '2.0.0', '1.2.4', '1.3.0', '10.20.30', '0.2.3', '9.9.9'];
const prereleases = ['', '0', '1', '2', '9', '10', '99', 'alpha', 'alpha.0', 'alpha.1', 'alpha.2', 'alpha.9', 'alpha.10', 'alpha.99', 'alpha.beta',
  'alpha.beta.0', 'alpha.beta.1', 'alpha.1.beta', 'alpha.1.2', 'beta', 'beta.2', 'beta.11', 'rc.1', 'a-b', '-', '--', '0a', 'a0', 'A', 'a', '1.0', '0.0',
  '1.alpha', 'x', 'alpha.0x1', 'alpha.0x1.3', 'alpha.Infinity', 'alpha.1e3', 'alpha.-1', '9007199254740990', '9007199254740991', '9007199254740992',
  'alpha.9007199254740991', '99999999999999999999', 'alpha.99999999999999999999', '100000000000000000000', 'alphabet', 'alpha-1', 'ALPHA', 'Alpha.1'];
const builds = ['', '1', '001', '7', '007', '10', '9', 'build', 'build.1', 'build.01', 'a.b', 'a', '-', '0', '00', 'a.1', 'a.10', 'a.9', '1.a', 'A',
  '007.b', '7.a', '99999999999999999999', '100000000000000000000'];
const tags = ['', 'alpha', 'beta', 'rc', 'alpha.beta', 'alpha.1', '0', '1', '9', 'a-b', 'alphabet', 'alph', 'ALPHA', '01', 'a..b', '-', 'x.y.z', 'alpha.0x1',
  '9007199254740991', 'alpha.beta.1'];
const wide = ['18446744073709551615.18446744073709551615.18446744073709551615', '18446744073709551615.0.0-alpha', '0.18446744073709551615.0',
  '0.0.18446744073709551615', '4294967295.4294967295.4294967295', '4294967296.0.0', '9007199254740991.9007199254740991.9007199254740991',
  '9007199254740992.0.0'];
const versions = cores.flatMap((core) => prereleases.map((pre) => core + (pre ? '-' + pre : '')));

// Version texts from the semver.org test lists and from doc/reference.md, plus edges of the two input limits.
const fixed = ['0.0.4', '1.2.3', '10.20.30', '1.1.2-prerelease+meta', '1.1.2+meta', '1.1.2+meta-valid', '1.0.0-alpha', '1.0.0-alpha.beta.1',
  '1.0.0-alpha0.valid', '1.0.0-alpha.0valid', '1.0.0-alpha-a.b-c-somethinglong+build.1-aef.1-its-okay', '1.0.0-rc.1+build.1', '10.2.3-DEV-SNAPSHOT',
  '1.2.3-SNAPSHOT-123', '2.0.0+build.1848', '1.0.0-alpha+beta', '1.2.3----RC-SNAPSHOT.12.9.1--.12+788', '1.0.0+0.build.1-rc.10000aaa-kk-0.1',
  '99999999999999999999999.999999999999999999.99999999999999999', '1.0.0-0A.is.legal', '1', '1.2', '1.2.3-0123', '1.2.3-0123.0123', '1.1.2+.123',
  '+invalid', '-invalid', '-invalid+invalid', '-invalid.01', 'alpha', 'alpha.beta.1', 'alpha.1', 'alpha+beta', 'alpha_beta', 'alpha..', '1.0.0-alpha_beta',
  '-alpha.', '1.0.0-alpha..', '1.0.0-alpha..1', '01.1.1', '1.01.1', '1.1.01', '1.2.3.DEV', '1.2-SNAPSHOT', '1.2.31.2.3----RC-SNAPSHOT.12.09.1--..12+788',
  '1.2-RC-SNAPSHOT', '-1.0.3-gamma+b7718', '+justmeta', '9.8.7+meta+meta', '9.8.7-whatever+meta+meta',
  'v1.2.3', ' 1.2.3 ', 'v1.2.3\n', 'v1.2.3+ci', 'V1.2.3', '= v 1.2.3', 'v=1.2.3', 'vv1.2.3', '==1.2.3', ' 1.2.3', '1.2.3 ', ' 1.2.3',
  '1.2.3-rc.1+b', '1.2.3-rc.1\n', '1.0.0-rc.01', '1.2 is current', 'version 1.2', 'refs/tags/v1.2.3', 'pkg@1.2.3-rc.1', 'pkg@1.2.3-rc.1 released',
  'v300 or 1.2', '1.300.2', 'tag v01.2 then 1.2.3', '01.07.02', '1.2.3.4', '1.2-rc', 'v1.2.3-4-gabc1234', '1.0', '1.2.3-a+', '1.2.3-rc.1+b x',
  '12345678901234567 1.2.3', '99999999999999999999 1', '1.99999999999999999999', '1.2.99999999999999999999', '9007199254740992.1.1', '1.9007199254740992',
  '1.2.3-' + 'a'.repeat(249), '1.2.3-' + 'a'.repeat(251), ' '.repeat(300) + '1.2.3', '1.2.3-' + 'a'.repeat(506), '1.2.3-' + 'a'.repeat(507),
  'x'.repeat(509) + '1.2', 'x'.repeat(510) + '1.2'];

const rows = [];
const add = (fn, ...a) => rows.push({ fn, args: a });

const pairSample = versions.filter((_, i) => i % 3 === 0).concat(wide);
for (const a of pairSample) {
  for (const b of pairSample) {
    add('compare', a, b);
    add('diff', a, b);
  }
}
// Numeric identifiers that differ only beyond the precision of a JavaScript number, and releases of a prerelease.
const pairs = [['1.2.3-9007199254740993', '1.2.3-9007199254740992'], ['1.2.3-alpha.99999999999999999999', '1.2.3-alpha.100000000000000000000'],
  ['1.0.0-alpha', '1.0.0'], ['1.2.0-rc.1', '1.2.0'], ['1.2.3-rc.1', '1.2.3'], ['1.2.3-rc.1', '1.3.0'], ['1.2.3-rc.1', '2.0.0']];
for (const [a, b] of pairs) {
  for (const [x, y] of [[a, b], [b, a]]) {
    add('compare', x, y);
    add('diff', x, y);
  }
}
const buildSample = ['1.2.3', '1.2.3-alpha', '1.2.4'].flatMap((v) => builds.map((b) => v + (b ? '+' + b : '')));
for (const a of buildSample) {
  for (const b of buildSample)
    add('compare_with_build', a, b);
}
for (const v of versions.concat(wide, ['1.2.3-rc.1+ci.7', '1.2.3+ci.7'])) {
  for (const change of CHANGES) {
    for (const tag of tags)
      add('inc', v, change, tag);
  }
}
const loose = new Set(fixed);
for (const s of strings(['0', '1', '.', '-', '+', 'a', 'v', '=', ' '], 5))
  loose.add(s);
for (const v of versions.slice(0, 200).concat(wide)) {
  for (const prefix of ['', 'v', '=', '=v', 'v=', 'vv', ' v', 'V', ' = v ', '\t', ' ', ' ']) {
    for (const suffix of ['', ' ', '\n', '+b', '+b ', ' x', '.4', '-'])
      loose.add(prefix + v + suffix);
  }
}
for (const s of loose) {
  add('clean', s);
  add('coerce', s);
  add('coerce_search', s);
}

// Queries and answers go through files: large piped input or output can come back truncated on Windows.
function runProbe(lines) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'npm-check-versions-'));
  try {
    const inPath = path.join(dir, 'in.txt');
    const answerPath = path.join(dir, 'out.txt');
    fs.writeFileSync(inPath, lines.join('\n') + '\n');
    const inFd = fs.openSync(inPath, 'r');
    const outFd = fs.openSync(answerPath, 'w');
    let run;
    try {
      run = cp.spawnSync(probePath, { stdio: [inFd, outFd, 'pipe'], encoding: 'utf8' });
    } finally {
      fs.closeSync(inFd);
      fs.closeSync(outFd);
    }
    if (run.error || run.status !== 0)
      throw new Error(`probe ${probePath} failed: ${run.error || run.status} ${run.stderr || ''}`);
    const out = fs.readFileSync(answerPath, 'utf8').split(/\r?\n/);
    out.pop();
    if (out.length !== lines.length)
      throw new Error(`probe ${probePath} returned ${out.length} rows for ${lines.length} queries`);
    return out;
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
}

const hex = (s) => Buffer.from(s, 'utf8').toString('hex');
const answers = runProbe(rows.map((r) => ['X', r.fn, ...r.args.map(hex)].join('\t')));
const mutated = new Set();
rows.forEach((r, i) => {
  const key = JSON.stringify([r.fn, ...r.args]);
  r.ours = answers[i];
  if (mutations.has(key)) {
    r.ours = mutations.get(key);
    mutated.add(key);
  }
});
const unused = [...mutations.keys()].filter((q) => !mutated.has(q));
if (unused.length) {
  console.error('mutated queries were not sent: ' + JSON.stringify(unused));
  process.exit(2);
}

const report = { node_semver: installed, node: process.version, counts: {}, causes: {}, unknown: { model: [], node_semver: [] }, unused_causes: [] };
for (const fn of Object.keys(models)) {
  report.counts[fn] = { rows: 0, compared_with_node_semver: 0, differences: 0 };
  report.causes[fn] = Object.fromEntries(causes[fn].map(([name]) => [name, { count: 0, examples: [] }]));
}
for (const r of rows) {
  const count = report.counts[r.fn];
  ++count.rows;
  const model = models[r.fn](r.args);
  if (r.ours !== model)
    report.unknown.model.push({ fn: r.fn, args: r.args, ours: r.ours, model });
  const theirs = npmAnswers[r.fn](r.args);
  if (theirs === undefined)
    continue;
  ++count.compared_with_node_semver;
  if (theirs === model)
    continue;
  ++count.differences;
  const cause = causes[r.fn].find(([, holds]) => holds(r.args, model, theirs));
  if (!cause) {
    report.unknown.node_semver.push({ fn: r.fn, args: r.args, model, node_semver: theirs });
    continue;
  }
  const entry = report.causes[r.fn][cause[0]];
  ++entry.count;
  if (entry.examples.length < 3)
    entry.examples.push({ args: r.args, model, node_semver: theirs });
}
for (const fn of Object.keys(report.causes)) {
  for (const [name, entry] of Object.entries(report.causes[fn])) {
    if (entry.count === 0)
      report.unused_causes.push(`${fn}:${name}`);
  }
}

if (outPath !== null)
  fs.writeFileSync(outPath, JSON.stringify(report, null, 1) + '\n');

console.log(`node-semver ${installed}, ${rows.length} queries`);
for (const [fn, count] of Object.entries(report.counts)) {
  const explained = Object.entries(report.causes[fn]).filter(([, e]) => e.count > 0).map(([name, e]) => `${name} ${e.count}`).join(', ');
  console.log(`${fn}: ${count.rows} rows, ${count.compared_with_node_semver} compared, ${count.differences} differences${explained ? ' (' + explained + ')' : ''}`);
}
if (mutations.size)
  console.log(`mutated: ${mutations.size} probe answers`);
const show = (list, title) => {
  if (list.length === 0)
    return;
  console.log(`${title}: ${list.length}`);
  for (const u of list.slice(0, 10))
    console.log('  ' + JSON.stringify(u));
};
show(report.unknown.model, 'answers that differ from the documented model');
show(report.unknown.node_semver, 'differences from node-semver without a documented cause');
// Without a disabled cause the check must fail through its rows, not through this list.
const stale = without === null ? report.unused_causes : [];
show(stale, 'causes that explain nothing');
process.exit(report.unknown.model.length + report.unknown.node_semver.length + stale.length === 0 ? 0 : 1);
