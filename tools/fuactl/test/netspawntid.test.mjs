import { test } from "node:test";
import assert from "node:assert/strict";
import { PROBE, PROBE_TID, SPAWNS, DECORATE, CONFIGS, buildSpawnTidPk3, judgeProbes, judgeNetplay } from "../scenarios/netspawntid.mjs";

test("the configs are legacy and the snapshot at levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers]), [["legacy", 1, 1], ["snap2", 1, 1], ["snap3", 1, 1]]);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 0);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
});

// [Doruk-Aksoy] The probe is client-side, so a server never keeps it, and its first state reads the TID.
test("the probe is client-side and reads its TID in its first state", () => {
  assert.match(DECORATE, new RegExp(`actor ${PROBE}`));
  assert.match(DECORATE, /\+CLIENTSIDEONLY/);
  assert.match(DECORATE, new RegExp(`TNT1 A 0 NoDelay A_JumpIf\\(tid == ${PROBE_TID}, "Kept"\\)`));
  assert.ok(PROBE_TID < 0);
  assert.ok(buildSpawnTidPk3().length > 0);
});

test("probes that all read the TID pass", () => {
  assert.deepEqual(judgeProbes([{ c: PROBE, sprite: "BAL2A" }, { c: "DoomImp", sprite: "TROOA" }]), []);
});

test("an instance holding no probe fails", () => {
  assert.deepEqual(judgeProbes([{ c: "DoomImp", sprite: "TROOA" }]), ["held no probe"]);
  assert.deepEqual(judgeProbes(undefined), ["held no probe"]);
});

test("a probe that read no TID fails, counted", () => {
  assert.deepEqual(judgeProbes([{ c: PROBE, sprite: "BAL2A" }, { c: PROBE, sprite: "BAL1A" }]), ["1 of 2 probes read no TID (sprite BAL1A)"]);
});

test("the judge spawns on the server and reads every client", async () => {
  const sent = [];
  const client = (actors) => ({ rpc: async (m) => (m === "world.actors" ? { actors } : null) });
  const set = { server: { c: { name: "server" } }, clients: [
    { c: client([{ c: PROBE, sprite: "BAL2A" }]), role: "player", player: 0 },
    { c: client([{ c: PROBE, sprite: "BAL1A" }]), role: "observer", player: 1 }] };
  const deps = { exec: async (c, text) => sent.push([c.name, text]), waitTics: async () => {} };
  const { lines, failed } = await judgeNetplay(set, "MAP01 snap2", {}, deps);
  assert.equal(sent.length, SPAWNS);
  assert.ok(sent.every(([who, text]) => who === "server" && text === "puke 1"));
  assert.equal(failed, 1);
  assert.match(lines[0], /^PASS MAP01 snap2 player player 0/);
  assert.match(lines[1], /^FAIL MAP01 snap2 observer player 1: 1 of 1 probes read no TID/);
});
