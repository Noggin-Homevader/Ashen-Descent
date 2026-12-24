'use strict';
const test = require('node:test');
const assert = require('node:assert');
const { Relay } = require('../src/core/relay');
const { MemoryStore, UpstashStore } = require('../src/core/clans');

const KEY = (n) => `player-key-${n}-0123456789`;

function world(store = new MemoryStore()) {
  const relay = new Relay({ clanStore: store });
  const player = (name, ip = name) => {
    const got = [];
    const c = { ip, pid: null, ws: { open: true, send: (s) => got.push(JSON.parse(s)) }, rooms: new Map(), peer: name, tokens: 1e9, last: Date.now() };
    let rid = 0;
    const ask = async (op, x = {}) => {
      const id = ++rid;
      await relay.clans.handle(c, { rid: id, op, ...x });
      return got.find((m) => m.topic === 'clan.res' && m.data.rid === id).data;
    };
    const hello = () => ask('hello', { key: KEY(name), me: { n: name, cls: 'Hunter', lv: 3 } });
    return { c, got, ask, hello, last: (topic) => got.filter((m) => m.topic === topic).pop() };
  };
  return { relay, store, player, close: () => clearInterval(relay.timer) };
}

test('clans: create, join, chat, ranks, kick, leader hands on, last one out', async () => {
  const w = world();
  const a = w.player('Ann'); const b = w.player('Bo'); const c = w.player('Cy');
  for (const p of [a, b, c]) assert.strictEqual((await p.hello()).clan, null);
  const made = await a.ask('create', { name: 'Ash Wardens', tag: 'ash' });
  assert.ok(made.ok, made.error);
  assert.strictEqual(made.clan.tag, 'ASH');
  assert.match((await b.ask('create', { name: 'ash wardens', tag: 'zz' })).error, /name is taken/);
  assert.ok((await b.ask('join', { code: made.clan.code.toLowerCase() })).ok);
  assert.ok((await c.ask('join', { code: made.clan.code })).ok);
  assert.strictEqual(a.last('clan.state').data.clan.members.length, 3);

  await b.ask('chat', { text: '<b>hello</b>' });
  assert.strictEqual(c.last('clan.msg').data.text, 'bhello/b');
  assert.strictEqual(c.last('clan.msg').peer, 'relay');

  const pid = (name) => made.clan.members.concat(a.last('clan.state').data.clan.members).find((m) => m.n === name).pid;
  assert.match((await b.ask('kick', { pid: pid('Cy') })).error, /rank/);
  assert.ok((await a.ask('rank', { pid: pid('Bo'), rank: 'officer' })).ok);
  assert.match((await b.ask('kick', { pid: pid('Ann') })).error, /below your rank/);
  assert.match((await a.ask('kick', { pid: '__proto__' })).error, /not in your clan/);
  assert.ok((await b.ask('kick', { pid: pid('Cy') })).ok);
  assert.strictEqual(c.last('clan.state').data.clan, null);

  await b.ask('invite', { pid: pid('Ann'), party: 'ab12cd' });
  assert.strictEqual(a.last('clan.invite').data.party, 'ab12cd');

  await a.ask('leave');
  assert.strictEqual(b.last('clan.state').data.clan.members[0].rank, 'leader');
  await b.ask('leave');
  assert.strictEqual([...w.store.m.keys()].length, 0);
  w.close();
});

test('clans: survive a relay restart and keep no private key', async () => {
  const first = world();
  const a = first.player('Ann'); await a.hello(); await a.ask('create', { name: 'Ash Wardens', tag: 'ASH' });
  first.close();
  assert.ok(!JSON.stringify([...first.store.m]).includes(KEY('Ann')));
  const second = world(first.store);
  const again = await second.player('Ann').hello();
  assert.strictEqual(again.clan.name, 'Ash Wardens');
  assert.strictEqual(again.clan.members[0].on, true);
  second.close();
});

test('clans: messages are never passed to other players, with or without a clan hall', () => {
  for (const clanStore of [new MemoryStore(), null]) {
    const relay = new Relay({ clanStore });
    const heard = [];
    const mk = (peer) => ({ peer, ip: peer, ws: { open: true, send: (s) => heard.push([peer, s]) }, rooms: new Map(), tokens: 100, last: Date.now() });
    const a = mk('a'); const b = mk('b');
    relay._join(a, { room: 'lobby' }); relay._join(b, { room: 'lobby' });
    heard.length = 0;
    relay._emit(a, { room: 'lobby', topic: 'clan.req', data: { rid: 1, op: 'hello', key: KEY('a') } });
    assert.ok(!heard.some(([who]) => who === 'b'));
    clearInterval(relay.timer);
  }
});

test('clans: the database store speaks Upstash REST and a failure is reported, not swallowed', async () => {
  const data = new Map(); let down = false;
  const fetchFn = async (url, o) => {
    assert.strictEqual(o.headers.authorization, 'Bearer t');
    const [cmd, k, v] = JSON.parse(o.body);
    if (down) return { ok: false, status: 500, json: async () => ({ error: 'down' }) };
    if (cmd === 'SET') data.set(k, v); if (cmd === 'DEL') data.delete(k);
    return { ok: true, json: async () => ({ result: cmd === 'GET' ? data.get(k) ?? null : 'OK' }) };
  };
  const w = world(new UpstashStore({ url: 'https://db.example', token: 't', fetchFn }));
  const a = w.player('Ann'); await a.hello();
  assert.ok((await a.ask('create', { name: 'Ash Wardens', tag: 'ASH' })).ok);
  assert.ok(data.has('ad:tag:ASH'));
  down = true;
  assert.match((await a.ask('chat', { text: 'x' })).error || (await a.ask('newcode')).error, /not answering/);
  w.close();
});
