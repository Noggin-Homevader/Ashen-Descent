'use strict';
/**
 * Clans. The relay keeps them in a small key-value store so they outlive restarts.
 *
 * The game talks to this over the lobby it is already in: it emits "clan.req" and the relay answers that one player
 * with "clan.res" (and pushes "clan.state", "clan.msg", "clan.invite") from the peer id "relay", which no player can
 * have. "clan.*" messages are never passed on to other players.
 *
 * A player is whoever holds a private key kept next to their saves. The store only ever sees a hash of it.
 */
const crypto = require('crypto');

const MAX_MEMBERS = 50;
const NAME_RE = /^[A-Za-z0-9][A-Za-z0-9 '-]{1,18}[A-Za-z0-9]$/;
const TAG_RE = /^[A-Za-z0-9]{2,4}$/;
const RANK = { member: 0, officer: 1, leader: 2 };
const CODE_CHARS = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';

class MemoryStore {
  constructor() { this.m = new Map(); }
  async get(k) { return this.m.has(k) ? this.m.get(k) : null; }
  async set(k, v) { this.m.set(k, v); }
  async del(k) { this.m.delete(k); }
}

/** Upstash Redis over its REST API: one command per request, no dependencies. */
class UpstashStore {
  constructor({ url, token, fetchFn = globalThis.fetch }) { this.url = url; this.token = token; this.fetch = fetchFn; }
  async _cmd(args) {
    const r = await this.fetch(this.url, { method: 'POST', headers: { authorization: `Bearer ${this.token}`, 'content-type': 'application/json' }, body: JSON.stringify(args), signal: AbortSignal.timeout(8000) });
    const j = await r.json();
    if (!r.ok || j.error) throw new Error(`store: ${j.error || r.status}`);
    return j.result;
  }
  async get(k) { const v = await this._cmd(['GET', `ad:${k}`]); return v == null ? null : JSON.parse(v); }
  async set(k, v) { await this._cmd(['SET', `ad:${k}`, JSON.stringify(v)]); }
  async del(k) { await this._cmd(['DEL', `ad:${k}`]); }
}

const clean = (s, n) => String(s == null ? '' : s).replace(/[\u0000-\u001f\u007f<>]/g, '').trim().slice(0, n);
const profile = (me) => ({ n: clean(me && me.n, 24) || 'Hero', cls: clean(me && me.cls, 24), lv: Math.max(1, Math.min(999, Math.floor(Number(me && me.lv)) || 1)) });
const fail = (message) => Object.assign(new Error(message), { clan: true });

class Clans {
  /** send(connection, topic, data) delivers to one player. */
  constructor({ store, send, log = () => {}, now = Date.now }) {
    this.store = store; this.send = send; this.log = log; this.now = now;
    this.online = new Map(); // player id -> connection
    this.cache = new Map(); // clan id -> clan, so the free plan's command allowance goes on changes, not reads
    this.made = new Map(); // address -> times a clan was made
    this.queue = Promise.resolve();
  }

  /** One request at a time, so two changes to a clan can never overwrite each other. */
  handle(c, data) {
    const run = this.queue.then(() => this._handle(c, data));
    this.queue = run.catch(() => {});
    return run;
  }

  async _handle(c, d) {
    if (!d || typeof d !== 'object') return;
    const rid = typeof d.rid === 'number' ? d.rid : 0;
    const reply = (x) => this.send(c, 'clan.res', { rid, ...x });
    try {
      if (d.op === 'probe') return reply({ ok: true });
      if (d.op === 'hello') {
        if (typeof d.key !== 'string' || d.key.length < 20 || d.key.length > 100) throw fail('Bad player key.');
        const pid = crypto.createHash('sha256').update(d.key).digest('base64url').slice(0, 16);
        if (c.pid && c.pid !== pid) this.drop(c);
        c.pid = pid; c.me = profile(d.me); this.online.set(pid, c);
        const clan = await this._mine(pid);
        if (clan) {
          const m = clan.members[pid];
          const changed = m.n !== c.me.n || m.cls !== c.me.cls || m.lv !== c.me.lv;
          Object.assign(m, c.me);
          if (changed) await this._save(clan);
          this._push(clan, c);
        }
        return reply({ ok: true, pid, clan: clan ? this._view(clan) : null });
      }
      if (!c.pid) throw fail('Say hello first.');
      const fn = this[`op_${d.op}`];
      if (typeof fn !== 'function') throw fail('Unknown clan request.');
      const out = await fn.call(this, c, d);
      return reply({ ok: true, ...out });
    } catch (e) {
      if (!e.clan) this.log(`clans: ${e.message}`);
      return reply({ ok: false, error: e.clan ? e.message : 'The clan hall is not answering. Try again shortly.' });
    }
  }

  drop(c) {
    if (!c.pid || this.online.get(c.pid) !== c) return;
    this.online.delete(c.pid);
    const run = this.queue.then(async () => { const clan = await this._mine(c.pid); if (clan) this._push(clan); });
    this.queue = run.catch(() => {});
  }

  async _clan(id) {
    if (!this.cache.has(id)) { const c = await this.store.get(`clan:${id}`); if (!c) return null; this.cache.set(id, c); }
    return this.cache.get(id);
  }

  async _mine(pid) {
    const id = await this.store.get(`player:${pid}`);
    const clan = id ? await this._clan(id) : null;
    return clan && clan.members[pid] ? clan : null;
  }

  async _need(c, rank = 0) {
    const clan = await this._mine(c.pid);
    if (!clan) throw fail('You are not in a clan.');
    if (RANK[clan.members[c.pid].rank] < rank) throw fail('Your rank does not allow that.');
    return clan;
  }

  async _save(clan) {
    try { await this.store.set(`clan:${clan.id}`, clan); } catch (e) { this.cache.delete(clan.id); throw e; }
    this.cache.set(clan.id, clan);
  }

  _view(clan) {
    return { name: clan.name, tag: clan.tag, code: clan.code, members: Object.entries(clan.members).map(([pid, m]) => ({ pid, n: m.n, cls: m.cls, lv: m.lv, rank: m.rank, on: this.online.has(pid) })) };
  }

  _each(clan, f) { for (const pid of Object.keys(clan.members)) { const c = this.online.get(pid); if (c) f(c, pid); } }

  _push(clan, except) {
    const view = this._view(clan);
    this._each(clan, (c) => { if (c !== except) this.send(c, 'clan.state', { clan: view }); });
  }

  async _code() {
    for (;;) {
      const code = Array.from(crypto.randomBytes(6), (b) => CODE_CHARS[b % CODE_CHARS.length]).join('');
      if (!(await this.store.get(`code:${code}`))) return code;
    }
  }

  async op_create(c, d) {
    const name = clean(d.name, 40).replace(/ +/g, ' ');
    const tag = clean(d.tag, 10).toUpperCase();
    if (!NAME_RE.test(name)) throw fail('A clan name is 3 to 20 letters, numbers, spaces, - or \'.');
    if (!TAG_RE.test(tag)) throw fail('A tag is 2 to 4 letters or numbers.');
    if (await this._mine(c.pid)) throw fail('Leave your clan first.');
    const recent = (this.made.get(c.ip) || []).filter((t) => this.now() - t < 3600e3);
    if (recent.length >= 3) throw fail('Too many new clans from here. Try again later.');
    if (await this.store.get(`name:${name.toLowerCase()}`)) throw fail('That clan name is taken.');
    if (await this.store.get(`tag:${tag}`)) throw fail('That tag is taken.');
    const clan = { id: crypto.randomBytes(9).toString('base64url'), name, tag, code: await this._code(), members: { [c.pid]: { ...c.me, rank: 'leader', at: this.now() } } };
    await this._save(clan);
    await this.store.set(`code:${clan.code}`, clan.id);
    await this.store.set(`name:${name.toLowerCase()}`, clan.id);
    await this.store.set(`tag:${tag}`, clan.id);
    await this.store.set(`player:${c.pid}`, clan.id);
    this.made.set(c.ip, [...recent, this.now()]);
    return { clan: this._view(clan) };
  }

  async op_join(c, d) {
    if (await this._mine(c.pid)) throw fail('Leave your clan first.');
    const id = await this.store.get(`code:${clean(d.code, 12).toUpperCase()}`);
    const clan = id ? await this._clan(id) : null;
    if (!clan) throw fail('No clan has that code.');
    if (Object.keys(clan.members).length >= MAX_MEMBERS) throw fail('That clan is full.');
    clan.members[c.pid] = { ...c.me, rank: 'member', at: this.now() };
    await this._save(clan);
    await this.store.set(`player:${c.pid}`, clan.id);
    this._push(clan, c);
    return { clan: this._view(clan) };
  }

  async _remove(clan, pid) {
    const was = clan.members[pid];
    delete clan.members[pid];
    await this.store.del(`player:${pid}`);
    const left = Object.values(clan.members);
    if (!left.length) {
      for (const k of [`clan:${clan.id}`, `code:${clan.code}`, `name:${clan.name.toLowerCase()}`, `tag:${clan.tag}`]) await this.store.del(k);
      this.cache.delete(clan.id);
      return;
    }
    // a clan always has a leader: the highest rank, then whoever has been in it longest
    if (was.rank === 'leader') left.sort((a, b) => RANK[b.rank] - RANK[a.rank] || a.at - b.at)[0].rank = 'leader';
    await this._save(clan);
    this._push(clan);
  }

  async op_leave(c) {
    const clan = await this._need(c);
    await this._remove(clan, c.pid);
    return { clan: null };
  }

  _target(clan, pid) {
    const m = Object.prototype.hasOwnProperty.call(clan.members, pid) ? clan.members[pid] : null;
    if (!m) throw fail('They are not in your clan.');
    return m;
  }

  async op_kick(c, d) {
    const clan = await this._need(c, RANK.officer);
    const m = this._target(clan, d.pid);
    if (RANK[m.rank] >= RANK[clan.members[c.pid].rank]) throw fail('You can only remove someone below your rank.');
    await this._remove(clan, d.pid);
    const them = this.online.get(d.pid);
    if (them) this.send(them, 'clan.state', { clan: null });
    return { clan: this._view(clan) };
  }

  /** rank: 'officer' or 'member'; 'leader' hands the clan over. Leader only. */
  async op_rank(c, d) {
    const clan = await this._need(c, RANK.leader);
    const m = this._target(clan, d.pid);
    if (d.pid === c.pid || !Object.prototype.hasOwnProperty.call(RANK, d.rank)) throw fail('That rank cannot be given.');
    m.rank = d.rank;
    if (d.rank === 'leader') clan.members[c.pid].rank = 'officer';
    await this._save(clan);
    this._push(clan, c);
    return { clan: this._view(clan) };
  }

  /** A new invite code, so an old one that got around stops working. */
  async op_newcode(c) {
    const clan = await this._need(c, RANK.officer);
    const old = clan.code;
    clan.code = await this._code();
    await this.store.set(`code:${clan.code}`, clan.id);
    await this._save(clan);
    await this.store.del(`code:${old}`);
    this._push(clan, c);
    return { clan: this._view(clan) };
  }

  async op_chat(c, d) {
    const clan = await this._need(c);
    const text = clean(d.text, 200);
    if (text) this._each(clan, (x) => this.send(x, 'clan.msg', { from: c.pid, n: c.me.n, text }));
    return {};
  }

  async op_invite(c, d) {
    const clan = await this._need(c);
    this._target(clan, d.pid);
    const them = this.online.get(d.pid);
    const party = clean(d.party, 16);
    if (!them || !/^[A-Za-z0-9_-]{3,16}$/.test(party)) throw fail('They are not online.');
    this.send(them, 'clan.invite', { n: c.me.n, party });
    return {};
  }
}

module.exports = { Clans, MemoryStore, UpstashStore, MAX_MEMBERS };
