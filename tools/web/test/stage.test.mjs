import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { engineData, headCommit, iwadLists, manifest, pinSource, stage } from '../stage.mjs';
import { scratch } from './scratch.mjs';

test('the engine data is every pk3 in the build directory, in name order', () => {
  const dir = scratch();
  for (const f of ['zz.pk3', 'fua_core_k.PK3', 'forkundera.js', 'notes.txt']) fs.writeFileSync(path.join(dir, f), 'x');
  assert.deepEqual(engineData(dir).map((f) => path.basename(f)), ['fua_core_k.PK3', 'zz.pk3']);
});

test('the manifest names each file with its size', () => {
  const dir = scratch();
  fs.writeFileSync(path.join(dir, 'a.pk3'), 'abc');
  assert.deepEqual(manifest([path.join(dir, 'a.pk3')]), [{ name: 'a.pk3', size: 3 }]);
});

test('staging copies the module, the page and the data, with Freedoom and its licence', () => {
  const build = scratch(), out = path.join(scratch(), 'dist'), page = scratch(), freedoom = scratch();
  fs.writeFileSync(path.join(build, 'forkundera.js'), 'js');
  fs.writeFileSync(path.join(build, 'forkundera.wasm'), 'wasm');
  fs.writeFileSync(path.join(build, 'fua_core_k.pk3'), 'core');
  fs.writeFileSync(path.join(page, 'index.html'), '<p>');
  fs.writeFileSync(path.join(freedoom, 'freedoom2.wad'), 'iwad');
  fs.writeFileSync(path.join(freedoom, 'License.txt'), 'bsd');
  assert.deepEqual(stage({ buildDir: build, outDir: out, pageDir: page, freedoomDir: freedoom }), ['fua_core_k.pk3', 'freedoom2.wad']);
  assert.equal(fs.readFileSync(path.join(out, 'forkundera.wasm'), 'utf8'), 'wasm');
  assert.equal(fs.readFileSync(path.join(out, 'index.html'), 'utf8'), '<p>');
  assert.ok(fs.statSync(path.join(out, 'logo.png')).size > 0);
  assert.equal(fs.readFileSync(path.join(out, 'data', 'freedoom-license.txt'), 'utf8'), 'bsd');
  assert.deepEqual(JSON.parse(fs.readFileSync(path.join(out, 'data', 'files.json'), 'utf8')),
    [{ name: 'fua_core_k.pk3', size: 4 }, { name: 'freedoom2.wad', size: 4 }]);
  const iwads = JSON.parse(fs.readFileSync(path.join(out, 'data', 'iwads.json'), 'utf8'));
  assert.ok(iwads.free.includes('freedoom2.wad') && !iwads.free.includes('doom2.wad'));
  assert.equal(iwads.standIns['doom2.wad'], 'freedoom2.wad');
  assert.ok(iwads.versions['doom2.wad'].length > 0);
});

test('the lists of IWADs are read past their comments, and a version is a SHA-256', () => {
  const config = scratch();
  const sum = 'ab'.repeat(32), other = 'cd'.repeat(32);
  fs.writeFileSync(path.join(config, 'iwadallowlist.txt'), `# name | sum\r\nfree.wad | ${sum} | 1\r\nfree.wad  | ${other} | 2\r\n\r\nother.wad | - | none\r\n`);
  fs.writeFileSync(path.join(config, 'iwadsubstitutes.txt'), '# a b\ngame.wad   free.wad   The Game\n');
  fs.writeFileSync(path.join(config, 'iwadversions.txt'), `# x\ngame.wad | ${sum} | 1.0\ngame.wad | ${other} | 1.1\n`);
  assert.deepEqual(iwadLists(config), { free: ['free.wad', 'other.wad'], standIns: { 'game.wad': 'free.wad' }, versions: { 'game.wad': [sum, other] } });
  fs.writeFileSync(path.join(config, 'iwadversions.txt'), 'game.wad | abc | short\n');
  assert.throws(() => iwadLists(config), /game\.wad needs a SHA-256, not "abc"/);
});

test('staging without a build says to build first', () => {
  assert.throws(() => stage({ buildDir: scratch(), outDir: scratch(), pageDir: scratch(), freedoomDir: scratch() }), /build first/);
});

test('staging adds the wads it is given to the data and its manifest', () => {
  const build = scratch(), out = path.join(scratch(), 'dist'), page = scratch(), freedoom = scratch(), extra = scratch();
  for (const [dir, f] of [[build, 'forkundera.js'], [build, 'forkundera.wasm'], [freedoom, 'freedoom2.wad'], [freedoom, 'License.txt'], [extra, 'doom2.wad']]) fs.writeFileSync(path.join(dir, f), 'x');
  const staged = stage({ buildDir: build, outDir: out, pageDir: page, freedoomDir: freedoom, wads: [path.join(extra, 'doom2.wad')] });
  assert.deepEqual(staged, ['freedoom2.wad', 'doom2.wad']);
  assert.deepEqual(JSON.parse(fs.readFileSync(path.join(out, 'data', 'files.json'), 'utf8')).map((f) => f.name), ['freedoom2.wad', 'doom2.wad']);
});

test('the Source link moves to the commit, and only that link', () => {
  const html = '<a href="https://github.com/rc4l/ForkUnderA/tree/main">Source</a><a href="https://github.com/rc4l/ForkUnderA/blob/main/LICENSE.txt">License</a>';
  assert.equal(pinSource(html, 'abc'), '<a href="https://github.com/rc4l/ForkUnderA/tree/abc">Source</a><a href="https://github.com/rc4l/ForkUnderA/blob/main/LICENSE.txt">License</a>');
});

test('a stage given a commit writes it into its page, and one without leaves the page as it was', () => {
  const build = scratch(), page = scratch(), freedoom = scratch();
  fs.writeFileSync(path.join(build, 'forkundera.js'), 'js');
  fs.writeFileSync(path.join(build, 'forkundera.wasm'), 'wasm');
  fs.writeFileSync(path.join(page, 'index.html'), 'https://github.com/rc4l/ForkUnderA/tree/main');
  fs.writeFileSync(path.join(freedoom, 'freedoom2.wad'), 'iwad');
  fs.writeFileSync(path.join(freedoom, 'License.txt'), 'bsd');
  const staged = (commit) => {
    const out = path.join(scratch(), 'dist');
    stage({ buildDir: build, outDir: out, pageDir: page, freedoomDir: freedoom, commit });
    return fs.readFileSync(path.join(out, 'index.html'), 'utf8');
  };
  assert.equal(staged('abc'), 'https://github.com/rc4l/ForkUnderA/tree/abc');
  assert.equal(staged(null), 'https://github.com/rc4l/ForkUnderA/tree/main');
});

test('the head commit is a full hash in a checkout, and null outside one', () => {
  assert.match(headCommit(path.resolve(import.meta.dirname)), /^[0-9a-f]{40}$/);
  assert.equal(headCommit(path.join(scratch(), 'nowhere')), null);
});
