// [Doruk-Aksoy] The patched-keys scenario: its patch and map, the dev tool's reading, and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { DEHACKED, BLUE_CARD, RED_CARD, buildKeysMap, buildKeysPk3, automapKeys, judgeKeys, judgeLaunch, judgeNetplay } from "../scenarios/mbfdehkeys.mjs";
import { CONFIGS } from "../scenarios/mbfdehkeys.mjs";

test("the patch touches thing 48 and the map holds both cards", () => {
  assert.ok(DEHACKED.includes("Thing 48"));
  const m = buildKeysMap();
  assert.ok(m.things.some((t) => t.type === BLUE_CARD) && m.things.some((t) => t.type === RED_CARD));
  assert.ok(buildKeysPk3().toString("latin1").includes("dehacked.txt"));
});

// [Kaori-Chani] Level 3 too, where the client's automap has only the cards' mirrors to take.
test("the configs run lan, level 2 and level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["lan", "snap", "snap3"]);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 2);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
});

test("automapKeys reads the dev tool's line", () => {
  assert.deepEqual(automapKeys("automapkeys 2 DehackedPickup0=0000ff RedCard=ff0000"), { DehackedPickup0: "0000ff", RedCard: "ff0000" });
  assert.deepEqual(automapKeys("automapkeys 0"), {});
  assert.equal(automapKeys(""), null);
});

test("judgeKeys wants the patched card with a colour beside the red one", () => {
  assert.deepEqual(judgeKeys({ DehackedPickup0: "0000ff", RedCard: "ff0000" }, "x"), []);
  assert.match(judgeKeys({ RedCard: "ff0000" }, "x")[0], /does not take the patched blue keycard/);
  assert.deepEqual(judgeKeys({ DehackedPickup0: "000000", RedCard: "ff0000" }, "x"), ["x: the patched blue keycard has no lock colour"]);
  assert.deepEqual(judgeKeys({ DehackedPickup0: "0000ff" }, "x"), ["x: the automap lost the unpatched red keycard"]);
  assert.deepEqual(judgeKeys(null, "x"), ["x: fua_dev_automapkeys printed nothing"]);
});

const deps = (line) => ({ waitTics: async () => {}, exec: async () => line });

test("judgeLaunch and judgeNetplay read every instance", async () => {
  const good = "automapkeys 2 DehackedPickup0=0000ff RedCard=ff0000";
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps(good))).failed, 0);
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps("automapkeys 1 RedCard=ff0000"))).failed, 1);
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 lan", deps(good))).failed, 0);
});
