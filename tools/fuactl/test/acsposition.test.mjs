import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, BARREL, AT, STEP, STEPS, ORIGIN, buildScript, moveScript, buildPositionWad, parsePosition, judgeChecks, judgeAfterChecks, judgeMotion, sampleMotion, rowAt } from "../scenarios/acsposition.mjs";
import { PAWN_TO, PAWN_SCRIPT, STARTS, buildNetPositionWad, judgeBarrels, pawnThere, judgeNetplay } from "../scenarios/netacsposition.mjs";
import { ACSF, PCD } from "../src/acs.mjs";

const line = (values) => `position ${values.join(" ")}`;
const barrel = (x, y, extra = {}) => ({ c: "ExplosiveBarrel", x, y, px: x, py: y, rad: 10, hgt: 42, ...extra });

test("script 1 logs each check's value, script 2 moves both barrels a step a tic, and the wad holds both", () => {
  assert.ok(buildScript().includes(ACSF.fua_SetActorOrigin) && buildScript().includes(ACSF.fua_SetActorSize));
  assert.ok(buildScript().includes(PCD.SETACTORPOSITION));
  const words = moveScript(0);
  assert.ok(words.includes(ORIGIN.NOINTERP) && words.includes(STEPS) && words.includes(STEP * 65536));
  assert.ok(buildPositionWad().length > 0);
  assert.equal(new Set(Object.values(BARREL)).size, 5);
});

test("the checks' log is judged value by value", () => {
  const want = CHECKS.map((c) => c.want);
  assert.deepEqual(parsePosition(line(want)), want);
  assert.equal(parsePosition("nothing"), null);
  assert.deepEqual(judgeChecks(line(want)), []);
  const wrong = want.slice();
  wrong[3] = 0;
  assert.match(judgeChecks(line(wrong)).join(), /fua_SetActorOrigin onto the blocker, forced is 0, not 1/);
  assert.match(judgeChecks("").join(), /logged nothing/);
});

test("after script 1, the forced barrel shares the blocker's spot and the resized one is 4 by 12", () => {
  const good = [barrel(...AT.blocker, { netid: 1 }), barrel(...AT.blocker, { netid: 2 }), barrel(...AT.sized, { rad: 4, hgt: 12 })];
  assert.deepEqual(judgeAfterChecks(good), []);
  assert.equal(rowAt(good, AT.sized).rad, 4);
  assert.match(judgeAfterChecks([good[0], good[2]]).join(), /1 barrels on the blocker's spot/);
  assert.deepEqual(judgeAfterChecks([...good, { ...barrel(...AT.blocker), c: "DynamicLight" }]), [], "a barrel's light on its spot isn't a barrel");
  assert.match(judgeAfterChecks([good[0], good[1], barrel(...AT.sized)]).join(), /resized barrel is 10 by 42/);
  assert.match(judgeAfterChecks(good.slice(0, 2)).join(), /no resized barrel/);
});

test("the snapping barrel is never between places and the sliding one is a step behind now and then", async () => {
  const sample = (glideBehind, snapBehind) => ({ glide: { x: 520, px: 520 - glideBehind }, snap: { x: 520, px: 520 - snapBehind } });
  assert.deepEqual(judgeMotion([sample(0, 0), sample(STEP, 0), sample(0, 0), sample(STEP, 0), sample(0, 0)]), []);
  assert.match(judgeMotion([sample(0, 0), sample(0, 0), sample(0, 0), sample(0, 0), sample(0, 0)]).join(), /never slid/);
  assert.match(judgeMotion([sample(STEP, STEP), sample(0, 0), sample(0, 0), sample(0, 0), sample(0, 0)]).join(), /snapping barrel slid/);
  assert.match(judgeMotion([sample(STEP, 0)]).join(), /only 1 samples/);
  let n = 0;
  const read = async () => [barrel(AT.glide[0] + 8, AT.glide[1], { px: AT.glide[0] + 4 }), barrel(AT.snap[0] + 8, AT.snap[1]), barrel(...AT.blocker)].map((r) => ({ ...r, n: n++ }));
  const samples = await sampleMotion(read);
  assert.equal(samples.length, 12);
  assert.deepEqual(judgeMotion(samples), []);
});

test("the netgame: every machine's barrels, and the player's pawn on the server and its own client", async () => {
  assert.ok(PAWN_SCRIPT.includes(ACSF.fua_GetActorHandle));
  assert.equal(STARTS.length, 3);
  assert.ok(buildNetPositionWad().length > 0);
  const good = [barrel(...AT.blocker, { netid: 1 }), barrel(...AT.blocker, { netid: 2 }), barrel(...AT.sized, { rad: 4, hgt: 12 })];
  assert.deepEqual(judgeBarrels(good), []);
  // [Doruk-Aksoy] A mirror and its legacy copy share a net id, so two rows of one barrel don't count as the forced one.
  assert.match(judgeBarrels([good[0], { ...good[0], mirror: 1 }, good[2]]).join(), /forced barrel isn't on the blocker's spot/);
  assert.match(judgeBarrels([good[0], good[1], barrel(...AT.sized), { ...barrel(...AT.sized), mirror: 1 }]).join(), /10 by 42, 10 by 42, not 4 by 12/);
  assert.ok(pawnThere({ x: PAWN_TO[0], y: PAWN_TO[1] }));
  assert.ok(!pawnThere(null));
  const checks = `position ${CHECKS.map((c) => c.want).join(" ")}`;
  const pawn = { player: 0, x: PAWN_TO[0], y: PAWN_TO[1] };
  const member = (role, rows, camera = null) => ({ role, c: { rpc: async (cmd) => (cmd === "player.camera" ? camera : { actors: rows }) } });
  const sent = [];
  const deps = { exec: async (c, t) => { sent.push(t); return t === "puke 1" ? checks : ""; }, waitTics: async () => {}, join: async () => member("latejoin", good) };
  const set = { server: member("server", [...good, pawn]), clients: [member("player", good, pawn), member("observer", good)] };
  const r = await judgeNetplay(set, "MAP01 lan", {}, deps);
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(sent, ["puke 1", "puke 3"]);
  const bad = await judgeNetplay({ server: member("server", good), clients: [member("player", good, { x: 1, y: 2 }), member("observer", [good[0]])] }, "MAP01 lan",
    {}, { ...deps, join: async () => member("latejoin", []) });
  assert.match(bad.line, /the server: the player's pawn is at nowhere/);
  assert.match(bad.line, /the player's client: its own pawn is at 1,2/);
  assert.match(bad.line, /the observer's client: the forced barrel isn't on the blocker's spot/);
  assert.match(bad.line, /the late joiner: the resized barrel is missing/);
});
