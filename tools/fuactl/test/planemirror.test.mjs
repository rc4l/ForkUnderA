import { test } from "node:test";
import assert from "node:assert/strict";
import { buildPlaneMirrorWad, BOXES, FLOOR_REFLECT, STANDING, VANTAGES } from "../scenarios/planemirror.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

// [Doruk-Aksoy] MAP01 reflects through Sector_SetPlaneReflection in its BEHAVIOR, MAP02 through the floor_reflect key alone.
test("MAP01 sets the mirror by script and MAP02 by the floor_reflect key", () => {
  const lumps = readWad(buildPlaneMirrorWad()).map((l) => l.name);
  assert.deepEqual(lumps, ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP", "MAP02", "TEXTMAP", "ENDMAP",
    "MAP03", "TEXTMAP", "ENDMAP", "MAP04", "TEXTMAP", "ENDMAP", "MAP05", "TEXTMAP", "ENDMAP", "MAP06", "TEXTMAP", "ENDMAP"]);
  const maps = readWad(buildPlaneMirrorWad()).filter((l) => l.name === "TEXTMAP").map((l) => parseUdmf(l.data.toString("latin1")));
  assert.equal(maps[0].sector[0].floor_reflect, undefined);
  assert.ok(Math.abs(maps[1].sector[0].floor_reflect - FLOOR_REFLECT) < 1e-9);
  assert.deepEqual(BOXES.MAP01, BOXES.MAP02);
});

const inTextmap = (i) => parseUdmf(readWad(buildPlaneMirrorWad()).filter((l) => l.name === "TEXTMAP")[i].data.toString("latin1"));

// [Doruk-Aksoy] MAP03 is MAP02's mirror with things standing between the eye and the block, inside the judged box.
test("MAP03 stands things on MAP02's mirror", () => {
  const m = inTextmap(2);
  assert.ok(Math.abs(m.sector[0].floor_reflect - FLOOR_REFLECT) < 1e-9);
  assert.deepEqual(m.thing.filter((t) => t.type !== 1).map((t) => [t.x, t.y, t.type]), STANDING.map((t) => [t.x, t.y, t.type]));
});

// [Doruk-Aksoy] The thing stands where the aslant view looks, so its box is centred, and no wall lines up with that view.
test("MAP04 looks aslant at a thing between four mirrors", () => {
  const m = inTextmap(3), { x, y, angle } = VANTAGES.find((v) => v.name === "aslant").at, thing = m.thing.find((t) => t.type === 30);
  assert.equal(m.linedef.filter((l) => l.special === 182).length, 4);
  assert.ok(Math.abs(Math.atan2(thing.y - y, thing.x - x) * 180 / Math.PI - angle) < 1);
  assert.notEqual(angle % 90, 0);
  assert.equal(BOXES.MAP04.thing.vantage, "aslant");
});

// [Doruk-Aksoy] MAP05's floor passes behind every vantage's eye, where a depth bias once grew without bound.
test("MAP05's reflective floor reaches far behind the eye", () => {
  const m = inTextmap(4), ys = m.vertex.map((v) => v.y);
  assert.ok(m.sector[0].floor_reflect > 0);
  for (const { at } of VANTAGES) assert.ok(at.y - Math.min(...ys) > 4000 && Math.max(...ys) - at.y > 3000);
});

// [Doruk-Aksoy] MAP06's mirror stands ahead of the front view and its things behind it, so only the mirror shows them.
test("MAP06 shows a reflective floor in a wall mirror", () => {
  const m = inTextmap(5), { y } = VANTAGES.find((v) => v.name === "front").at, mirrors = m.linedef.filter((l) => l.special === 182);
  assert.ok(m.sector[0].floor_reflect > 0);
  assert.equal(mirrors.length, 1);
  for (const v of [mirrors[0].v1, mirrors[0].v2]) assert.ok(m.vertex[v].y > y);
  for (const t of m.thing.filter((t) => t.type !== 1)) assert.ok(t.y < y);
});
