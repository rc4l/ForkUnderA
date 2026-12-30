import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';

const { COPY, copies } = createRequire(import.meta.url)('../../../web/copies.js');
const settled = () => new Promise((r) => setTimeout(r));

test('a copy is followed to its end, which is told once', async () => {
  const all = copies();
  let end;
  const id = all.start((copy) => { copy.at = 3; copy.total = 9; return new Promise((r) => { end = r; }); });
  assert.deepEqual([all.state(id), all.at(id), all.total(id)], [COPY.running, 3, 9]);
  end(COPY.copied);
  await settled();
  assert.equal(all.state(id), COPY.copied);
  assert.deepEqual([all.state(id), all.at(id), all.total(id)], [COPY.notThere, 0, -1]);
});

test('a dropped copy is told to stop, and dropping it again changes nothing', async () => {
  const all = copies();
  let given;
  const id = all.start((copy) => { given = copy; return new Promise(() => {}); });
  const other = all.start(async () => COPY.failed);
  all.drop(id);
  all.drop(id);
  await settled();
  assert.ok(given.dropped && given.signal.aborted);
  assert.equal(all.state(id), COPY.notThere);
  assert.equal(all.state(other), COPY.failed);
});
