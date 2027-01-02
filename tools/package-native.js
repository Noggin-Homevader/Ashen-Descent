#!/usr/bin/env node
'use strict';
/**
 * Make the release files for a large native Windows build (the Unreal version).
 *
 *   node tools/package-native.js --app <build folder> --version 4.1.0 --notes notes.md --out <empty folder>
 *                                [--part-mb 1900]
 *
 * Writes AshenDescent-<version>-windows-x64.zip.001, .002, … (GitHub takes at most 2 GiB per file),
 * ashen-manifest.json, release-notes.md and SHA256SUMS.txt. Everything is streamed, so the size of the build does
 * not matter for memory. The joined zip must stay under 4 GiB: the launcher does not read ZIP64.
 */
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const crypto = require('crypto');
const { Transform, Writable } = require('stream');
const { pipeline } = require('stream/promises');
const { crc32 } = require('../launcher/src/core/zip');
const { validateManifest } = require('../launcher/src/core/manifest');
const { safeRelative } = require('../launcher/src/core/paths');

const EXE = 'AshenDescent.exe';
const REQUIRED = [EXE, 'AshenDescent/Binaries/Win64/AshenDescent-Win64-Shipping.exe', 'AshenDescent/Content/Paks/AshenDescent-Windows.ucas'];
// Saves live in the launcher's userdata folder, which it never deletes.
const ARGS = ['-UserDir=../../../../userdata/unreal'];
const STORE = /\.(ucas|png|ogg|zip)$/i; // already compressed
const SKIP = /(^|\/)(\.ashen-receipt\.json|Manifest_[^/]*\.txt|[^/]*\.pdb|Saved\/.*)$/i;
const LIMIT = 0xfffffff0;

function args(argv) {
  const o = {};
  for (let i = 2; i < argv.length; i++) { if (!argv[i].startsWith('--')) throw new Error(`Unexpected argument ${argv[i]}`); o[argv[i].slice(2)] = argv[++i]; }
  return o;
}

function walk(dir, base = dir, out = []) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true }).sort((a, b) => (a.name < b.name ? -1 : 1))) {
    const full = path.join(dir, e.name);
    const rel = path.relative(base, full).split(path.sep).join('/');
    if (e.isSymbolicLink()) throw new Error(`${rel} is a link; packages may not contain links.`);
    if (e.isDirectory()) walk(full, base, out);
    else if (e.isFile() && !SKIP.test(rel)) out.push({ rel: safeRelative(rel, 'file'), full });
  }
  return out;
}

/** Writes bytes across numbered pieces, keeping a checksum of each piece and of the whole. */
class Pieces {
  constructor(base, max) { this.base = base; this.max = max; this.parts = []; this.total = 0; this.all = crypto.createHash('sha256'); this.fd = null; }
  _next() {
    this._end();
    const file = `${this.base}.${String(this.parts.length + 1).padStart(3, '0')}`;
    this.fd = fs.openSync(file, 'wx'); this.hash = crypto.createHash('sha256');
    this.parts.push({ file: path.basename(file), size: 0, sha256: '' });
  }
  _end() { if (this.fd != null) { fs.closeSync(this.fd); this.parts.at(-1).sha256 = this.hash.digest('hex'); this.fd = null; } }
  write(buf) {
    this.all.update(buf); this.total += buf.length;
    if (this.total > LIMIT) throw new Error('The package is larger than the 4 GiB the launcher can read.');
    while (buf.length) {
      if (this.fd == null || this.parts.at(-1).size === this.max) this._next();
      const p = this.parts.at(-1), b = buf.subarray(0, this.max - p.size);
      let n = 0; while (n < b.length) n += fs.writeSync(this.fd, b, n);
      this.hash.update(b); p.size += b.length; buf = buf.subarray(b.length);
    }
  }
  close() { this._end(); return { parts: this.parts, size: this.total, sha256: this.all.digest('hex') }; }
}

/** First pass over a file: its CRC and its size in the package, so headers can be written before the data. */
async function pack(full, method, sink) {
  let crc = 0, usize = 0, csize = 0;
  const stages = [fs.createReadStream(full, { highWaterMark: 1 << 20 }), new Transform({ transform(c, _e, cb) { crc = crc32(c, crc); usize += c.length; cb(null, c); } })];
  if (method === 8) stages.push(zlib.createDeflateRaw({ level: 6 }));
  stages.push(new Writable({ write(c, _e, cb) { try { csize += c.length; if (sink) sink.write(c); cb(); } catch (e) { cb(e); } } }));
  await pipeline(...stages);
  return { crc, usize, csize };
}

async function main() {
  const o = args(process.argv);
  for (const k of ['app', 'version', 'notes', 'out']) if (!o[k]) throw new Error(`--${k} is required.`);
  const app = path.resolve(o.app), out = path.resolve(o.out);
  const max = Number(o['part-mb'] || 1900) * 1e6;
  if (!(max > 0 && max < 2 ** 31)) throw new Error('--part-mb must be below 2147.');
  fs.mkdirSync(out, { recursive: true });
  if (fs.readdirSync(out).length) throw new Error(`${out} is not empty.`);
  const files = walk(app), names = new Set(files.map((f) => f.rel));
  for (const r of REQUIRED) if (!names.has(r)) throw new Error(`The build is missing ${r}.`);
  const notes = fs.readFileSync(o.notes, 'utf8').trim();
  const file = `AshenDescent-${o.version}-windows-x64.zip`;

  const z = new Pieces(path.join(out, file), max), central = [];
  for (const f of files) {
    const method = STORE.test(f.rel) ? 0 : 8, name = Buffer.from(f.rel, 'utf8'), at = z.total;
    const s = await pack(f.full, method, null);
    const lh = Buffer.alloc(30);
    lh.writeUInt32LE(0x04034b50, 0); lh.writeUInt16LE(20, 4); lh.writeUInt16LE(0x800, 6); lh.writeUInt16LE(method, 8); lh.writeUInt16LE(33, 12);
    lh.writeUInt32LE(s.crc, 14); lh.writeUInt32LE(s.csize, 18); lh.writeUInt32LE(s.usize, 22); lh.writeUInt16LE(name.length, 26);
    z.write(lh); z.write(name);
    const t = await pack(f.full, method, z);
    if (t.crc !== s.crc || t.csize !== s.csize) throw new Error(`${f.rel} changed while it was being packed.`);
    const ch = Buffer.alloc(46);
    ch.writeUInt32LE(0x02014b50, 0); ch.writeUInt16LE(20, 4); ch.writeUInt16LE(20, 6); ch.writeUInt16LE(0x800, 8); ch.writeUInt16LE(method, 10); ch.writeUInt16LE(33, 14);
    ch.writeUInt32LE(s.crc, 16); ch.writeUInt32LE(s.csize, 20); ch.writeUInt32LE(s.usize, 24); ch.writeUInt16LE(name.length, 28); ch.writeUInt32LE(at, 42);
    central.push(ch, name);
  }
  const cd = Buffer.concat(central), end = Buffer.alloc(22);
  end.writeUInt32LE(0x06054b50, 0); end.writeUInt16LE(files.length, 8); end.writeUInt16LE(files.length, 10); end.writeUInt32LE(cd.length, 12); end.writeUInt32LE(z.total, 16);
  z.write(cd); z.write(end);
  const r = z.close();

  const build = { os: 'windows', arch: 'x64', runtime: 'native', file, size: r.size, sha256: r.sha256, executable: EXE, args: ARGS, requiredFiles: REQUIRED, preserve: [], parts: r.parts };
  let min = '1.6.0';
  if (r.parts.length === 1) { // small enough for one ordinary file
    fs.renameSync(path.join(out, r.parts[0].file), path.join(out, file)); delete build.parts; min = '1.0.0';
  }
  const manifest = { schema: 1, name: 'ashen-descent', version: o.version, releaseNotes: notes, minLauncherVersion: min, builds: [build] };
  validateManifest(manifest, { tagVersion: o.version, expectName: 'ashen-descent' });
  fs.writeFileSync(path.join(out, 'ashen-manifest.json'), `${JSON.stringify(manifest, null, 2)}\n`);
  fs.writeFileSync(path.join(out, 'release-notes.md'), `${notes}\n`);
  const sha = (f) => crypto.createHash('sha256').update(fs.readFileSync(path.join(out, f))).digest('hex');
  const sums = [...(build.parts || [build]).map((p) => `${p.sha256}  ${p.file}`), ...['ashen-manifest.json', 'release-notes.md'].map((f) => `${sha(f)}  ${f}`)];
  fs.writeFileSync(path.join(out, 'SHA256SUMS.txt'), `${sums.join('\n')}\n`);
  console.log(`${files.length} files, ${(r.size / 1e9).toFixed(2)} GB in ${r.parts.length} piece(s) for ${o.version}`);
}

main().catch((e) => { console.error(`package-native: ${e.message}`); process.exit(1); });
