import test from "node:test";
import assert from "node:assert/strict";
import { buildInstantMoversWad, redRows, judgeJumps, CEILING_TAG, FLOOR_TAG, FRAMES, JUMPER } from "../scenarios/instantmovers.mjs";
import { CONFIGS } from "../scenarios/netinstantmovers.mjs";
import { solidRGB } from "../src/pngcore.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("each map holds one jumping ceiling and one jumping floor, level with the room, and the second the actor that sets them off", () => {
  const lumps = readWad(buildInstantMoversWad()), maps = lumps.filter((l) => l.name === "TEXTMAP").map((l) => parseUdmf(l.data.toString("latin1")));
  assert.equal(lumps.filter((l) => l.name === "BEHAVIOR").length, 1);
  assert.deepEqual(maps.map((u) => u.thing.filter((t) => t.type === JUMPER).length), [0, 1]);
  for (const u of maps) {
    assert.deepEqual(u.sector.map((s) => s.id ?? 0), [0, CEILING_TAG, FLOOR_TAG]);
    for (const s of u.sector) assert.deepEqual([s.heightfloor ?? 0, s.heightceiling], [0, 256]);
  }
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "lan", "ping100"]);
});

test("the red rows of a box are counted, blue ones not", () => {
  const w = 40, h = 40, rgb = Buffer.from(solidRGB(w, h, [0, 0, 200]));
  for (let y = 0; y < 10; y++) for (let x = 0; x < w; x++) rgb.set([200, 0, 0], (y * w + x) * 3);
  assert.equal(redRows({ w, h, channels: 3, colorType: 2, data: rgb }, [0, 0, 1, 1]), 0.25);
});

test("a frame between the ends fails, and so does a block never seen at one of them", () => {
  const ends = Array.from({ length: FRAMES }, (_, i) => (i % 2 ? 0.6 : 0));
  assert.equal(judgeJumps("x", { ceiling: ends, floor: ends }).failed, 0);
  assert.match(judgeJumps("x", { ceiling: [...ends.slice(1), 0.3], floor: ends }).line, /1 of 40 frames draw the ceiling between its ends \(0\.50 of the way\)/);
  assert.match(judgeJumps("x", { ceiling: ends, floor: ends.map(() => 0) }).line, /the floor was seen home in 40 and out in 0/);
});
