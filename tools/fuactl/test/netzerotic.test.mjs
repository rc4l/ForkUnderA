import { test } from "node:test";
import assert from "node:assert/strict";
import { KINDS, SPARK, SWITCH_TID, CONFIGS, MIN_SPARKS, decoration, decorate, buildMap, buildZeroTicPk3, sparksOf, sparkFaults } from "../scenarios/netzerotic.mjs";

test("the configs are legacy and the snapshot at levels 2 and 3, then level 3 at 100 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers, c.lag || ""]),
    [["legacy", 1, 1, ""], ["snap2", 1, 1, ""], ["snap3", 1, 1, ""], ["snap3ping100", 1, 1, "100,100"]]);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 0);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
  assert.equal(CONFIGS[3].serverCvars.fua_snap_nolegacy, 3);
});

// [Doruk-Aksoy] The stalled pair's first frame must be zero tics on the loop's own frame, or the scenario tests the controls twice.
test("the stalled decorations rest at zero tics on the loop's frame, the controls do not", () => {
  const firsts = Object.fromEntries(KINDS.map((k) => [k.name, k.first]));
  assert.deepEqual(firsts, { Stuck: "SMRT A 0", Opener: "SMRT A 1", Sprite: "TNT1 A 0", Switch: "SMRT A 0", SwitchOpener: "SMRT A 1" });
  for (const k of KINDS) {
    const text = decoration(k);
    assert.match(text, new RegExp(`Spawn:\\s+${k.first}\\s+SMRT A 0 A_SpawnItemEx\\("${SPARK}${k.name}"`));
    assert.match(text, /SMRT A 2 bright\s+Goto Spawn\+1/);
    assert.equal(/Active:\s+SMRT A 0\s+Goto Spawn/.test(text), k.switchable);
    assert.equal(text.includes(": SwitchableDecoration"), k.switchable);
  }
});

test("every spark class derives from the client-side spark", () => {
  const text = decorate();
  assert.match(text, new RegExp(`actor ${SPARK}\\s*\\{[^}]*\\+CLIENTSIDEONLY`));
  for (const k of KINDS) assert.ok(text.includes(`actor ${SPARK}${k.name} : ${SPARK} {}`));
});

test("only the switchables carry the activated tid", () => {
  const things = buildMap().things.filter((t) => KINDS.some((k) => k.ednum === t.type));
  assert.equal(things.length, KINDS.length);
  for (const t of things) assert.equal(t.id === SWITCH_TID, KINDS.find((k) => k.ednum === t.type).switchable);
  assert.ok(buildZeroTicPk3().length > 0);
});

test("a reply's sparks count by decoration, other classes left out", () => {
  const reply = { thinkers: [{ class: `${SPARK}Stuck`, count: 8 }, { class: `${SPARK}Switch`, count: 7 }, { class: "DoomPlayer", count: 2 }, { class: `${SPARK}Nope`, count: 9 }] };
  assert.deepEqual(sparksOf(reply), { Stuck: 8, Opener: 0, Sprite: 0, Switch: 7, SwitchOpener: 0 });
  assert.deepEqual(sparksOf(null), { Stuck: 0, Opener: 0, Sprite: 0, Switch: 0, SwitchOpener: 0 });
});

test("a decoration below the minimum is named with its first frame", () => {
  const counts = { Stuck: 0, Opener: 8, Sprite: MIN_SPARKS, Switch: MIN_SPARKS - 1, SwitchOpener: 8 };
  assert.deepEqual(sparkFaults(counts), [`0 ${SPARK}Stuck (SMRT A 0)`, `2 ${SPARK}Switch (SMRT A 0)`]);
  assert.deepEqual(sparkFaults({}).length, KINDS.length);
});
