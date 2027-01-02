// [Doruk-Aksoy] lineportalshoot's map, script and judges, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildDecorate, buildScript, buildShootWad, farPoint, FAR_X, GATE_X, judgeAgainst, judgeLaunch, judgeOurs, laneIndex, LANES, LANE_STEP, punchAngle, readLog, result, uzdoomRun } from "../scenarios/lineportalshoot.mjs";
import { parseUdmf, readWad } from "../src/udmf.mjs";

const FIX = 65536;
const line = (kind, which, { x = 0, y = 0, lane = 0, angle = 0, vx = 0, vy = 0, health = 1000 } = {}) =>
  `portalshoot ${[kind, which, x * FIX, (y + lane * LANE_STEP) * FIX, 0, (angle / 360) * FIX, vx * FIX, vy * FIX, health].map(Math.round).join(" ")} `;
// [Doruk-Aksoy] The log of a run that did everything right, each row put through `edit`, which drops it with null.
function goodLog(edit = (r) => r) {
  const rows = [];
  LANES.forEach((lane, i) => {
    const add = (kind, which, r) => rows.push({ kind, which, lane: i, name: lane.name, ...r });
    if (lane.mark) {
      const [x, y] = lane.mark.spot ?? farPoint(lane.markTurn ?? lane.turn, ...lane.mark).map((v, k) => v + (k ? 0 : FAR_X));
      add(1, 0, { x, y });
    }
    if (lane.velocity) add(1, 0, { x: FAR_X + 384, y: 200, vx: lane.velocity[0], vy: lane.velocity[1] });
    (lane.dummies ?? []).forEach((_, k) => add(4, 10 * i + k, { x: FAR_X + 384, y: 300, health: 1000 - (lane.hurt?.[k] ?? 0) }));
    if (lane.trail) [GATE_X - 50, FAR_X + 384].forEach((x) => add(2, 0, { x, y: 300 }));
    if (lane.sleepers) add(3, 0, { x: FAR_X + 300, y: 500 });
  });
  ["punch", "punchturned"].forEach((name, k) => rows.push({ kind: 5, which: k, name, lane: laneIndex(name), x: 488, y: 384, angle: punchAngle(LANES[laneIndex(name)]) }));
  rows.push({ kind: 6, which: 0, name: "sight", raw: 0 }, { kind: 6, which: 1, name: "sight", raw: 1 });
  return rows.map(edit).filter(Boolean).map((r) => (r.kind === 6 ? `portalshoot 6 ${r.which} ${r.raw} 0 0 0 0 0 0 ` : line(r.kind, r.which, r))).join("\n");
}
const change = (name, kind, to) => (r) => (r.name === name && r.kind === kind ? to && { ...r, ...to } : r);

test("each lane has its gun or player, its interactive portal and the line it leads to", () => {
  const u = parseUdmf(readWad(buildShootWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const portals = u.linedef.filter((l) => l.special === 156);
  // [Doruk-Aksoy] Two a lane, leading to each other, and the chained lane's lone one further on.
  assert.equal(portals.filter((p) => p.arg2 === 2).length, 2 * LANES.length + 1);
  for (let i = 0; i < LANES.length; i++) {
    const near = portals.find((p) => p.id === 1000 + 8 * i), far = portals.find((p) => p.id === near.arg0);
    assert.equal(far.arg0, near.id);
  }
  assert.equal(portals.filter((p) => !p.arg2).length, 1);
  for (const p of portals) assert.equal(u.linedef.filter((l) => l.id === p.arg0).length, 1);
  const decorate = buildDecorate();
  LANES.forEach((lane, i) => assert.equal(decorate.includes(`FuaGun${i} `), !lane.player));
  assert.ok(buildScript().every(Number.isFinite));
});

test("a far point goes past the portal the way the shot does, its left kept", () => {
  assert.deepEqual(farPoint("none", 10, 5), [138, 389]);
  assert.deepEqual(farPoint("left", 10, 5), [379, 138]);
  assert.deepEqual(farPoint("half", 10, 5), [630, 379]);
});

test("our own run fails for each thing that goes astray", () => {
  assert.deepEqual(judgeOurs(readLog(goodLog())), []);
  const wrong = (...edit) => judgeOurs(readLog(goodLog(change(...edit)))).join("; ");
  assert.match(wrong("left", 1, { x: 508, y: 404 }), /left: landed at \(508.0, 404.0\), not \(4364.0, 764.0\)/);
  assert.match(wrong("straight", 1, null), /straight: 0 marks, not 1/);
  assert.match(wrong("half", 4, { health: 1000 }), /half: dummy 0 was hurt by 0, not 40/);
  assert.match(wrong("half", 4, null), /hurt by nothing logged/);
  assert.match(wrong("missile", 1, { vx: 0, vy: 10 }), /missile: no missile flew at \(10, 0\)/);
  assert.match(wrong("rail", 2, { x: 100 }), /trail isn't on both sides/);
  assert.match(wrong("punch", 3, null), /0 sleepers woken/);
  assert.match(wrong("punch", 3, { x: FAR_X + LANE_STEP + 400 }), /not only the one past/);
  assert.match(wrong("punchturned", 5, { angle: 90 }), /punchturned: the player faces 90.0, not 5.4/);
  assert.match(wrong("punch", 5, null), /punch: the player faces nothing logged/);
  assert.match(wrong("sight", 6, { raw: 1 }), /sight is 1 through the portal/);
});

test("a run is held to UZDoom's row by row, but for the lane ours alone gets right", () => {
  const good = readLog(goodLog()), against = (...edit) => judgeAgainst(good, readLog(goodLog(change(...edit))));
  assert.deepEqual(judgeAgainst(good, good), []);
  assert.deepEqual(against("punchturned", 4, { x: 1 }), []);
  assert.deepEqual(against("punch", 4, { health: 990 }), []);
  assert.deepEqual(against("straight", 1, { x: 4765 }), []);
  assert.match(against("straight", 1, { x: 4760 }).join(), /straight: marks 0 parts from UZDoom, x 4764.000 not 4760.000/);
  assert.match(against("odd", 4, { vx: 2 }).join(), /odd: dummies 0 parts from UZDoom, vx 0.000 not 2.000/);
  assert.match(against("item", 1, null).join(), /item: 1 marks, where UZDoom has 0/);
  assert.match(against("sight", 6, { raw: 1 }).join(), /sight is 0,1 where UZDoom's is 1,1/);
  assert.deepEqual(judgeAgainst(good, readLog(goodLog((r) => (r.kind === 5 ? { ...r, angle: 60 } : r)))), []);
  assert.deepEqual(judgeAgainst(good, readLog("")), ["UZDoom logged no player"]);
});

test("the launch fires, waits and judges both logs", async () => {
  const r = await judgeLaunch({}, { log: "x" }, "vk", {}, { theirs: () => readLog(goodLog()), read: () => goodLog(), waitTics: async () => {} });
  assert.equal(r.failed, 0, r.line);
  assert.match(result("vk", ["a", "b"]).line, /^FAIL vk: a; b$/);
  assert.equal((await uzdoomRun(Buffer.from("x"), ({ map }) => (map === "MAP01" ? goodLog() : ""))).sight[1], 1);
});
