// [Doruk-Aksoy] The line-blocking scenario: its zone, walkers and judges.
import test from "node:test";
import assert from "node:assert/strict";
import { DECORATE, WALKERS, ZONE, buildLineBlockMap, buildLineBlockPk3, judgeWalkers, judgeLaunch, judgeNetplay } from "../scenarios/mbflineblock.mjs";

test("the zone's lines block players, and only one walker is blocked as a player", () => {
  const m = buildLineBlockMap();
  assert.equal(m.lines.filter((l) => l.blockplayers).length, 4);
  assert.equal(DECORATE.match(/\+BLOCKASPLAYER/g).length, 1);
  assert.ok(m.things.some((t) => t.type === 20400) && m.things.some((t) => t.type === 20401));
  assert.ok(buildLineBlockPk3().toString("latin1").includes("decorate.txt"));
});

const IN = { x: (ZONE.x0 + ZONE.x1) / 2, y: (ZONE.y0 + ZONE.y1) / 2 }, OUT = { x: ZONE.x1 + 100, y: IN.y };
const rows = (free, blocked) => [{ c: WALKERS.free, ...free }, { c: WALKERS.blocked, ...blocked }];

test("judgeWalkers wants the plain walker out and the flagged one in", () => {
  assert.deepEqual(judgeWalkers(rows(OUT, IN), "x"), []);
  assert.equal(judgeWalkers(rows(IN, IN), "x").length, 1);
  assert.match(judgeWalkers(rows(OUT, OUT), "x")[0], /crossed a player-blocking line/);
  assert.equal(judgeWalkers([], "x").length, 2);
});

const deps = (r) => ({ waitTics: async () => {}, rows: async () => r });

test("judgeLaunch and judgeNetplay read every instance", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps(rows(OUT, IN)))).failed, 0);
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps(rows(OUT, OUT)))).failed, 1);
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 lan", deps(rows(OUT, IN)))).failed, 0);
  assert.equal((await judgeNetplay(set, "MAP01 lan", deps(rows(IN, IN)))).failed, 1);
});
