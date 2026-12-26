import { test } from "node:test";
import assert from "node:assert/strict";
import { buildPk3, gapOf, dartOver, summed, holds, CLOSE, CONFIGS } from "../scenarios/netreversegravitybody.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { fileText, readPk3 } from "../src/udmf.mjs";

test("the pk3 holds the map, a shorter body to morph into and a sticky dart", () => {
  const files = readPk3(buildPk3());
  assert.ok(files.some((f) => f.name === "maps/MAP01.wad"));
  assert.match(fileText(files, "decorate.txt"), /ZXNetShort : DoomPlayer\s*{\s*Height 40/);
  assert.match(fileText(files, "decorate.txt"), /\+STICKY/);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars), [SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS]);
});

// [MGOOOOOO] A body and its dart 12 over its feet, upright and hung from the 256-high ceiling.
const stands = (hgt = 56) => ({ body: { z: 0, hgt }, dart: { z: 12, hgt: 8 } });
const hangs = (hgt = 56) => ({ body: { z: 256 - hgt, hgt }, dart: { z: 236, hgt: 8 } });

test("gaps are counted from the feet, the top when reversed", () => {
  assert.equal(gapOf(stands().body, false), 0);
  assert.equal(gapOf(hangs().body, true), 0);
  assert.equal(gapOf({ z: 203, hgt: 56 }, true), -3);
  assert.equal(dartOver(stands(), false), 12);
  assert.equal(dartOver(hangs(28), true), 12);
  assert.ok(Number.isNaN(gapOf(undefined, true)) && Number.isNaN(dartOver({ body: stands().body }, false)));
});

test("a watch keeps the worst either way and the heights seen, and one lost for a read fails", () => {
  const good = summed([hangs(56), hangs(40), hangs(28)], true);
  assert.deepEqual(good, { reads: 3, off: 0, dart: 0, low: 28, high: 56 });
  assert.ok(holds(good));
  const sunk = summed([hangs(), { ...hangs(28), body: { z: 220, hgt: 28 } }], true);
  assert.equal(sunk.off, 8);
  assert.ok(!holds(sunk));
  assert.ok(!holds(summed([stands(), { body: undefined, dart: undefined }, stands()], false)));
  assert.ok(!holds(summed([{ ...stands(), dart: { z: 12 + 2 * CLOSE, hgt: 8 } }], false)));
});
