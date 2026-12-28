import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import { fileURLToPath } from 'node:url';
import { createRequire } from 'node:module';

const FILE = fileURLToPath(new URL('../../../src/zandronum/src/features/openal-sound/webqueue.js', import.meta.url));
const { ComputeBufferOffset, correct, LOOKAHEAD } = createRequire(import.meta.url)(FILE);

const PLAYING = 0x1012, STOPPED = 0x1014, STATIC = 0x1028, STREAMING = 0x1029;

// [rc4l] Emscripten's own reading of a playing source: the time since its buffer was last started, and nothing for one that ended.
function fakeAL(clock) {
  return {
    QUEUE_LOOKAHEAD: 0.1,
    updateSourceTime(src) {
      if (src.state !== PLAYING) return clock.now;
      if (clock.now >= src.ends) { src.state = STOPPED; src.bufOffset = 0; src.audioQueue.length = 0; }
      else if (src.audioQueue[0]) src.bufOffset = clock.now - src.audioQueue[0]._startTime;
      return clock.now;
    },
  };
}

const source = (more) => ({ state: PLAYING, type: STATIC, looping: false, bufOffset: 0, ends: 100, audioQueue: [], ...more });

test('a resumed buffer is as far in as it was, plus the time since', () => {
  assert.equal(ComputeBufferOffset(0.5, 1.25, false), 1.75);
  assert.equal(ComputeBufferOffset(0.5, 0, false), 0.5);
});

test('a static loop already counts from its start', () => {
  assert.equal(ComputeBufferOffset(0.5, 1.25, true), 0.5);
});

// [rc4l] A sound paused at 1 s and again half a second later resumed at 0.5 s, and lost another second at each pause after that.
test('a second pause keeps the place the sound had reached', () => {
  const clock = { now: 11 }, al = fakeAL(clock);
  correct(al);
  const src = source({ audioQueue: [{ _startTime: 10, _startOffset: 0 }] });
  assert.equal(al.updateSourceTime(src), 11);
  assert.equal(src.bufOffset, 1);
  src.audioQueue = [{ _startTime: 20, _startOffset: src.bufOffset }];
  clock.now = 20.5;
  al.updateSourceTime(src);
  assert.equal(src.bufOffset, 1.5);
});

test('a music buffer is corrected as a sound is', () => {
  const al = fakeAL({ now: 20.5 });
  correct(al);
  const src = source({ type: STREAMING, looping: true, audioQueue: [{ _startTime: 20, _startOffset: 0.25 }] });
  al.updateSourceTime(src);
  assert.equal(src.bufOffset, 0.75);
});

test('a source that is paused, ended or not yet scheduled is left as it was', () => {
  const al = fakeAL({ now: 20.5 });
  correct(al);
  for (const src of [
    source({ state: STOPPED, bufOffset: 3, audioQueue: [{ _startTime: 20, _startOffset: 1 }] }),
    source({ bufOffset: 3 }),
  ]) {
    al.updateSourceTime(src);
    assert.equal(src.bufOffset, 3);
  }
  const ended = source({ ends: 20, audioQueue: [{ _startTime: 19, _startOffset: 1 }] });
  al.updateSourceTime(ended);
  assert.equal(ended.bufOffset, 0);
});

// [rc4l] The page's own way in: the file runs inside the engine's module, whose AL it corrects.
test('linked into the engine, it corrects the AL there', () => {
  const AL = fakeAL({ now: 0 });
  const before = AL.updateSourceTime;
  vm.runInNewContext(fs.readFileSync(FILE, 'utf8'), { AL });
  assert.notEqual(AL.updateSourceTime, before);
  assert.equal(AL.QUEUE_LOOKAHEAD, LOOKAHEAD);
});
