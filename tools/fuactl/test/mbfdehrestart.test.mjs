// [Doruk-Aksoy] The DSDHacked restart scenario: its patch and map, the reload command, and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { DEHACKED, RELOADS, THING_CLASS, THING_SPRITE, buildRestartMap, buildRestartPk3, judgeThing, reloadCommand, reloadSets, judgeLaunch, judgeNetplay } from "../scenarios/mbfdehrestart.mjs";

test("the patch makes thing 600 on frame 20000", () => {
  for (const s of ["Thing 600", "Initial frame = 20000", "Frame 20000"]) assert.ok(DEHACKED.includes(s), s);
  assert.ok(buildRestartMap().things.some((t) => t.type === 20398));
  assert.ok(buildRestartPk3().toString("latin1").includes("dehacked.txt"));
});

test("reloadCommand keeps the IWAD and boots MAP01, and each reload changes the set", () => {
  assert.equal(reloadCommand(["C:/tmp/a.pk3", "C:/tmp/b.pk3"]), "wad_reload - C:/tmp/a.pk3 C:/tmp/b.pk3 map=MAP01");
  const sets = reloadSets("a.pk3", "b.pk3");
  assert.equal(sets.length, RELOADS);
  assert.deepEqual(sets, [["a.pk3", "b.pk3"], ["a.pk3"]]);
});

test("judgeThing names a missing or misdrawn thing", () => {
  assert.deepEqual(judgeThing([{ c: THING_CLASS, sprite: THING_SPRITE }], "x"), []);
  assert.deepEqual(judgeThing([], "x"), [`x: no ${THING_CLASS}`]);
  assert.deepEqual(judgeThing([{ c: THING_CLASS, sprite: "TNT1A" }], "x"), [`x: ${THING_CLASS} draws TNT1A, not ${THING_SPRITE}`]);
});

// [Doruk-Aksoy] A fake engine whose thing is there until `goneAfter` reloads, and whose summon adds one unless `summonFails`.
function fake(goneAfter = Infinity, summonFails = false) {
  let reloads = 0, summoned = 0;
  const execs = [];
  const thing = { c: THING_CLASS, sprite: THING_SPRITE };
  return { execs, waitTics: async () => {}, sleep: async () => {}, waitInLevel: async () => {}, write: () => {}, extraPath: "b.pk3",
    rows: async () => (reloads > goneAfter ? [] : Array(1 + summoned).fill(thing)),
    exec: async (c, text) => {
      execs.push(text);
      if (text.startsWith("wad_reload")) { reloads++; summoned = 0; }
      if (text.startsWith("summon") && !summonFails) summoned++;
      return "";
    } };
}

test("judgeLaunch reloads twice, summons the class each time and judges it", async () => {
  const deps = fake();
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", { wadPath: "a.pk3" }, deps)).failed, 0);
  assert.equal(deps.execs.filter((t) => t.startsWith("wad_reload")).length, RELOADS);
  assert.equal(deps.execs.filter((t) => t === `summon ${THING_CLASS}`).length, RELOADS);
  assert.match((await judgeLaunch("c", null, "MAP01 vk", { wadPath: "a.pk3" }, fake(0))).line, /after reload 1: no/);
  assert.match((await judgeLaunch("c", null, "MAP01 vk", { wadPath: "a.pk3" }, fake(Infinity, true))).line, /summoning it by name failed/);
});

test("judgeNetplay judges the server and every client", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 lan", fake())).failed, 0);
  assert.equal((await judgeNetplay(set, "MAP01 lan", { ...fake(), rows: async () => [] })).failed, 1);
});
