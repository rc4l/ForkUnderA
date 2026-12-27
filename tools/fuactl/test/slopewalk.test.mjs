import { test } from "node:test";
import assert from "node:assert/strict";
import { buildSlopeWalkWad, judge, longestHang, parseRows, LANES, TICS, HANG_TICS } from "../scenarios/slopewalk.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";
import { THING, ENGINE_THING } from "../src/doomnums.mjs";

const climb = () => Array.from({ length: TICS }, (_, t) => ({ t, x: 128 + t, y: 80, gap: 0 }));

test("every lane has its monster, its target and a slope", () => {
  const u = parseUdmf(readWad(buildSlopeWalkWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const count = (type) => u.thing.filter((t) => t.type === type).length;
  assert.equal(count(THING.HateTarget), LANES.length);
  assert.equal(count(ENGINE_THING.VertexFloorZ), 4 * LANES.filter((l) => !l.aligned).length);
  assert.equal(count(THING.Demon) + count(THING.Revenant) + count(THING.DoomImp), LANES.length);
});

test("rows are read by lane in map units", () => {
  const lanes = parseRows("slopewalk 3 1 6553600 -65536 32768\nother\nslopewalk 4 1 0 0 -65536\n");
  assert.deepEqual(lanes[1], [{ t: 3, x: 100, y: -1, gap: 0.5 }, { t: 4, x: 0, y: 0, gap: -1 }]);
});

test("a drift off the floor every other tic is a hang, a pause on the floor is not", () => {
  const drift = climb().map((r) => ({ ...r, x: r.t < 200 ? 128 + r.t : 328 - (r.t - 200) * 0.06, gap: r.t >= 200 && r.t % 2 ? 0.04 : 0 }));
  assert.ok(longestHang(drift).tics >= HANG_TICS);
  assert.equal(longestHang(drift.map((r) => ({ ...r, gap: 0 }))).tics, 0);
});

test("a monster below its floor, one that hung, a short log and one that never climbed each fail", () => {
  assert.equal(judge("ok", LANES.map(climb)).failed, 0);
  const with0 = (rows) => LANES.map((_, i) => (i ? climb() : rows));
  assert.match(judge("x", with0(climb().map((r) => ({ ...r, gap: r.t === 9 ? -2 : 0 })))).line, /1 monsters stood below/);
  assert.match(judge("x", with0(climb().slice(9))).line, /lane 0 logged 551/);
  assert.match(judge("x", with0(climb().map((r) => ({ ...r, x: 100 })))).line, /never reached/);
});
