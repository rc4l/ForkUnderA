import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { createRequire } from 'node:module';

const FuaIwad = createRequire(import.meta.url)('../../../web/iwad.js');
const { find } = createRequire(import.meta.url)('../../../web/folder.js');
const { askedFor, bareName, cannotRun, freedoomAllowed, need, problemWith, sha256, startArgs, touchOnly } = FuaIwad;

const GAME = 'IWAD the right version', OLD = 'IWAD another version';
const sum = (text) => createHash('sha256').update(text).digest('hex');
const LISTS = {
  free: ['freedoom2.wad', 'chex.wad'],
  standIns: { 'doom2.wad': 'freedoom2.wad', 'doom.wad': 'freedoom1.wad' },
  versions: { 'doom2.wad': [sum(GAME)] },
};
const CARRIED = ['fua_core.pk3', 'freedoom2.wad'];

// [rc4l] A file as a browser gives one, and a folder of them as its picker does.
const file = (name, text) => Object.assign(new Blob([text]), { name, kind: 'file', async getFile() { return this; } });
const dir = (name, ...entries) => ({ kind: 'directory', name, async* values() { yield* entries; } });

// [rc4l] The player's folder (folder.js) with its permission and pickers answered by the test.
function givenFolder(handle, { ready = true, had = [], allows = true, picks = null } = {}) {
  return {
    supported: true, ready, had, asked: 0,
    get name() { return handle ? handle.name : ''; },
    find: (n) => find(handle, n),
    async remember(names) { this.had = names; },
    async choose() { if (picks) { handle = picks; this.ready = true; this.had = []; } return !!picks; },
    async allow() { this.asked++; this.ready = allows; return allows; },
    forget() { handle = null; this.ready = false; this.had = []; },
  };
}

// [rc4l] An asker over a store the test can read, or one that refuses to keep anything.
function asking({ asked = 'doom2.wad', freedoom = true, stored = {}, full = false, folder = { ...givenFolder(null), supported: false, name: '' }, touch = false, lists = LISTS, takeIni } = {}) {
  const kept = new Map(Object.entries(stored).map(([name, text]) => [name, { name, data: new TextEncoder().encode(text).buffer }]));
  const store = { get: async (n) => kept.get(n), put: async (f) => { if (full) throw new Error('QuotaExceededError'); kept.set(f.name, f); } };
  const wanted = need(asked, lists, CARRIED, freedoom);
  const asker = FuaIwad.asker({ wanted, versions: lists.versions, store, folder, touch, takeIni });
  let answer = null, changes = 0;
  asker.answered.then((a) => { answer = a; });
  asker.watch(() => { changes++; });
  return { asker, kept, folder, answer: async () => { await null; await null; return answer; }, changes: () => changes };
}

const text = (a) => a.files.map((f) => [f.name, new TextDecoder().decode(f.data)]);

test('an -iwad names a file as the engine reads it, and one in a folder is the engine\'s to find', () => {
  assert.equal(bareName('DOOM2.WAD'), 'doom2.wad');
  assert.equal(bareName('doom2'), 'doom2.wad');
  assert.equal(bareName('./doom2.wad'), 'doom2.wad');
  assert.equal(bareName('/doom2.wad'), 'doom2.wad');
  assert.equal(bareName('/wads/doom2.wad'), '');
  assert.equal(bareName(null), '');
});

test('the address names the game, or after a restart the engine does', () => {
  assert.equal(askedFor('?map=MAP01&iwad=doom2.wad', null), 'doom2.wad');
  assert.equal(askedFor('', null), '');
  assert.equal(askedFor('?iwad=doom2.wad', ['-iwad', 'freedoom2.wad', '-iwad', 'doom2.wad']), 'freedoom2.wad');
  assert.equal(askedFor('?iwad=doom2.wad', ['+map', 'MAP01']), '');
  assert.equal(askedFor('?iwad=tnt.wad', null, { iwad: 'DOOM2' }), 'doom2.wad');
  assert.ok(freedoomAllowed('?iwad=doom2.wad'));
  assert.ok(!freedoomAllowed('?iwad=doom2.wad&freedoom=0'));
  assert.ok(freedoomAllowed('?freedoom=0', { freedoom: true }));
  assert.ok(!freedoomAllowed('', { freedoom: false }));
});

test('a player is asked only for a commercial game the page lacks', () => {
  assert.equal(need('', LISTS, CARRIED, true), null);
  assert.equal(need('freedoom2.wad', LISTS, CARRIED, true), null);
  assert.equal(need('chex.wad', LISTS, CARRIED, true), null, 'a free game starts as it did');
  assert.equal(need('doom2.wad', LISTS, [...CARRIED, 'DOOM2.WAD'], true), null, 'staged with the page');
  assert.deepEqual(need('doom2.wad', LISTS, CARRIED, true), { iwad: 'doom2.wad', names: ['doom2.wad'], why: '', standIn: 'freedoom2.wad' });
});

test('Freedoom stands in where the page allows it, carries it, and it can', () => {
  assert.equal(need('doom2.wad', LISTS, CARRIED, false).standIn, null);
  assert.equal(need('doom.wad', LISTS, CARRIED, true).standIn, null, 'the page carries no Freedoom 1');
  assert.equal(need('doom.wad', LISTS, [...CARRIED, 'freedoom1.wad'], true).standIn, 'freedoom1.wad');
  assert.equal(need('heretic.wad', LISTS, CARRIED, true).standIn, null);
});

test('an expansion needs its game too, unless the page carries that', () => {
  assert.deepEqual(need('hexdd.wad', LISTS, CARRIED, true).names, ['hexen.wad', 'hexdd.wad']);
  assert.deepEqual(need('hexdd.wad', LISTS, [...CARRIED, 'hexen.wad'], true).names, ['hexdd.wad']);
});

test('only a listed version is the game, by any name', () => {
  const wrong = (name, magic, s = '') => problemWith({ name, magic, sum: s }, 'doom2.wad', LISTS.versions);
  assert.equal(wrong('DOOM2.WAD', 'IWAD', sum(GAME)), '');
  assert.equal(wrong('DOOM2 (1).WAD', 'IWAD', sum(GAME)), '');
  assert.equal(wrong('DOOM2.WAD', 'IWAD', sum(OLD)), 'is an incompatible version.');
  assert.equal(wrong('doom.wad', 'IWAD', sum(OLD)), 'is a different game.');
  assert.equal(wrong('mymap.wad', 'PWAD'), 'is a mod, not the game.');
  assert.equal(wrong('doom2.wad', 'PWAD'), 'is a mod, not the game.');
  assert.equal(wrong('IMG_2041.HEIC', '\0\0\0 '), 'isn’t a game file.');
});

test('a game with no listed version is taken by its name', () => {
  const wrong = (name, magic) => problemWith({ name, magic, sum: 'x' }, 'heretic.wad', LISTS.versions);
  assert.equal(wrong('HERETIC.WAD', 'IWAD'), '');
  assert.equal(wrong('hexen.wad', 'IWAD'), 'is a different game.');
  assert.equal(wrong('heretic.wad', 'GIF8'), 'isn’t a game file.');
});

test('a sum reads as the list writes it', async () => {
  assert.equal(await sha256(new TextEncoder().encode(GAME)), sum(GAME));
});

test('the answer comes first in the engine\'s arguments, once', () => {
  const args = ['-file', '/wads/a.wad'];
  assert.equal(startArgs(args, null), args);
  assert.deepEqual(startArgs(args, { iwad: 'doom2.wad' }), ['-iwad', 'doom2.wad', ...args]);
  assert.deepEqual(startArgs(['-iwad', '/wads/doom.wad'], { iwad: 'doom2.wad' }), ['-iwad', 'doom2.wad', '-iwad', '/wads/doom.wad']);
  const restart = ['-IWAD', 'doom2.wad', '+map', 'MAP02'];
  assert.equal(startArgs(restart, { iwad: 'doom2.wad' }), restart);
});

test('a phone is one with a touch screen and no finer pointer', () => {
  const matches = (yes) => (query) => { assert.equal(query, '(any-pointer: fine)'); return yes; };
  assert.ok(touchOnly({ maxTouchPoints: 5 }, matches(false)));
  assert.ok(!touchOnly({ maxTouchPoints: 10 }, matches(true)), 'a laptop with a touch screen');
  assert.ok(!touchOnly({ maxTouchPoints: 0 }, matches(false)));
});

test('a phone that cannot run the game is told what can', () => {
  const told = (userAgent, maxTouchPoints = 5, gpu) => cannotRun({ userAgent, maxTouchPoints, gpu });
  assert.equal(told('Mozilla/5.0 (Android 14; Mobile; rv:140.0) Gecko/140.0 Firefox/140.0').title, 'Open this page in Chrome');
  assert.equal(told('Mozilla/5.0 (iPhone; CPU iPhone OS 18_5 like Mac OS X)').title, 'Update to iOS 26 to play');
  assert.equal(told('Mozilla/5.0 (iPad; CPU OS 18_5 like Mac OS X)').title, 'Update to iPadOS 26 to play');
  assert.match(told('Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7)').text, /this iPad/, 'an iPad that asks for desktop sites');
  assert.equal(told('Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7)', 0), null);
  assert.equal(told('Mozilla/5.0 (X11; Linux x86_64; rv:140.0) Gecko/20100101 Firefox/140.0', 0), null);
  assert.equal(told('Mozilla/5.0 (iPhone; CPU iPhone OS 26_0 like Mac OS X)', 5, {}), null);
});

test('with nothing added the pop-up recommends the file and plays Freedoom', async () => {
  const { asker, answer } = asking();
  assert.equal(await asker.settle(), null);
  assert.deepEqual(asker.view(), {
    title: 'This game recommends doom2.wad',
    text: 'If you don’t have it, or yours is an incompatible version, we’ll use Freedoom.',
    notice: null, over: false, play: 'freedoom',
    zone: { kind: 'drop', title: 'Drag doom2.wad here', buttons: ['file'] },
  });
  assert.deepEqual(asker.soFar(), { iwad: 'freedoom2.wad', files: [] });
  await asker.play();
  assert.deepEqual(await answer(), { iwad: 'freedoom2.wad', files: [] });
});

test('where Freedoom is not allowed the file is needed and nothing plays without it', async () => {
  const { asker, answer } = asking({ freedoom: false });
  const v = asker.view();
  assert.deepEqual([v.title, v.text, v.play], ['This game needs doom2.wad', 'Add your copy to play.', 'wait']);
  assert.equal(asker.soFar(), null);
  await asker.play();
  assert.equal(await answer(), null);
});

test('the right file turns the button green, plays, and is there on the next visit', async () => {
  const { asker, kept, answer, changes } = asking();
  await asker.take([file('DOOM2.WAD', GAME)]);
  assert.equal(changes(), 1);
  assert.equal(asker.view().play, 'ready');
  assert.deepEqual(asker.view().zone, { kind: 'added', done: true, title: 'DOOM2.WAD added', buttons: ['another-file'] });
  assert.deepEqual(text(asker.soFar()), [['doom2.wad', GAME]]);
  await asker.play();
  assert.equal((await answer()).iwad, 'doom2.wad');
  assert.deepEqual(text(await answer()), [['doom2.wad', GAME]]);
  assert.ok(kept.get('doom2.wad').iwad);
  const next = asking({ stored: { 'doom2.wad': GAME } });
  assert.deepEqual(text(await next.asker.settle()), [['doom2.wad', GAME]]);
});

test('a stored file that is another version is not used', async () => {
  const { asker } = asking({ stored: { 'doom2.wad': OLD } });
  assert.equal(await asker.settle(), null);
  assert.equal(asker.view().play, 'freedoom');
});

test('a wrong file is named with what is wrong, and one already added stays', async () => {
  const { asker } = asking();
  await asker.take([file('DOOM2.WAD', OLD)]);
  assert.deepEqual(asker.view().notice, { name: 'DOOM2.WAD', text: 'is an incompatible version.' });
  assert.equal(asker.view().play, 'freedoom');
  await asker.take([file('doom2.wad', GAME)]);
  assert.equal(asker.view().notice, null);
  await asker.take([file('photo.png', 'PNG')]);
  assert.deepEqual([asker.view().notice.text, asker.view().play], ['isn’t a game file.', 'ready']);
  await asker.take([{ name: 'gone.wad', slice() { throw new Error('gone'); } }]);
  assert.equal(asker.view().notice.text, 'couldn’t be read.');
});

test('a browser that keeps nothing says so and still plays', async () => {
  const { asker, answer } = asking({ full: true });
  await asker.take([file('doom2.wad', GAME)]);
  const v = asker.view();
  assert.deepEqual([v.notice, v.text, v.play], [{ name: '', text: 'This browser wouldn’t save your file, so it’ll ask again next time.' }, 'If you don’t have it, or yours is an incompatible version, we’ll use Freedoom.', 'ready']);
  await asker.play();
  assert.equal((await answer()).iwad, 'doom2.wad');
});

test('dragging a file over the page shows where it goes', async () => {
  const { asker, changes } = asking();
  asker.dragging(true);
  asker.dragging(true);
  assert.equal(changes(), 1);
  assert.deepEqual([asker.view().over, asker.view().zone], [true, { kind: 'over', title: 'Drag doom2.wad here' }]);
  await asker.drop([file('doom2.wad', GAME)], find);
  assert.deepEqual([asker.view().over, asker.view().play], [false, 'ready']);
});

test('a dropped file that cannot be read is named, and the page is no longer dragged over', async () => {
  const { asker } = asking();
  asker.dragging(true);
  await asker.drop([{ kind: 'file', name: 'doom2.wad', getFile: async () => { throw new Error('NotReadableError'); } }], find);
  assert.deepEqual([asker.view().over, asker.view().notice], [false, { name: 'doom2.wad', text: 'couldn’t be read.' }]);
});

test('an ini given with the game goes to the settings, and is no wrong file', async () => {
  const inis = [];
  const { asker } = asking({ takeIni: async (f) => f.name.endsWith('.ini') && !!inis.push(f.name) });
  await asker.take([file('zandronum.ini', '[LastRun]')]);
  assert.deepEqual([asker.view().notice, asker.view().play], [null, 'freedoom']);
  await asker.drop([file('zandronum.ini', '[LastRun]'), file('doom2.wad', GAME)], find);
  assert.deepEqual([asker.view().notice, asker.view().play, inis.length], [null, 'ready', 2]);
});

test('a dropped folder is looked through, past a copy that is another version', async () => {
  const { asker, kept } = asking();
  await asker.drop([dir('Saved Games', file('save.zds', 'x'))], find);
  assert.deepEqual(asker.view().notice, { name: 'Saved Games', text: 'has no doom2.wad in it.' });
  await asker.drop([dir('Steam', dir('rerelease', file('doom2.wad', OLD)))], find);
  assert.deepEqual(asker.view().notice, { name: 'doom2.wad', text: 'is an incompatible version.' });
  await asker.drop([dir('Steam', dir('rerelease', file('doom2.wad', OLD)), dir('base', dir('doom2', file('DOOM2.WAD', GAME))))], find);
  assert.deepEqual([asker.view().notice, asker.view().play], [null, 'ready']);
  assert.ok(kept.has('doom2.wad'), 'a dropped folder is not kept, so its file is');
});

test('a folder with the file in it is used where it lies', async () => {
  const folder = givenFolder(null, { ready: false, picks: dir('My Games', file('DOOM2.WAD', GAME)) });
  const { asker, kept, answer } = asking({ folder });
  assert.deepEqual(asker.view().zone.buttons, ['file', 'folder']);
  await asker.chooseFolder();
  assert.deepEqual(asker.view().zone, { kind: 'folder', done: true, title: 'My Games folder', text: 'doom2.wad is in it. Downloads will be saved here too.', buttons: ['another-folder'] });
  assert.deepEqual(folder.had, ['doom2.wad']);
  assert.equal(kept.size, 0);
  await asker.play();
  assert.deepEqual(text(await answer()), [['doom2.wad', GAME]]);
});

test('a folder without it says so and stays for its other WADs, and closing the picker changes nothing', async () => {
  const folder = givenFolder(null, { ready: false, picks: dir('My Games', file('map.wad', 'PWAD')) });
  const { asker, answer } = asking({ folder });
  await asker.chooseFolder();
  const v = asker.view();
  assert.deepEqual(v.notice, { name: 'My Games', text: 'has no doom2.wad in it. Your other WADs still work. Downloads go here too.' });
  assert.deepEqual(v.zone, { kind: 'folder', title: 'My Games folder', text: 'Your other WADs still work. Downloads go here too.', buttons: ['file', 'another-folder'] });
  await asker.play();
  assert.equal((await answer()).iwad, 'freedoom2.wad');
  const closed = asking({ folder: givenFolder(null, { ready: false }) });
  await closed.asker.chooseFolder();
  assert.equal(closed.changes(), 0);
});

test('choosing another folder drops the file the last one gave', async () => {
  const folder = givenFolder(dir('Old', file('doom2.wad', GAME)), { picks: dir('Empty') });
  const { asker } = asking({ folder });
  assert.equal(asker.view().play, 'freedoom');
  assert.ok(await asker.settle());
  await asker.chooseFolder();
  assert.equal(asker.view().play, 'freedoom');
});

test('on the next visit a folder the browser still allows starts the game with nothing shown', async () => {
  const { asker } = asking({ folder: givenFolder(dir('My Games', file('doom2.wad', GAME)), { had: ['doom2.wad'] }) });
  assert.deepEqual(text(await asker.settle()), [['doom2.wad', GAME]]);
});

test('a folder the browser asks about again plays once allowed', async () => {
  const folder = givenFolder(dir('My Games', file('doom2.wad', GAME)), { ready: false, had: ['doom2.wad'] });
  const { asker, answer } = asking({ folder });
  assert.equal(await asker.settle(), null);
  const v = asker.view();
  assert.deepEqual([v.text, v.play, v.zone.text], ['', 'ready', 'Your browser may ask to open it again.']);
  await asker.play();
  assert.equal(folder.asked, 1);
  assert.deepEqual(text(await answer()), [['doom2.wad', GAME]]);
});

test('a folder that lost the file, or that the browser refuses, leaves the pop-up up', async () => {
  const lost = asking({ folder: givenFolder(dir('My Games'), { ready: false, had: ['doom2.wad'] }) });
  await lost.asker.play();
  assert.equal(await lost.answer(), null);
  assert.deepEqual([lost.asker.view().notice.text, lost.asker.view().play], ['has no doom2.wad in it. Your other WADs still work. Downloads go here too.', 'freedoom']);
  const refused = asking({ folder: givenFolder(dir('My Games'), { ready: false, had: ['doom2.wad'], allows: false }) });
  await refused.asker.play();
  assert.equal(await refused.answer(), null);
  assert.equal(refused.asker.view().zone.kind, 'drop');
});

test('playing Freedoom still asks for the folder shown, and a file added by hand does not', async () => {
  const folder = givenFolder(dir('My Games'), { ready: false });
  const { asker, answer } = asking({ folder });
  assert.equal(asker.view().zone.text, 'Your browser may ask to open it again.');
  await asker.play();
  assert.deepEqual([folder.asked, (await answer()).iwad], [1, 'freedoom2.wad']);
  const other = givenFolder(dir('My Games'), { ready: false });
  const by = asking({ folder: other });
  await by.asker.take([file('doom2.wad', GAME)]);
  await by.asker.play();
  assert.deepEqual([other.asked, (await by.answer()).iwad], [0, 'doom2.wad']);
});

test('an expansion takes both files, together or one at a time', async () => {
  const { asker, answer } = asking({ asked: 'hexdd.wad' });
  const v = asker.view();
  assert.deepEqual([v.title, v.play], ['This game needs two files', 'wait']);
  assert.match(v.text, /needs both\. Drag them in together/);
  await asker.take([file('HEXEN.WAD', 'IWAD hexen')]);
  assert.deepEqual(asker.view().zone, { kind: 'list', items: [{ name: 'hexen.wad', added: true }, { name: 'hexdd.wad', added: false }] });
  await asker.take([file('doom.wad', 'IWAD')]);
  assert.equal(asker.view().notice.text, 'is a different game.');
  await asker.drop([dir('Hexen', file('readme.txt', 'x'))], find);
  assert.equal(asker.view().notice.text, 'has no hexdd.wad in it.');
  await asker.take([file('hexdd.wad', 'IWAD deathkings')]);
  await asker.play();
  assert.deepEqual([(await answer()).iwad, text(await answer())], ['hexdd.wad', [['hexen.wad', 'IWAD hexen'], ['hexdd.wad', 'IWAD deathkings']]]);
  const both = asking({ asked: 'hexdd.wad' });
  await both.asker.take([file('notes.txt', 'text'), file('hexen.wad', 'IWAD 1'), file('hexen.wad', 'IWAD 2'), file('hexdd.wad', 'IWAD 3')]);
  assert.deepEqual([both.asker.view().notice, both.asker.view().play], [null, 'ready']);
});

test('a phone is given buttons and no place to drag', async () => {
  const { asker } = asking({ touch: true });
  assert.deepEqual(asker.view().zone, { kind: 'touch', buttons: ['file'] });
  await asker.take([file('IMG_2041.HEIC', 'ftyp')]);
  assert.deepEqual([asker.view().text, asker.view().notice.name], ['If you don’t have it, or yours is an incompatible version, we’ll use Freedoom.', 'IMG_2041.HEIC']);
  assert.doesNotMatch(asking({ asked: 'hexdd.wad', touch: true }).asker.view().text, /Drag/);
});
