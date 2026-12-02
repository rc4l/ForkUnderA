import { test } from "node:test";
import assert from "node:assert/strict";
import { cvarVerdict, standingBarrels, barrelVerdict, CONFIGS, MAPS } from "../scenarios/netautocompat.mjs";
import { readCvarSettled } from "../scenarios/netmonsterstairs.mjs";

const on = { who: "player player 0", text: '"sv_autocompat" is "true"' };
const off = { who: "observer player 1", text: '"sv_autocompat" is "false"' };

test("a client holding the cvar otherwise than wanted is named", () => {
  assert.equal(cvarVerdict("x", [on, on], true).failed, 0);
  assert.equal(cvarVerdict("x", [off], false).line, "PASS x: sv_autocompat off for observer player 1");
  assert.equal(cvarVerdict("x", [on, off], true).line, "FAIL x: sv_autocompat on never reached observer player 1");
  assert.equal(cvarVerdict("x", [on, off], false).line, "FAIL x: sv_autocompat off never reached player player 0");
});

test("only living barrels stand, and one standing fails", () => {
  assert.equal(standingBarrels([{ c: "ExplosiveBarrel", health: 20 }, { c: "ExplosiveBarrel", health: 0 }, { c: "TechLamp", health: 1000 }]), 1);
  assert.equal(barrelVerdict("x", 0).failed, 0);
  assert.equal(barrelVerdict("x", 1).failed, 1);
});

test("the settled read waits for a named cvar to reach the wanted value", async () => {
  let clock = 0, reads = 0, asked = null;
  const r = await readCvarSettled({}, 5000, { name: "sv_autocompat", want: false, read: async (set, name) => { asked = name; return ++reads < 3 ? [on, off] : [off, off]; }, sleep: async (ms) => { clock += ms; }, now: () => clock });
  assert.equal(asked, "sv_autocompat");
  assert.equal(reads, 3);
  assert.deepEqual(r, [off, off]);
});

test("every config runs the missile hall on the snapshot netcode", () => {
  assert.deepEqual(MAPS, ["MAP02"]);
  for (const c of CONFIGS) assert.equal(c.serverCvars.fua_snap_nolegacy, 2);
});
