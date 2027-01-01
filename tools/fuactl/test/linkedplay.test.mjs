// [Doruk-Aksoy] linkedplay's map, script and judges, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildDecorate, buildLinkedWad, buildScript, FAR_X, GATE_X, judgeAgainst, judgeLaunch, judgeLinks, judgeOurs, laneY, LANES, LOOK_ROOM, planeSteps, POSTS, readLog, result, tidOf, TICS, uzdoomRun } from "../scenarios/linkedplay.mjs";
import { firstDifference } from "../src/lanelog.mjs";
import { parseUdmf, readWad } from "../src/udmf.mjs";

const FIX = 65536;
function goodLog({ lane = (p) => p, post = (p) => p, woken = 1 } = {}) {
  const rows = LANES.flatMap((l, i) => Array.from({ length: TICS }, (_, t) => {
    const p = lane({ x: (t >= 10 && l.through) !== Boolean(l.up) ? FAR_X + 100 : 300, vx: 0 }, l, t);
    return p && `linkedlane ${[i, t, p.x * FIX, (384 + laneY(i)) * FIX, 0, 0, p.vx * FIX, 0, 0].join(" ")} `;
  })).filter(Boolean);
  const posts = POSTS.map((p, i) => post(`linkedpost ${i} ${1000 - (p.hurt ?? 7)} ${p.sees ?? 1} `, p)).filter(Boolean);
  return [...rows, ...posts, ...Array(woken).fill(`linkedlook ${4396 * FIX} ${(400 + laneY(LOOK_ROOM)) * FIX} `)].join("\n");
}
const LINKS = Array.from({ length: LOOK_ROOM + 1 }, (_, i) => [{ from: 2 * i + 1, to: 2 * i + 2, dx: FAR_X, dy: 0 }, { from: 2 * i + 2, to: 2 * i + 1, dx: -FAR_X, dy: 0 }]).flat();

test("each linked line has the line it leads to, and each linked plane its anchor and reference", () => {
  const u = parseUdmf(readWad(buildLinkedWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const lines = u.linedef.filter((l) => l.special === 156), steps = planeSteps(u);
  for (const l of lines) assert.ok(lines.some((o) => o.id === l.arg0 && o.arg0 === l.id));
  for (const step of steps) assert.deepEqual([Math.abs(step[0]), step[1]], [FAR_X, 0]);
  assert.equal(lines.length / 2 + steps.length / 2, LOOK_ROOM + 1);
  LANES.forEach((lane, i) => assert.equal(u.thing.find((t) => t.id === tidOf(i)).type, lane.type));
  const wide = u.thing.filter((t) => t.type === 20010), reached = u.thing.find((t) => t.id === tidOf(LANES.findIndex((l) => l.name === "reached")));
  assert.equal(wide.length, 1);
  assert.ok(wide[0].x - FAR_X + GATE_X - 250 < reached.x + 16 && GATE_X - reached.x > 200, "the wide body meets the lane, and the window doesn't");
  assert.ok(buildScript().every(Number.isFinite));
  assert.match(buildDecorate(), /actor FuaFast : FastProjectile 20004/);
});

test("a good run passes, and each thing that goes wrong is named", () => {
  const bad = (edit) => judgeOurs(readLog(goodLog(edit))).join("; ");
  assert.equal(bad(), "");
  assert.match(bad({ lane: (p, l) => (l.name === "fallslant" ? { ...p, x: FAR_X + 1 } : p) }), /fallslant: never came out/);
  assert.match(bad({ lane: (p, l) => (l.name === "ledge" ? { ...p, x: FAR_X + 1 } : p) }), /ledge: went through/);
  assert.match(bad({ lane: (p, l, t) => (l.name === "roll" && t === 3 ? null : p) }), /roll: 59 of 60/);
  assert.match(bad({ post: (r, p) => (p.name === "aimed" ? null : r) }), /aimed: nothing logged/);
  assert.match(bad({ post: (r, p) => (p.name === "shot" ? "linkedpost 0 1000 0 " : r) }), /shot: hurt 0, not 40; shot: sees 0, not 1/);
  assert.match(bad({ woken: 2 }), /2 sleepers woke/);
});

test("a run is held to UZDoom's", () => {
  const good = readLog(goodLog());
  assert.deepEqual(judgeAgainst(good, good), []);
  assert.deepEqual(judgeAgainst(good, readLog(goodLog({ lane: (p, l, t) => (l.name === "quick" && t > 20 ? { ...p, vx: 2 } : p) }))), ["quick: parts from UZDoom at tic 21, vx 0.000 not 2.000"]);
  assert.match(judgeAgainst(good, readLog(goodLog({ post: (r, p) => (p.name === "blast" ? null : r), woken: 0 }))).join("; "), /blast: UZDoom logged nothing; 1 sleepers woke, where UZDoom wakes 0/);
  assert.match(judgeAgainst(good, readLog(goodLog({ post: (r, p) => (p.name === "blast" ? "linkedpost 6 900 1 " : r) }))).join("; "), /blast: hurt 7 where UZDoom has 100/);
  assert.equal(firstDifference(good.lanes[0], good.lanes[0]), null);
  assert.deepEqual(judgeAgainst(good, readLog(goodLog({ lane: (p, l, t) => (l.name === "shotup" && t >= l.until ? { ...p, vx: 2 } : p) }))), [], "a flight is not compared once it has landed");
});

test("links come in pairs of the same step", () => {
  assert.deepEqual(judgeLinks(LINKS), []);
  assert.match(judgeLinks(LINKS.slice(1)).join("; "), /links between groups, not .*doesn't come back/);
  assert.match(judgeLinks(LINKS.map((l) => ({ ...l, dx: l.dx / 2 })))[0], /goes \(2048, 0\)/);
});

test("the launch reads both logs and the links before and after a save", async () => {
  const said = [], seen = [LINKS, LINKS];
  const c = { rpc: async () => ({ links: seen.shift() }) };
  const deps = { theirs: () => readLog(goodLog()), read: () => goodLog(), waitTics: async () => {}, waitInLevel: async () => {}, exec: async (_, t) => said.push(t.split(" ")[0]) };
  const r = await judgeLaunch(c, { log: "x" }, "vk", {}, deps);
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(said, ["save", "load"]);
  seen.push(LINKS, []);
  assert.match((await judgeLaunch(c, { log: "x" }, "vk", {}, deps)).line, /the loaded save links other groups/);
  assert.match(result("vk", ["a", "b"]).line, /^FAIL vk: a; b$/);
  assert.equal(uzdoomRun(Buffer.from("x"), ({ map }) => (map === "MAP01" ? goodLog() : "")).woken.length, 1);
});
