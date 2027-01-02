// [Doruk-Aksoy] lineportalcross' map, script and judges, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildCrossWad, buildScript, firstDifference, judgeAgainst, judgeLaunch, judgeOurs, LANES, LANE_STEP, FAR_X, readLog, result, TICS, tidOf, uzdoomRun, USER_LANE } from "../scenarios/lineportalcross.mjs";
import { parseUdmf, readWad } from "../src/udmf.mjs";

const FIX = 65536;
// [Doruk-Aksoy] A lane's rows as the script logs them: near, then far from tic 10 on if it goes through.
const row = (lane, t, { x, y = 384, z = 0, vx = 0 }) => `portalcross ${[lane, t, x * FIX, (y + lane * LANE_STEP) * FIX, z * FIX, 0, vx * FIX, 0, 0].map(Math.round).join(" ")} `;
function goodLog(edit = (p) => p) {
  const lines = LANES.flatMap((lane, i) => Array.from({ length: TICS }, (_, t) => row(i, t, edit({ x: lane.through && t >= 10 ? FAR_X + (lane.name === "fastturned" ? 384 : 136) : 300 }, lane, t))));
  return [...lines, "portaluse 1"].join("\n");
}

test("each lane has its mover, its portal and the line it leads to", () => {
  const u = parseUdmf(readWad(buildCrossWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const portals = u.linedef.filter((l) => l.special === 156);
  assert.equal(portals.length, USER_LANE + 1);
  for (const p of portals) assert.equal(u.linedef.filter((l) => l.id === p.arg0).length, 1);
  LANES.forEach((lane, i) => assert.equal(u.thing.find((t) => t.id === tidOf(i)).type, lane.type));
  assert.ok(buildScript().every(Number.isFinite));
});

test("a log reads back as places, facings and speeds", () => {
  const { lanes, uses } = readLog(`x\nportalcross 1 3 ${4384 * FIX} ${1160 * FIX} 0 ${FIX / 4} 0 ${12 * FIX} ${-FIX} \nportaluse 1\n`);
  assert.deepEqual(lanes[1][3], { x: 4384, y: 1160, z: 0, angle: 90, vx: 0, vy: 12, vz: -1 });
  assert.equal(uses, 1);
});

test("our own run fails for a lane that stops, one that should have, a stray missile, a short log and a lost use", () => {
  assert.deepEqual(judgeOurs(readLog(goodLog())), []);
  const wrong = (edit) => judgeOurs(readLog(goodLog(edit))).join("; ");
  assert.match(wrong((p, lane) => (lane.name === "left" ? { x: 300 } : p)), /left: never came out/);
  assert.match(wrong((p, lane) => (lane.name === "low" ? { x: FAR_X + 200 } : p)), /low: went through/);
  assert.match(wrong((p, lane, t) => (lane.name === "fastturned" && t > 12 ? { x: FAR_X + 485 } : p)), /fastturned: off its new course at x 4485/);
  assert.match(wrong((p, lane) => (lane.name === "walker" ? { ...p, y: 400 } : p)), /walker: came out at y 400/);
  assert.match(judgeOurs(readLog(goodLog().replace(/portalcross 0 5 .*\n/, ""))).join(), /straight: 69 of 70/);
  assert.match(judgeOurs(readLog(goodLog().replace("portaluse 1", ""))).join(), /never reached the line past it/);
});

test("a run is held to UZDoom's by one shift for every lane, and names where a lane parts", () => {
  const moving = (by) => readLog(goodLog((p, lane, t) => ({ ...p, x: p.x + (t + by) * 0.5 })));
  assert.deepEqual(judgeAgainst(moving(0), moving(0)), []);
  assert.deepEqual(judgeAgainst(moving(0), readLog(goodLog())).length > 0, true);
  const a = readLog(goodLog()), b = readLog(goodLog((p, lane, t) => (lane.name === "quick" && t >= 30 ? { ...p, vx: 3 } : p)));
  assert.deepEqual(judgeAgainst(a, b), ["quick: parts from UZDoom at tic 30, vx 0.000 not 3.000"]);
  assert.equal(firstDifference(a.lanes[0], a.lanes[0], 0), null);
  assert.deepEqual(judgeAgainst(a, readLog("")), ["UZDoom did not log every lane"]);
  assert.match(judgeAgainst(a, readLog(goodLog().replace("portaluse 1", ""))).join(), /UZDoom's use/);
});

test("the launch waits, uses and judges both logs", async () => {
  const said = [];
  const deps = { theirs: () => readLog(goodLog()), read: () => goodLog(), waitTics: async () => {}, exec: async (c, t) => said.push(t) };
  const r = await judgeLaunch({}, { log: "x" }, "vk", {}, deps);
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(said, ["+use", "-use"]);
  assert.match(result("vk", ["a", "b"]).line, /^FAIL vk: a; b$/);
  assert.equal((await uzdoomRun(Buffer.from("x"), ({ map }) => (map === "MAP01" ? "portaluse 1" : ""))).uses, 1);
});
