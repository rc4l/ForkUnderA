import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const FuaData = createRequire(import.meta.url)('../../../web/data.js');

// [rc4l] A server with files.json and each file, sent in the pieces given, or failing with status for a name it lacks.
function fakeFetch(files) {
  return async (url) => {
    if (url === 'data/files.json') return { json: async () => Object.entries(files).map(([name, pieces]) => ({ name, size: pieces.flat().length })) };
    const pieces = files[url.slice('data/'.length)];
    if (!pieces) return { ok: false, status: 404 };
    let i = 0;
    return { ok: true, body: { getReader: () => ({ read: async () => (i < pieces.length ? { done: false, value: Uint8Array.from(pieces[i++]) } : { done: true }) }) } };
  };
}

test('every listed file is written at the root, with the whole download followed', async () => {
  const written = {}, progress = [];
  const FS = { writeFile: (p, bytes) => { written[p] = [...bytes]; } };
  const fetch = fakeFetch({ 'a.pk3': [[1, 2], [3]], 'b.wad': [[4]] }), files = await FuaData.listed({ fetch }), here = [];
  assert.deepEqual(files, [{ name: 'a.pk3', size: 3, at: 0 }, { name: 'b.wad', size: 1, at: 0 }]);
  await FuaData.fetchAll({ FS, files, fetch, onProgress: (n, f) => { progress.push([n, f]); here.push(files.map((x) => x.at)); }, onFile: (n) => here.push(n) });
  assert.deepEqual(written, { '/a.pk3': [1, 2, 3], '/b.wad': [4] });
  assert.deepEqual(progress, [['a.pk3', 0.5], ['a.pk3', 0.75], ['b.wad', 1]]);
  assert.deepEqual(here, [[2, 0], [3, 0], 'a.pk3', [3, 1], 'b.wad']);
});

test('files from elsewhere follow the page\'s own, from their own addresses, in the same download', async () => {
  const written = {}, progress = [];
  const page = fakeFetch({ 'a.pk3': [[1, 2]] }), elsewhere = fakeFetch({ 'map.wad': [[3, 4]] });
  await FuaData.fetchAll({
    FS: { writeFile: (p, bytes) => { written[p] = [...bytes]; } },
    files: FuaData.listed({ fetch: page, more: [{ name: 'map.wad', url: '/wads/map.wad', size: 2 }] }),
    fetch: (url) => (url === '/wads/map.wad' ? elsewhere('data/map.wad') : page(url)),
    onProgress: (n, f) => progress.push([n, f]),
  });
  assert.deepEqual(written, { '/a.pk3': [1, 2], '/map.wad': [3, 4] });
  assert.deepEqual(progress, [['a.pk3', 0.5], ['map.wad', 1]]);
});

test('a file the server lacks stops the load and names it', async () => {
  const fetch = fakeFetch({ 'a.pk3': [[1]] });
  const missing = async (url) => (url === 'data/files.json' ? { json: async () => [{ name: 'gone.wad', size: 1 }] } : fetch(url));
  await assert.rejects(FuaData.fetchAll({ FS: { writeFile() {} }, files: FuaData.listed({ fetch: missing }), fetch: missing }), /Could not fetch gone.wad \(404\)/);
});
