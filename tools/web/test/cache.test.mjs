import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const { queryArgs, wanted, disk, sizeText, cache } = createRequire(import.meta.url)('../../../web/cache.js');

const bytes = (text) => new TextEncoder().encode(text);

// [rc4l] The engine's file system as Emscripten gives it, holding files by path.
function fakeFS(files) {
  return {
    files,
    analyzePath: (path) => ({ exists: path in files }),
    readdir: (dir) => ['.', '..', ...Object.keys(files).filter((p) => p.lastIndexOf('/') === dir.length - 1).map((p) => p.slice(1))],
    stat: (path) => ({ size: files[path].length }),
    readFile: (path) => files[path],
  };
}

// [rc4l] A page started on args, with what it saved in saved and its timers held until tick.
function page(args, { files = {}, answer = null, refuse = '' } = {}) {
  const FS = fakeFS(files), saved = [], said = [], timers = [];
  const at = { FS, answer };
  const pop = cache({
    list: () => wanted(args, at.answer), on: disk(() => at.FS), log: (text) => said.push(text), wait: (f) => timers.push(f),
    saveFile: (blob, name) => { if (name === refuse) throw new Error('no'); saved.push([name, blob]); },
  });
  let changes = 0;
  pop.watch(() => { changes++; });
  const tick = () => { for (const f of timers.splice(0)) f(); };
  const settle = () => { while (timers.length) tick(); };
  return { pop, at, saved, said, tick, settle, names: () => saved.map(([name]) => name), states: () => pop.view().rows.map((r) => `${r.name} ${r.state}`), changes: () => changes };
}

const LINK = ['-iwad', 'doom2.wad', '-file', '/music.pk3', '/jump.wad', '-connect', '203.0.113.5:10666'];
const downloads = () => [{ name: 'fua_core.pk3', size: 9, at: 0 }, { name: 'freedoom2.wad', size: 28787748, at: 0 }, { name: 'music.pk3', size: 4, at: 0 }, { name: 'jump.wad', size: 2000000, at: 0 }];

test('the page\'s address names files as the engine reads it', () => {
  assert.deepEqual(queryArgs('?iwad=doom2.wad&file=/a.wad,/b%20c.pk3&map=MAP01'), ['-iwad', 'doom2.wad', '-file', '/a.wad', '/b c.pk3']);
  assert.deepEqual(queryArgs('?args=-file+/x.wad+%2Bmap+MAP02&iwad=&constructor=1'), ['-file', '/x.wad', '+map', 'MAP02']);
  assert.deepEqual(queryArgs(''), []);
});

test('the game comes first and then its files, each once', () => {
  const at = (args, answer = null) => wanted(args, answer).map((f) => f.at);
  assert.deepEqual(at(LINK), ['doom2.wad', '/music.pk3', '/jump.wad']);
  assert.deepEqual(at(['-iwad', 'doom2', '-file', '/A.wad', './a.wad']), ['doom2.wad', '/A.wad']);
  assert.deepEqual(at(['-iwad', '/wads/mine.wad']), ['/wads/mine.wad']);
  assert.deepEqual(at([]), ['freedoom2.wad']);
  assert.deepEqual(at(LINK, { iwad: 'freedoom2.wad', files: [] }), ['freedoom2.wad', '/music.pk3', '/jump.wad']);
  const own = { iwad: 'doom2.wad', files: [{ name: 'doom2.wad', data: bytes('mine').buffer }] };
  assert.deepEqual(wanted(LINK, own)[0], { at: 'doom2.wad', data: own.files[0].data });
});

test('a file is found by its path, or at the root in any case', () => {
  let FS = null;
  const { find, read } = disk(() => FS);
  assert.equal(find('/a.wad'), null);
  FS = fakeFS({ '/SSN_GAME.wad': bytes('game'), '/home/web_user/pwads/map.wad': bytes('map') });
  assert.deepEqual(find('ssn_game.wad'), { path: '/SSN_GAME.wad', size: 4 });
  assert.deepEqual(find('/home/web_user/pwads/map.wad'), { path: '/home/web_user/pwads/map.wad', size: 3 });
  assert.equal(find('./gone.wad'), null);
  assert.equal(read('/SSN_GAME.wad').length, 4);
});

test('sizes read as a player reads them', () => {
  assert.deepEqual([28787748, 1000000, 136900, 12].map(sizeText), ['28.8 MB', '1.0 MB', '137 KB', '1 KB']);
});

test('names show at once, sizes with the list, and a file the page never has is left out', () => {
  const { pop, states } = page(['-iwad', 'freedoom2.wad', '-file', '/music.pk3', '/gone.wad']);
  assert.deepEqual(states(), ['freedoom2.wad coming', 'music.pk3 coming', 'gone.wad coming']);
  assert.equal(pop.view().total, '');
  pop.coming(downloads());
  assert.deepEqual(pop.view().rows.map((r) => [r.name, r.size, r.part]), [['freedoom2.wad', '28.8 MB', 0], ['music.pk3', '1 KB', 0]]);
  assert.equal(pop.view().total, '28.8 MB');
});

test('with the game still to be given and no other file there is nothing to save', () => {
  const { pop } = page(['-iwad', 'doom2.wad']);
  pop.coming(downloads());
  assert.deepEqual(pop.view(), { rows: [], total: '', ready: false });
});

test('a file asked for on its way is saved once it is here', async () => {
  const { pop, at, saved, names, states, settle, changes } = page(['-iwad', 'freedoom2.wad', '-file', '/music.pk3']);
  const list = downloads();
  pop.coming(list);
  pop.ask(['music.pk3']);
  assert.deepEqual(states(), ['freedoom2.wad coming', 'music.pk3 asked']);
  list[2].at = 2;
  const before = changes();
  pop.step();
  assert.equal(changes(), before + 1);
  assert.equal(pop.view().rows[1].part, 0.5);
  at.FS.files['/music.pk3'] = bytes('song');
  pop.arrived();
  settle();
  assert.deepEqual(names(), ['music.pk3']);
  assert.equal(await saved[0][1].text(), 'song');
  assert.deepEqual(states(), ['freedoom2.wad coming', 'music.pk3 saved']);
});

test('the player\'s own game is given back before the engine has it, and after', async () => {
  const { pop, at, saved, settle } = page(LINK, { answer: { iwad: 'doom2.wad', files: [{ name: 'doom2.wad', data: bytes('mine').buffer }] } });
  pop.coming(downloads());
  assert.deepEqual(pop.view().rows[0], { id: 'doom2.wad', name: 'doom2.wad', part: 1, size: '1 KB', state: 'here' });
  pop.ask(['doom2.wad']);
  settle();
  at.FS.files['/doom2.wad'] = bytes('ours');
  pop.ask(['doom2.wad']);
  settle();
  assert.deepEqual(await Promise.all(saved.map(([, blob]) => blob.text())), ['mine', 'ours']);
});

test('all of them are saved one at a time, each once, and the button waits for another visit', () => {
  const { pop, names, states, tick, settle } = page(LINK, { files: { '/doom2.wad': bytes('a'), '/music.pk3': bytes('b'), '/jump.wad': bytes('c') } });
  pop.ask(['music.pk3']);
  pop.all();
  assert.deepEqual(names(), ['music.pk3']);
  tick();
  assert.deepEqual(names(), ['music.pk3', 'doom2.wad']);
  settle();
  assert.deepEqual(names(), ['music.pk3', 'doom2.wad', 'jump.wad']);
  assert.deepEqual(states(), ['doom2.wad saved', 'music.pk3 saved', 'jump.wad saved']);
  assert.equal(pop.view().ready, false);
  pop.open();
  assert.deepEqual(states(), ['doom2.wad here', 'music.pk3 here', 'jump.wad here']);
  assert.equal(pop.view().ready, true);
});

test('what is still on its way stays asked for when the pop-up is opened again', () => {
  const { pop, states } = page(['-iwad', 'freedoom2.wad']);
  pop.coming(downloads());
  pop.all();
  pop.open();
  assert.deepEqual(states(), ['freedoom2.wad asked']);
});

test('one that cannot be saved says so and holds nothing up', () => {
  const { pop, names, said, states, settle } = page(LINK, { refuse: 'doom2.wad', files: { '/doom2.wad': bytes('a'), '/music.pk3': bytes('b'), '/jump.wad': bytes('c') } });
  pop.all();
  settle();
  assert.deepEqual(names(), ['music.pk3', 'jump.wad']);
  assert.deepEqual(said, ['doom2.wad could not be saved: no']);
  assert.deepEqual(states(), ['doom2.wad here', 'music.pk3 saved', 'jump.wad saved']);
});
