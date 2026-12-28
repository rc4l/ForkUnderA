import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const { read, filesFor, argsFor } = createRequire(import.meta.url)('../../../web/experience.js');

const EXPERIENCE = {
  name: 'Rocket Jumping Extreme', connect: '203.0.113.5:10666', iwad: 'doom2.wad', freedoom: true,
  files: [{ name: 'music.pk3', url: '/wads/music.pk3', size: 2 }, { name: 'jump.wad', url: '/wads/jump.wad', size: 3 }],
};

test('a page made for an experience reads it, and the ordinary page has none', () => {
  const page = (el) => ({ getElementById: (id) => (id === 'experience' ? el : null) });
  assert.deepEqual(read(page({ textContent: JSON.stringify(EXPERIENCE) })), EXPERIENCE);
  assert.equal(read(page(null)), null);
});

test('an experience starts on its game and files in order, joining its server as a link does', () => {
  assert.deepEqual(argsFor(EXPERIENCE), ['-iwad', 'doom2.wad', '-file', '/music.pk3', '/jump.wad', '-connect', '203.0.113.5:10666', '-joinlink', 'Rocket Jumping Extreme']);
  assert.deepEqual(argsFor({ ...EXPERIENCE, files: [] }), ['-iwad', 'doom2.wad', '-connect', '203.0.113.5:10666', '-joinlink', 'Rocket Jumping Extreme']);
});

test('every file is fetched for a link, and after a restart only those it still loads', () => {
  assert.deepEqual(filesFor(EXPERIENCE, null), EXPERIENCE.files);
  assert.deepEqual(filesFor(EXPERIENCE, ['-iwad', 'freedoom2.wad', '-file', './jump.wad']), [EXPERIENCE.files[1]]);
  assert.deepEqual(filesFor(EXPERIENCE, ['+map', 'MAP01']), []);
  assert.deepEqual(filesFor(null, null), []);
});
