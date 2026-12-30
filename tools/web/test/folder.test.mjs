import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const { COPY, copies } = require('../../../web/copies.js');
const { find, folder, forEngine, fromEntry, record } = require('../../../web/folder.js');

// [rc4l] A folder as Chrome's picker gives it, its files kept in memory and its permission answered by the test.
function disk(name, contents = {}, { state = 'granted', allows = 'granted' } = {}) {
  const entries = new Map(Object.entries(contents).map(([n, c]) => [n, c && c.kind ? c : fileIn(n, c)]));
  return {
    kind: 'directory', name, entries,
    async* values() { yield* entries.values(); },
    queryPermission: async (access) => { assert.equal(access.mode, 'readwrite'); return state; },
    requestPermission: async () => { if (allows === 'throws') throw new Error('no click'); return allows; },
    async getFileHandle(n) {
      const written = [];
      return { createWritable: async () => ({ write: async (d) => { written.push(...d); }, close: async () => { entries.set(n, fileIn(n, written)); } }) };
    },
  };
}
const fileIn = (name, bytes) => ({ kind: 'file', name, getFile: async () => ({ name, bytes, arrayBuffer: async () => Uint8Array.from(bytes).buffer }) });
const remembered = (value) => ({ value, get: async () => value, async put(v) { this.value = v; } });
const settled = () => new Promise((r) => setTimeout(r, 5));

test('a file is found by name in any case, the nearest first', async () => {
  const dir = disk('Games', { 'x.wad': [1], deep: disk('deep', { 'DOOM2.WAD': [2] }), 'Doom2.wad': [3] });
  assert.deepEqual((await find(dir, 'doom2.wad')).map((f) => f.name), ['Doom2.wad', 'DOOM2.WAD']);
});

test('a search stops at its depth and its number of entries, and passes over what it cannot read', async () => {
  const dir = disk('a', { b: disk('b', { c: disk('c', { 'w.wad': [1] }) }) });
  assert.equal((await find(dir, 'w.wad', { depth: 1 })).length, 0);
  assert.equal((await find(dir, 'w.wad', { depth: 2 })).length, 1);
  assert.equal((await find(disk('many', { 'a.wad': [1], 'b.wad': [1], 'w.wad': [1] }), 'w.wad', { entries: 2 })).length, 0);
  const locked = { kind: 'directory', name: 'locked', async* values() { throw new Error('NotAllowedError'); } };
  assert.equal((await find(disk('a', { locked, 'w.wad': [1] }), 'w.wad')).length, 1);
});

test('a dropped folder is looked through like a chosen one', async () => {
  const entry = (name) => ({ name, isDirectory: false, file: (ok) => ok({ name }) });
  const batches = [[entry('a.wad')], [entry('W.WAD')], []];
  const dropped = fromEntry({ name: 'Drop', isDirectory: true, createReader: () => ({ readEntries: (ok) => ok(batches.shift()) }) });
  assert.deepEqual((await find(dropped, 'w.wad')).map((f) => f.name), ['W.WAD']);
  assert.equal((await fromEntry(entry('one.wad')).getFile()).name, 'one.wad');
});

test('a browser with no folder picker has no folder', async () => {
  const f = folder({ kept: remembered({ handle: disk('Old'), had: [] }), picker: undefined });
  await f.recall();
  assert.deepEqual([f.supported, f.name, f.ready], [false, '', false]);
});

test('a chosen folder is kept, and closing the picker changes nothing', async () => {
  const kept = remembered(), games = disk('Games');
  const f = folder({ kept, picker: async (o) => { assert.equal(o.mode, 'readwrite'); return games; } });
  await f.recall();
  assert.equal(f.name, '');
  assert.ok(await f.choose());
  assert.deepEqual([f.name, f.ready, kept.value.handle], ['Games', true, games]);
  await f.remember(['doom2.wad']);
  assert.deepEqual([f.had, kept.value.had], [['doom2.wad'], ['doom2.wad']]);
  const closed = folder({ kept: remembered(), picker: async () => { throw new Error('AbortError'); } });
  assert.equal(await closed.choose(), false);
  assert.equal(closed.name, '');
});

test('a browser that will not keep the folder still uses it this visit', async () => {
  const f = folder({ kept: { get: async () => { throw new Error('no storage'); }, put: async () => { throw new Error('no storage'); } }, picker: async () => disk('Games') });
  await f.recall();
  assert.ok(await f.choose());
  assert.ok(f.ready);
});

test('the next visit has the folder at once, or once the browser allows it, or not at all', async () => {
  const visit = async (state, allows) => {
    const f = folder({ kept: remembered({ handle: disk('Games', {}, { state, allows }), had: ['doom2.wad'] }), picker: async () => null });
    await f.recall();
    return f;
  };
  const granted = await visit('granted');
  assert.deepEqual([granted.name, granted.ready, granted.had], ['Games', true, ['doom2.wad']]);
  const asks = await visit('prompt', 'granted');
  assert.deepEqual([asks.name, asks.ready], ['Games', false]);
  assert.ok(await asks.allow());
  assert.ok(asks.ready);
  assert.equal(await (await visit('prompt', 'denied')).allow(), false);
  assert.equal(await (await visit('prompt', 'throws')).allow(), false);
  assert.equal((await visit('denied')).name, '');
  asks.forget();
  assert.deepEqual([asks.name, asks.ready, asks.had], ['', false, []]);
});

test('a download is saved at the folder\'s top, and never over a file of the player\'s', async () => {
  const games = disk('Games', { old: disk('old', { 'MAP.wad': [9] }) });
  const f = folder({ kept: remembered(), picker: async () => games });
  await f.choose();
  assert.equal(await f.add('map.wad', Uint8Array.of(1)), false);
  assert.equal(await f.add('new.wad', Uint8Array.of(1, 2)), true);
  assert.deepEqual((await (await games.entries.get('new.wad').getFile()).bytes), [1, 2]);
});

// [rc4l] The engine's side over a folder the test holds, with what reached its file system and the console.
async function engine(contents) {
  const written = {}, said = [];
  const f = folder({ kept: remembered(), picker: async () => disk('Games', contents) });
  await f.choose();
  const FS = { writeFile: (p, d) => { written[p] = [...d]; }, readFile: () => Uint8Array.of(7) };
  const all = copies();
  return { f, written, said, all, module: forEngine(f, all, FS, (l) => said.push(l)) };
}

test('the engine copies a file out of the folder and is told once it is there', async () => {
  const { module, all, written } = await engine({ 'Brutal.WAD': [1, 2] });
  const id = module.copy('brutal.wad', '/pwads/brutal.wad.part');
  assert.equal(all.state(id), COPY.running);
  await settled();
  assert.equal(all.state(id), COPY.copied);
  assert.deepEqual(written, { '/pwads/brutal.wad.part': [1, 2] });
  const none = module.copy('other.wad', '/x');
  await settled();
  assert.equal(all.state(none), COPY.notThere);
});

test('a copy dropped early writes nothing, and one that cannot be read counts as not there', async () => {
  const { module, all, written, said } = await engine({ 'a.wad': [1], 'bad.wad': { kind: 'file', name: 'bad.wad', getFile: async () => ({ arrayBuffer: async () => { throw new Error('NotReadableError'); } }) } });
  all.drop(module.copy('a.wad', '/a'));
  const bad = module.copy('bad.wad', '/b');
  await settled();
  assert.deepEqual(written, {});
  assert.equal(all.state(bad), COPY.notThere);
  assert.match(said[0], /bad\.wad could not be read from your folder: NotReadableError/);
});

test('a finished download is saved and said so, once, and a folder that refuses says that', async () => {
  const { f, module, said } = await engine({});
  await module.save('/home/web_user/pwads/map.wad');
  await module.save('/home/web_user/pwads/map.wad');
  assert.deepEqual(said, ['Saved map.wad to your folder.']);
  f.add = async () => { throw new Error('NoModificationAllowedError'); };
  await module.save('/home/web_user/pwads/b.wad');
  assert.match(said[1], /b\.wad could not be saved to your folder: NoModificationAllowedError/);
});

test('the record is one entry in IndexedDB, made on first use', async () => {
  const data = new Map();
  let made = 0, breaks = null;
  const later = (o, f) => { setTimeout(() => o[f]()); return o; };
  const idb = {
    open() {
      if (breaks === 'open') return later({ error: new Error('blocked') }, 'onerror');
      const req = { result: {
        createObjectStore: () => { made++; },
        transaction: () => {
          const tx = { error: new Error('full'), objectStore: () => ({ get: (k) => ({ result: data.get(k) }), put: (v, k) => { data.set(k, v); return {}; } }) };
          return later(tx, breaks === 'tx' ? 'onabort' : 'oncomplete');
        } } };
      setTimeout(() => { if (!made) req.onupgradeneeded(); req.onsuccess(); });
      return req;
    },
  };
  const r = record(idb);
  assert.equal(await r.get(), undefined);
  await r.put({ had: [] });
  assert.deepEqual(await r.get(), { had: [] });
  assert.equal(made, 1);
  breaks = 'open';
  await assert.rejects(r.get(), /blocked/);
  breaks = 'tx';
  await assert.rejects(r.get(), /full/);
});
