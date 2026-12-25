// [Doruk-Aksoy] The "FUA Bits" scenario: its patch, the census of one machine, and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { DEHACKED, SPAWNER, FLAKE, FLAGGED, DEBRIS, SOLID, NOGRAVITY, CONFIGS, buildFuaBitsMap, buildFuaBitsPk3, census, drawnFaults, serverFaults, flagFaults, judgeLaunch, judgeNetplay }
  from "../scenarios/fuabits.mjs";

const GOOD = { [SPAWNER]: 1, [FLAKE]: 0, [DEBRIS]: 8, effects: 12 };
const NONE = { [SPAWNER]: 0, [FLAKE]: 0, [DEBRIS]: 0, effects: 0 };
const FLAGS = [{ c: FLAGGED, fl: NOGRAVITY }];

test("the patch names flags in each form, and the map places the spawner, the flagged thing and the gusher", () => {
  assert.equal(DEHACKED.match(/^FUA Bits = /gm).length, 4);
  assert.match(DEHACKED, /^FUA Bits = -SOLID, NOGRAVITY \| NOBLOCKMAP$/m);
  assert.deepEqual(buildFuaBitsMap().things.filter((t) => t.type >= 20000).map((t) => t.type), [20397, 20399, 20400]);
  assert.ok(buildFuaBitsPk3().length > 0);
  assert.equal(CONFIGS[0].serverCvars.fua_snap_nolegacy, 3);
});

test("a census counts each class's own thinkers and the flakes that are effects", async () => {
  const c = { rpc: async (_, { class: cls }) => ({ thinkers: [{ class: cls, count: 4 }, { class: `${cls}Other`, count: 9 }] }) };
  const list = ["effects: 2 live, 2 peak, 2 adopted, 0 evicted, on", `fxrow ${FLAKE} record 1 2 3 BAL2A`, `fxrow ${FLAKE} actor 1 2 3 BAL2A`].join("\n");
  assert.deepEqual(await census(c, { exec: async () => list }), { [SPAWNER]: 4, [FLAKE]: 4, [DEBRIS]: 4, effects: 1 });
});

test("the faults name what is missing, still an actor, or on the server", () => {
  assert.deepEqual(drawnFaults(GOOD), []);
  assert.deepEqual(drawnFaults({ ...NONE, [FLAKE]: 5 }), ["no spawner", "0 flakes are effects", "5 flakes are actors", "0 pieces of debris"]);
  assert.deepEqual(serverFaults(NONE), []);
  assert.deepEqual(serverFaults({ ...NONE, [DEBRIS]: 2 }), [`holds 2 ${DEBRIS}`]);
  assert.deepEqual(flagFaults(FLAGS), []);
  assert.deepEqual(flagFaults([]), [`no ${FLAGGED}`]);
  assert.deepEqual(flagFaults([{ c: FLAGGED, fl: SOLID }]), [`${FLAGGED}'s flags are 0x2`]);
});

test("offline judges the one machine, a netgame the server empty and every client full, a late joiner among them", async () => {
  const deps = (count) => ({ waitTics: async () => {}, rows: async () => FLAGS, count, join: async () => ({ c: "j", role: "latejoin" }) });
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps(async () => GOOD))).failed, 0);
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps(async () => NONE))).failed, 1);
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 snap3", deps(async (c) => (c === "s" ? NONE : GOOD)))).failed, 0);
  assert.equal((await judgeNetplay(set, "MAP01 snap3", deps(async (c) => (c === "j" ? NONE : c === "s" ? NONE : GOOD)))).failed, 1);
});
