import { test } from "node:test";
import assert from "node:assert/strict";
import { crc32 } from "node:zlib";
import { judgeHeldStreams, buildClientRandomWad, DECORATE, ANIMDEFS } from "../scenarios/clientrandom.mjs";

const dump = (leveltime, rngs) => ({ leveltime, rngs });

test("a held tic whose streams all stay put passes", () => {
  const rngs = [{ c: 5, i: 3, u: 9 }, { c: 0, i: 1, u: 2 }];
  assert.deepEqual(judgeHeldStreams(dump(20, rngs), dump(20, rngs)), []);
});

test("a stream that moves while held is named, a known one by its name and a nameless one as such", () => {
  const torch = crc32("TorchFlicker") | 0;
  const faults = judgeHeldStreams(dump(20, [{ c: torch, i: 3, u: 9 }, { c: 0, i: 1, u: 2 }, { c: 77, i: 0, u: 0 }]),
    dump(20, [{ c: torch, i: 4, u: 9 }, { c: 0, i: 1, u: 3 }, { c: 77, i: 0, u: 0 }]));
  assert.equal(faults.length, 1);
  assert.match(faults[0], /^TorchFlicker, a nameless stream moved/);
});

test("an unknown named stream that moves is named by its CRC", () => {
  assert.match(judgeHeldStreams(dump(20, [{ c: 77, i: 0, u: 0 }]), dump(20, [{ c: 77, i: 1, u: 0 }]))[0], /^crc 77 moved/);
});

test("a level time that moved fails as a hold that never held, not as a stream", () => {
  const faults = judgeHeldStreams(dump(20, []), dump(21, []));
  assert.equal(faults.length, 1);
  assert.match(faults[0], /proves nothing/);
});

test("the wad carries the quake, the random-length flat and the map", () => {
  const text = buildClientRandomWad().toString("latin1");
  for (const name of ["DECORATE", "ANIMDEFS", "MAP01"]) assert.ok(text.includes(name), name);
  assert.match(DECORATE, /A_Quake\(4, 10000, 0, 4096\)/);
  assert.match(ANIMDEFS, /rand 2 6/);
});
