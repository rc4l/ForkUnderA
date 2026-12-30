import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const { COPY, copies } = require('../../../web/copies.js');
const { site } = require('../../../web/site.js');

// [rc4l] The page's site answering one way, with what was asked of it, what reached the engine's file system and what the console was told.
function page(answer, { idleMs } = {}) {
  const asked = [], said = [], files = {}, all = copies();
  const FS = {
    open: (path) => { files[path] = { bytes: [], open: true }; return files[path]; },
    write: (file, bytes, from, length) => { file.bytes.push(...bytes.subarray(from, from + length)); },
    close: (file) => { file.open = false; },
  };
  const fetch = async (url, options) => { asked.push([url, options.cache]); return answer(options.signal); };
  const start = site({ copies: all, FS, fetch, idleMs, log: (l) => said.push(l), location: { host: 'play.example', origin: 'https://play.example' } });
  const ended = async (id) => {
    for (;;) {
      const state = all.state(id);
      if (state !== COPY.running) return state;
      await new Promise((r) => setTimeout(r, 1));
    }
  };
  return { all, asked, said, files, start, ended };
}
const pieces = (list, headers = {}, status = 200) => () => new Response(new ReadableStream({
  start(to) { for (const p of list) to.enqueue(Uint8Array.from(p)); to.close(); },
}), { status, headers });

test('a WAD on the page\'s site is written where the engine asked, over the page\'s own scheme', async () => {
  const p = page(pieces([[1, 2], [3]], { 'content-length': '3' }));
  assert.equal(await p.ended(p.start('http://play.example/wads/My%20Map.wad?v=1', '/pwads/my.part', 100)), COPY.copied);
  assert.deepEqual(p.asked, [['https://play.example/wads/My%20Map.wad?v=1', 'no-cache']]);
  assert.deepEqual(p.files, { '/pwads/my.part': { bytes: [1, 2, 3], open: false } });
  assert.deepEqual(p.said, []);
});

test('any other address is left to the engine', () => {
  const p = page(pieces([]));
  for (const url of ['https://elsewhere.example/a.wad', 'http://[2001:db8::1]:10666/a.wad', 'http://play.example:10666/a.wad', 'not an address']) assert.equal(p.start(url, '/a', 0), 0);
  assert.deepEqual(p.asked, []);
});

test('its progress is there to follow, with no total when the answer is compressed or gives none', async () => {
  const stuck = (headers) => (signal) => new Response(new ReadableStream({
    start(to) { to.enqueue(Uint8Array.of(1, 2)); signal.addEventListener('abort', () => to.error(signal.reason)); },
  }), { headers });
  for (const [headers, total] of [[{ 'content-length': '9' }, 9], [{ 'content-length': '9', 'content-encoding': 'gzip' }, -1], [{}, -1]]) {
    const p = page(stuck(headers));
    const id = p.start('https://play.example/a.wad', '/a', 0);
    while (p.all.at(id) === 0) await new Promise((r) => setTimeout(r, 1));
    assert.deepEqual([p.all.state(id), p.all.at(id), p.all.total(id)], [COPY.running, 2, total]);
    p.all.drop(id);
    await new Promise((r) => setTimeout(r, 5));
    assert.equal(p.files['/a'].open, false);
    assert.deepEqual(p.said, []);
  }
});

test('a site without the file, or answering with a page of its own, does not have it', async () => {
  for (const answer of [pieces([], {}, 404), pieces([], {}, 410), pieces([[60]], { 'content-type': 'text/html; charset=utf-8' })]) {
    const p = page(answer);
    assert.equal(await p.ended(p.start('https://play.example/a.wad', '/a', 0)), COPY.notThere);
    assert.deepEqual([p.files, p.said], [{}, []]);
  }
});

test('a file past the size asked for is refused, by its length or once that much has come', async () => {
  const told = page(pieces([[1, 2, 3]], { 'content-length': '3' })), untold = page(pieces([[1, 2], [3]]));
  assert.equal(await told.ended(told.start('https://play.example/a.wad', '/a', 2)), COPY.tooLarge);
  assert.deepEqual(told.files, {});
  assert.equal(await untold.ended(untold.start('https://play.example/a.wad', '/a', 2)), COPY.tooLarge);
  assert.deepEqual(untold.files['/a'], { bytes: [1, 2], open: false });
});

test('a fetch that fails or goes quiet says why and leaves the next source to try', async () => {
  const quiet = (signal) => new Promise((ok, no) => signal.addEventListener('abort', () => no(signal.reason)));
  for (const [answer, why] of [[pieces([], {}, 503), /a\.wad could not be fetched from this site: the site answered 503/], [() => { throw 'offline'; }, /: offline/], [quiet, /: nothing arrived for too long/]]) {
    const p = page(answer, { idleMs: 20 });
    assert.equal(await p.ended(p.start('https://play.example/wads/a.wad', '/a', 0)), COPY.failed);
    assert.match(p.said[0], why);
  }
});
