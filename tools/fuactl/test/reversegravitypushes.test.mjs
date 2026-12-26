import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, FLIP } from "../scenarios/reversegravitypushes.mjs";

test("both maps build with every string their words name", () => {
  for (const mirrored of [false, true]) assert.ok(FLIP.behavior(mirrored).length > 0);
});

test("the player's own start comes after the doll's, which stands in a closet as tall on both maps", () => {
  for (const mirrored of [false, true]) {
    const m = FLIP.buildRoom(mirrored);
    const starts = m.things.filter((t) => t.type === 1);
    assert.deepEqual(starts.map((t) => t.x), [-448, 0]);
    assert.ok(m.sectors.some((s) => s.heightceiling - s.heightfloor === 64));
  }
});

test("a turned drill is judged by the angle it flew at, whichever way its body turned it", () => {
  const { see } = CASES["a drill turned 20 degrees, point-blank"].at(-1);
  const at = (deg) => see({ vx: Math.cos(deg * Math.PI / 180), side: Math.sin(deg * Math.PI / 180) })[0];
  assert.ok(Math.abs(at(20)[1] - 20) < 1e-9 && at(20)[3] === 20);
  assert.ok(Math.abs(at(0)[1]) < 1e-9);
});

test("the lifts and the death blows say what they must read, and not only that both sides agree", () => {
  const wants = (name) => CASES[name].flatMap((s) => s.reads || []).map((r) => r[5]);
  assert.deepEqual(wants("a lift under a player with a solid rider"), [32, 48]);
  assert.ok(wants("death blows from 100 under the feet").every((w) => w === 1));
  assert.ok(wants("death blows from 120 over the feet").every((w) => w === 0));
});
