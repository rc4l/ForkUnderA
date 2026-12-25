import test from "node:test";
import assert from "node:assert/strict";
import { buildShaftLiftsWad, SHAFTS, NICHE, ROOM, TRAVEL, PAUSES, FLOOR_TAG, FIRST_SHAFT } from "../scenarios/shaftlifts.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("each shaft's moving plane stays past, inside or across the opening's edge as its name says", () => {
  for (const s of SHAFTS) {
    const lower = s.id === FLOOR_TAG, from = lower ? s.floor : s.ceiling;
    const seen = (h) => (lower ? h < ROOM.heightceiling : h > ROOM.heightfloor);
    const want = { hidden: [false, false], "in view": [true, true], crossing: lower ? [true, false] : [false, true] }[/edge (.*)$/.exec(s.name)[1]];
    assert.deepEqual([seen(from), seen(from + TRAVEL)], want, s.name);
  }
});

test("the map holds the shafts in order after the room, and the pauses fall inside the first one's travel", () => {
  const u = parseUdmf(readWad(buildShaftLiftsWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  SHAFTS.forEach((s, i) => assert.deepEqual([u.sector[FIRST_SHAFT + i].heightfloor, u.sector[FIRST_SHAFT + i].heightceiling], [s.floor, s.ceiling]));
  const niche = u.sector.length - 1;
  assert.deepEqual([u.sector[niche].heightfloor, u.sector[niche].id], [NICHE.floor, FLOOR_TAG]);
  assert.equal(u.linedef.filter((l) => l.dontpegbottom && !l.twosided).length, 3);
  const held = (p) => Array.from({ length: TRAVEL + 1 }, (_, i) => SHAFTS[0].floor + i).filter((floor) => p.holds({ floor }));
  for (const p of PAUSES) assert.ok(held(p).length > 8);
  assert.ok(Math.max(...held(PAUSES[0])) + 96 - 160 < ROOM.heightceiling && Math.min(...held(PAUSES[1])) + 96 - 160 > ROOM.heightceiling);
  assert.equal(PAUSES[0].holds(undefined), false);
});
