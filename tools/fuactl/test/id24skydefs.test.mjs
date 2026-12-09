import { test } from "node:test";
import assert from "node:assert/strict";
import { SKYDEFS, LOOKS, MAPPED_FLAT, buildMap, buildWad, parseSkyLook, parseSkyFires, judgeLook, judgeFires, judgeMappedSector, fireChange } from "../scenarios/id24skydefs.mjs";
import { readWad } from "../src/udmf.mjs";

test("the id24skydefs wad carries its map and a SKYDEFS lump that reads back", () => {
  const lumps = readWad(buildWad());
  const skydefs = lumps.find((l) => l.name === "SKYDEFS");
  assert.ok(lumps.some((l) => l.name === "LINEDEFS"));
  assert.deepEqual(JSON.parse(skydefs.data.toString()), SKYDEFS);
  assert.equal(SKYDEFS.data.flatmapping[0].flat, MAPPED_FLAT);
});

test("fua_skylook and fua_skyfires lines read back", () => {
  const look = parseSkyLook("skylook 3: SKY3 x 180.00 y 0.00 xs 1.000 ys 1.000 wrap 0 | SKY2 x 11.25 y -10.00 xs 1.000 ys 1.000 wrap 1\n");
  assert.deepEqual(look.first, { tex: "SKY3", x: 180, y: 0, xs: 1, ys: 1, wrap: 0 });
  assert.deepEqual(look.second, { tex: "SKY2", x: 11.25, y: -10, xs: 1, ys: 1, wrap: 1 });
  assert.equal(parseSkyLook("Unknown command \"fua_skylook\""), null);
  const fires = parseSkyFires("skyfire SKY2: 256x128 steps 81 hash 0a1b2c3d stray 0\nskyfires: 1 at tic 140\n");
  assert.deepEqual(fires.SKY2, { w: 256, h: 128, steps: 81, hash: "0a1b2c3d", stray: 0 });
  assert.equal(fires.tic, 140);
  assert.deepEqual(parseSkyFires(""), { tic: null });
});

// [Doruk-Aksoy] A read of a probe as the build draws it, each turning layer at turn x.
function lookOf(probe, x, fault = {}) {
  const layer = (w) => ({ tex: w.tex, x: w.turns ? x : 0, y: w.y ?? 0, xs: w.xs ?? 1, ys: w.ys ?? 1, wrap: w.wrap ?? 0 });
  return { first: { ...layer(probe.first), ...fault }, second: layer(probe.second) };
}

test("each probe passes as SKYDEFS draws it and fails a missing, unscaled or frozen layer", () => {
  for (const probe of LOOKS) {
    const turned = (x) => lookOf(probe, x);
    assert.deepEqual(judgeLook(probe, turned(0), turned(22.5)), [], probe.name);
    assert.equal(judgeLook(probe, null, turned(0)).length, 1);
    assert.ok(judgeLook(probe, { ...turned(0), first: { ...turned(0).first, tex: "SKY4" } }, turned(1)).length > 0);
  }
  const level = LOOKS[0];
  assert.ok(judgeLook(level, lookOf(level, 0, { ys: 1 }), lookOf(level, 5, { ys: 1 })).some((f) => /ys/.test(f)));
  assert.ok(judgeLook(level, lookOf(level, 0), lookOf(level, 0)).some((f) => /stands still/.test(f)));
  const mapped = LOOKS[1];
  assert.ok(judgeLook(mapped, lookOf(mapped, 0), lookOf(mapped, 0, { x: 3 })).some((f) => /turns/.test(f)));
});

test("a fire passes stepping in its palette and fails stalled, stray or the wrong size", () => {
  const fire = (tic, steps, hash, stray = 0, w = 256) => ({ tic, SKY2: { w, h: 128, steps, hash, stray } });
  assert.deepEqual(judgeFires(fire(100, 64, "a"), fire(136, 82, "b")), []);
  assert.deepEqual(judgeFires({}, fire(136, 82, "b")), ["SKY2 has no fire"]);
  assert.ok(judgeFires(fire(100, 64, "a"), fire(136, 64, "a")).length >= 2);
  assert.ok(judgeFires(fire(100, 64, "a"), fire(136, 90, "b")).some((f) => /stepped/.test(f)));
  assert.ok(judgeFires(fire(100, 64, "a"), fire(100, 64, "b")).some((f) => /stepped/.test(f)));
  assert.ok(judgeFires(fire(100, 64, "a"), fire(136, 82, "b", 3)).some((f) => /palette/.test(f)));
  assert.ok(judgeFires(fire(100, 64, "a"), fire(136, 82, "b", 0, 64)).some((f) => /256x128/.test(f)));
});

test("the mapped flat's sector passes as sky and fails as the old build leaves it", () => {
  const map = buildMap();
  const row = (ceilingTex, floorTex = "FLOOR4_8") => [{ i: map.mapped, ceilingTex, floorTex }];
  assert.deepEqual(judgeMappedSector(row("F_SKY1"), map), []);
  assert.equal(judgeMappedSector(row(MAPPED_FLAT), map).length, 1);
  assert.equal(judgeMappedSector(row("F_SKY1", "F_SKY1"), map).length, 1);
  assert.deepEqual(judgeMappedSector([], map), ["the mapped flat's sector was not read"]);
});

test("the fire change counts the middle of two pictures that differ, and how much of it is warm", () => {
  const pic = (r, g = r, b = r) => ({ w: 10, h: 10, channels: 3, data: Buffer.from(Array.from({ length: 100 }, () => [r, g, b]).flat()) });
  assert.deepEqual(fireChange(pic(0), pic(0)), { moved: 0, warm: 0 });
  assert.deepEqual(fireChange(pic(0), pic(100)), { moved: 1, warm: 1 });
  assert.deepEqual(fireChange(pic(0), pic(20)), { moved: 0, warm: 0 });
  assert.deepEqual(fireChange(pic(0), pic(67, 0, 0)), { moved: 1, warm: 1 });
  assert.deepEqual(fireChange(pic(0), pic(0, 0, 67)), { moved: 1, warm: 0 });
  assert.deepEqual(fireChange(pic(0), { ...pic(0), w: 5 }), { moved: 0, warm: 0 });
  assert.deepEqual(fireChange(null, pic(0)), { moved: 0, warm: 0 });
});
