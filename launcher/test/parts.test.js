'use strict';
/** Packages cut into pieces because GitHub takes at most 2 GiB per file (the Unreal version). */
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const { execFileSync } = require('child_process');
const { Updater } = require('../src/core/updater');
const { Settings } = require('../src/core/config');
const { validateManifest } = require('../src/core/manifest');
const { tmpDir, makePackage, FakeGitHub, webRuntime } = require('./helpers');

const sha = (b) => crypto.createHash('sha256').update(b).digest('hex');
const WIN = { os: 'windows', arch: 'x64' };

/** A Windows package in `n` pieces, plus what addRelease needs to publish them. */
function cut(version, n = 3) {
  const p = makePackage(version, { 'game.exe': `exe ${version}`, 'data.bin': crypto.randomBytes(300000) }, { os: 'windows', arch: 'x64', file: `AD-${version}-windows-x64.zip`, executable: 'game.exe', requiredFiles: ['game.exe'] });
  const step = Math.ceil(p.buf.length / n), bufs = [];
  for (let i = 0; i < n; i++) bufs.push(p.buf.subarray(i * step, (i + 1) * step));
  p.build.parts = bufs.map((b, i) => ({ file: `${p.build.file}.${String(i + 1).padStart(3, '0')}`, size: b.length, sha256: sha(b) }));
  return { p, bufs };
}
function publish(gh, version, { leaveOut = -1 } = {}) {
  const { p, bufs } = cut(version);
  gh.addRelease(version, [p], { skipAssets: [p.build.file], manifest: { minLauncherVersion: '1.6.0' } });
  bufs.forEach((b, i) => {
    if (i === leaveOut) return;
    const name = p.build.parts[i].file;
    gh.assets.set(`v${version}/${name}`, b);
    gh.releases[0].assets.push({ name, size: b.length, state: 'uploaded', browser_download_url: `${gh.base}/dl/v${version}/${name}` });
  });
  return p;
}
function mk(gh, root, launcherVersion = '1.6.0', platform = WIN) {
  const log = [];
  const u = new Updater({ config: gh.config(), root, fetch, platform, launcherVersion, settings: new Settings(path.join(root, 'launcher', 'settings.json')).load(), webRuntime, log: (m) => log.push(m), retryDelays: [50, 50] });
  u.logLines = log;
  return u;
}
const web = (v) => makePackage(v, { 'index.html': `web ${v}` });

test('parts: an update in pieces installs, resumes after a cut connection and leaves nothing behind', async (t) => {
  const gh = await new FakeGitHub().start(); t.after(() => gh.stop());
  gh.addRelease('3.69.0', [web('3.69.0')]);
  const root = tmpDir('parts');
  await mk(gh, root).start();
  fs.writeFileSync(path.join(root, 'userdata', 'profile', 'hero.sav'), 'hero');
  const p = publish(gh, '4.1.0');
  gh.dropOnce.set(p.build.parts[1].file, 5000);
  const u = mk(gh, root), seen = [];
  u.on('state', (s) => { if (s.phase === 'downloading' && s.progress) seen.push(s.progress.received); });
  await u.start();
  assert.equal(u.state.phase, 'ready', JSON.stringify(u.state.error));
  assert.equal(u.state.installed.version, '4.1.0'); assert.equal(u.state.available.version, '4.1.0');
  assert.deepEqual(gh.hits.ranges, ['bytes=5000-'], 'only the interrupted piece resumed');
  assert.equal(Math.max(...seen), p.build.size, 'progress counts the whole package');
  assert.equal(fs.readFileSync(path.join(root, 'game/versions/4.1.0/game.exe'), 'utf8'), 'exe 4.1.0');
  assert.deepEqual(fs.readdirSync(path.join(root, 'game', 'downloads')), []);
  assert.equal(fs.readFileSync(path.join(root, 'userdata', 'profile', 'hero.sav'), 'utf8'), 'hero');
});

test('parts: a damaged piece keeps the old version playable, and Retry finishes', async (t) => {
  const gh = await new FakeGitHub().start(); t.after(() => gh.stop());
  gh.addRelease('3.69.0', [web('3.69.0')]);
  const root = tmpDir('parts');
  await mk(gh, root).start();
  const p = publish(gh, '4.1.0');
  gh.corrupt.add(p.build.parts[2].file);
  const u = mk(gh, root); await u.start();
  assert.equal(u.state.phase, 'failed'); assert.equal(u.state.error.kind, 'integrity');
  assert.equal(u.state.canPlay, true); assert.equal(u.state.installed.version, '3.69.0');
  gh.corrupt.clear();
  const before = gh.hits.downloads;
  await u.retry();
  assert.equal(u.state.installed.version, '4.1.0');
  assert.equal(gh.hits.downloads - before, 2, 'the manifest and the one bad piece');
});

test('parts: a missing piece, an older launcher and other computers all keep the newest version that works', async (t) => {
  const gh = await new FakeGitHub().start(); t.after(() => gh.stop());
  gh.addRelease('3.69.0', [web('3.69.0')]);
  publish(gh, '4.1.0');
  const old = mk(gh, tmpDir('parts'), '1.5.5'); await old.start();
  assert.equal(old.state.installed.version, '3.69.0');
  assert.ok(old.logLines.some((l) => /needs launcher 1\.6\.0/.test(l)));
  const mac = mk(gh, tmpDir('parts'), '1.6.0', { os: 'macos', arch: 'arm64' }); await mac.start();
  assert.equal(mac.state.installed.version, '3.69.0');
  publish(gh, '4.2.0', { leaveOut: 1 });
  const win = mk(gh, tmpDir('parts')); await win.start();
  assert.equal(win.state.installed.version, '4.1.0');
  assert.ok(win.logLines.some((l) => /zip\.002 is missing/.test(l)));
});

test('parts: a manifest with wrong pieces is refused', () => {
  const m = () => ({ schema: 1, name: 'ashen-descent', version: '4.1.0', builds: [structuredClone(cut('4.1.0').p.build)] });
  assert.equal(validateManifest(m()).builds[0].parts.length, 3);
  let x = m(); x.builds[0].parts[0].size--; assert.throws(() => validateManifest(x), /do not add up/);
  x = m(); x.builds[0].parts[1].file = '../evil.zip.002'; assert.throws(() => validateManifest(x), /must be/);
  x = m(); x.builds[0].parts[1].sha256 = 'no'; assert.throws(() => validateManifest(x), /sha256/);
  x = m(); x.builds[0].parts.length = 1; assert.throws(() => validateManifest(x), /2 to 99/);
});

test('parts: package-native makes files the launcher installs', async (t) => {
  const app = tmpDir('native'), out = path.join(tmpDir('native'), 'out'), notes = path.join(tmpDir('native'), 'n.md');
  const put = (f, d) => { const q = path.join(app, f); fs.mkdirSync(path.dirname(q), { recursive: true }); fs.writeFileSync(q, d); };
  const ucas = crypto.randomBytes(2500000);
  put('AshenDescent.exe', 'start'); put('AshenDescent/Binaries/Win64/AshenDescent-Win64-Shipping.exe', 'x'.repeat(200000));
  put('AshenDescent/Content/Paks/AshenDescent-Windows.ucas', ucas); put('.ashen-receipt.json', '{}'); put('empty.txt', '');
  fs.writeFileSync(notes, '- Play together');
  execFileSync(process.execPath, [path.join(__dirname, '../../tools/package-native.js'), '--app', app, '--version', '4.1.0', '--notes', notes, '--out', out, '--part-mb', '1']);
  const gh = await new FakeGitHub().start(); t.after(() => gh.stop());
  gh.addReleaseFromDir('v4.1.0', out);
  const root = tmpDir('parts'), u = mk(gh, root); await u.start();
  assert.equal(u.state.phase, 'ready', JSON.stringify(u.state.error) + u.logLines.join());
  assert.match(u.state.available.notes, /Play together/);
  const dir = path.join(root, 'game/versions/4.1.0');
  assert.ok(fs.readFileSync(path.join(dir, 'AshenDescent/Content/Paks/AshenDescent-Windows.ucas')).equals(ucas));
  assert.equal(fs.statSync(path.join(dir, 'empty.txt')).size, 0);
  const r = JSON.parse(fs.readFileSync(path.join(dir, '.ashen-receipt.json'), 'utf8'));
  assert.deepEqual(r.build.args, ['-UserDir=../../../../userdata/unreal']);
});
