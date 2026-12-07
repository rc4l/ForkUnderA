// [Doruk-Aksoy] The reset-hide scenario: its vanisher and kill script, and its judges of the server's hide and each client's copies.
import test from "node:test";
import assert from "node:assert/strict";
import { DECORATE, KILL_SCRIPT, VANISHER, VANISHER_TID, HIDDEN_SPRITE, CONFIGS, buildResetHideMap, buildResetHidePk3, judgeServerVanisher, judgeClientVanisher, judgeNetplay } from "../scenarios/netresethide.mjs";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

test("the vanisher is a shootable level thing whose death ends in Stop, and the script kills it by tid in survival", () => {
  assert.ok(DECORATE.includes(`actor ${VANISHER} 20392`));
  assert.ok(DECORATE.includes("+SHOOTABLE"));
  assert.match(DECORATE, /Death:\n(\t\tBAL1 [CDE] 3\n){3}\t\tStop/);
  assert.ok(KILL_SCRIPT.includes(SPECIAL.Thing_Destroy));
  assert.ok(KILL_SCRIPT.includes(VANISHER_TID));
  assert.equal(KILL_SCRIPT.at(-1), PCD.TERMINATE);
  assert.ok(buildResetHideMap().things.some((t) => t.type === 20392 && t.id === VANISHER_TID));
  assert.ok(buildResetHidePk3().toString("latin1").includes("decorate.txt"));
  assert.equal(CONFIGS[0].serverCvars.survival, 1);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 1);
  // [Kaori-Chani] No survival round starts, and resets the map, while the test runs.
  assert.ok(CONFIGS[0].serverCvars.sv_survivalcountdowntime >= 600);
});

const HIDDEN = { c: VANISHER, netid: 7, health: -10, sprite: HIDDEN_SPRITE };

test("judgeServerVanisher wants the server's vanisher kept, dead and hidden", () => {
  assert.deepEqual(judgeServerVanisher(HIDDEN), []);
  assert.match(judgeServerVanisher(undefined)[0], /destroyed the ZxVanisher instead of hiding it/);
  assert.deepEqual(judgeServerVanisher({ ...HIDDEN, health: 10, sprite: "BAL1A" }), ["the ZxVanisher is alive at health 10", "the ZxVanisher shows BAL1A, not hidden"]);
});

test("judgeClientVanisher names each copy a client still holds, its legacy copy and its mirror alike", () => {
  assert.deepEqual(judgeClientVanisher([{ c: "DoomPlayer" }]), []);
  assert.deepEqual(judgeClientVanisher([{ c: VANISHER, sprite: "BAL1E" }, { c: VANISHER, sprite: "BAL1E", mirror: 1 }]),
    ["holds the hidden ZxVanisher as its copy showing BAL1E", "holds the hidden ZxVanisher as a mirror showing BAL1E"]);
});

test("judgeNetplay kills the vanisher, joins a late client and judges every client, but only once the server hid it", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  const joined = [], puked = [];
  const deps = { waitTics: async () => {}, exec: async (c, text) => puked.push(text),
    join: async (s, o) => { joined.push(o.role); s.clients.push({ c: "j", role: "latejoin", player: 1 }); },
    rows: async (c) => (c === "s" ? [HIDDEN] : c === "j" ? [{ ...HIDDEN, sprite: "BAL1E", mirror: 1 }] : []) };
  const r = await judgeNetplay(set, "MAP01 snap-survival", deps);
  assert.deepEqual(puked, ["puke 1"]);
  assert.deepEqual(joined, ["latejoin"]);
  assert.equal(r.failed, 1);
  assert.match(r.line, /the late joiner: holds the hidden ZxVanisher as a mirror/);
  const clean = await judgeNetplay({ ...set, clients: [set.clients[0]] }, "MAP01 snap-survival", { ...deps, join: async () => {}, rows: async (c) => (c === "s" ? [HIDDEN] : []) });
  assert.equal(clean.failed, 0);
  const destroyed = await judgeNetplay({ ...set, clients: [set.clients[0]] }, "MAP01 snap-survival", { ...deps, join: async () => {}, rows: async () => [] });
  assert.match(destroyed.line, /^FAIL .*the server: destroyed/);
});
