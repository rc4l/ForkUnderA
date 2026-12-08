import { test } from "node:test";
import assert from "node:assert/strict";
import { DROP, DROPPER, DROPPER_TYPE, DROPPERS, DECORATE, CONFIGS, buildDropStopPk3, judgeDrops, judgeNetplay } from "../scenarios/netdropstop.mjs";

test("the configs are legacy and the snapshot at levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers]), [["legacy", 1, 1], ["snap2", 1, 1], ["snap3", 1, 1]]);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 0);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
});

// [Doruk-Aksoy] The drop must jump by A_JumpIf, which a client skips, to Stop in its first tic, and the dropper drop it.
test("the drop jumps to Stop in its first tic and the dropper drops it", () => {
  assert.match(DECORATE, new RegExp(`actor ${DROP} : CustomInventory`));
  assert.match(DECORATE, /BON1 A 0\s+BON1 A 0 A_JumpIf\(1, "Gone"\)/);
  assert.match(DECORATE, /Gone:\s+TNT1 A 0\s+Stop/);
  assert.match(DECORATE, new RegExp(`actor ${DROPPER} : ZombieMan ${DROPPER_TYPE}\\s+\\{\\s+DropItem "${DROP}"`));
  assert.equal(DROPPERS.length, 4);
  assert.ok(buildDropStopPk3().length > 0);
});

test("a world with dead droppers and no drop passes", () => {
  assert.deepEqual(judgeDrops([{ c: DROPPER, health: 0 }, { c: "DoomImp", health: 60 }], { server: true }), []);
  assert.deepEqual(judgeDrops(undefined), []);
});

test("a kept drop fails, counted with its sprite", () => {
  assert.deepEqual(judgeDrops([{ c: DROP, sprite: "BON1A" }, { c: DROP, sprite: "BON1A" }]), [`it keeps 2 ${DROP} the server stopped in the tic it spawned (sprite BON1A)`]);
});

// [Doruk-Aksoy] A level-2 client's hidden legacy copy keeps its old health, so only the server's droppers are judged.
test("a standing dropper fails on the server alone", () => {
  const rows = [{ c: DROPPER, health: 20 }];
  assert.deepEqual(judgeDrops(rows, { server: true }), [`1 of ${DROPPERS.length} droppers still stand`]);
  assert.deepEqual(judgeDrops(rows), []);
});

test("the judge kills on the server and reads the server and every client", async () => {
  const sent = [];
  const inst = (actors) => ({ rpc: async (m) => (m === "world.actors" ? { actors } : null) });
  const set = { server: { c: { name: "server", ...inst([{ c: DROPPER, health: 0 }]) } }, clients: [
    { c: inst([]), role: "player", player: 0 },
    { c: inst([{ c: DROP, sprite: "BON1A" }]), role: "observer", player: 1 }] };
  const deps = { exec: async (c, text) => sent.push([c.name, text]), waitTics: async () => {} };
  const { lines, failed } = await judgeNetplay(set, "MAP01 snap2", {}, deps);
  assert.deepEqual(sent, [["server", "kill monsters"]]);
  assert.equal(failed, 1);
  assert.match(lines[0], /^PASS MAP01 snap2 server/);
  assert.match(lines[1], /^PASS MAP01 snap2 player player 0/);
  assert.match(lines[2], /^FAIL MAP01 snap2 observer player 1: it keeps 1 /);
});
