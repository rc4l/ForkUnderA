// [Kaori-Chani] The Fast flip scenario: its barrels and their cycles, its configs, and the judges
// of the server's unwalkable census.
import test from "node:test";
import assert from "node:assert/strict";
import { BARRELS, CYCLE, RANDOM, RUN_TICS, MIN_DECISIONS, DIVERGED_SHARE, DECORATE, CONFIGS,
  buildFastMap, buildFastPk3, censusLines, censusFaults, censusText }
  from "../scenarios/netfastflip.mjs";

const barrel = (name) => BARRELS.find((b) => b.name === name);
const line = (cls, under, decisions, reasons = "") =>
  `  ${cls.padEnd(26)} ${String(under).padStart(6)} of ${decisions} decisions underivable`
  + reasons;

test("the barrels stand in the starts' view, each its own class", () => {
  const things = buildFastMap().things;
  for (const b of BARRELS) {
    const [thing] = things.filter((t) => t.type === b.ed);
    assert.deepEqual([thing.x, thing.y], b.at);
    assert.ok(DECORATE.includes(`Actor ${b.cls}`));
  }
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(BARRELS.every((b) => b.at[1] - s.y >= 256));
  assert.ok(buildFastPk3().toString("latin1").includes("decorate.txt"));
});

test("the Fast cycle is the keep barrel's, the flip turns ALWAYSFAST on after a tic", () => {
  assert.ok(DECORATE.includes(`BAR1 A ${CYCLE[0]} Fast\n    BAR1 B ${CYCLE[1]} Fast\n    Loop`));
  assert.ok(DECORATE.includes("Actor ZxFastFlip : ZxFastKeep 20492"));
  assert.ok(DECORATE.includes(
    "BAR1 A 1\n    BAR1 A 0 A_ChangeFlag(\"ALWAYSFAST\", true)\n    Goto Cycle"));
  assert.ok(DECORATE.includes(`BAR1 A random(${RANDOM[0]}, ${RANDOM[1]})`));
  assert.ok(!/ALWAYSFAST|NEVERFAST/.test(DECORATE.split("Actor ZxFastFlip")[0]));
});

test("the configs are legacy, then level 3, and the run is twenty seconds", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_classcensus), [undefined, 1]);
  assert.equal(RUN_TICS, 700);
});

test("censusLines takes each listed class's counts and reasons, a reason named in words", () => {
  const log = ["fua_snap_unwalkable ZxFast", line("ZxFastFlip", 40, 80, ", no base 2, diverged 38"),
    line("ZxFastRandom", 70, 90, ", phase 255 1, random 69"), "  DoomImp  3 of 4 decisions",
    "fua_snap_unwalkable: 2 classes listed, over this report window"].join("\r\n");
  assert.deepEqual(censusLines(log), {
    ZxFastFlip: { under: 40, decisions: 80, reasons: { "no base": 2, diverged: 38 } },
    ZxFastRandom: { under: 70, decisions: 90, reasons: { "phase 255": 1, random: 69 } },
  });
  assert.deepEqual(censusLines(""), {});
});

test("censusFaults passes an unlisted or seldom diverged Fast barrel and a full random line",
  () => {
    const random = { under: 60, decisions: MIN_DECISIONS, reasons: { random: 60 } };
    assert.deepEqual(censusFaults({ ZxFastRandom: random }), []);
    const few = { under: 8, decisions: 80, reasons: { diverged: 8 } };
    assert.deepEqual(censusFaults({ ZxFastRandom: random, ZxFastKeep: few, ZxFastFlip: few }), []);
  });

test("censusFaults fails a missing or short random line and a Fast barrel past the share", () => {
  assert.match(censusFaults({})[0], /lists no decisions for ZxFastRandom, under 50/);
  const short = { under: 10, decisions: MIN_DECISIONS - 1, reasons: { random: 10 } };
  assert.match(censusFaults({ ZxFastRandom: short })[0], /lists 49 decisions/);
  const random = { under: 60, decisions: 90, reasons: { random: 60 } };
  const many = { under: 9, decisions: 80, reasons: { diverged: 9 } };
  const bad = censusFaults({ ZxFastRandom: random, ZxFastFlip: many, ZxFastKeep: many });
  assert.equal(bad.length, 2);
  assert.match(bad[0], /calls 9 of ZxFastKeep's 80 decisions diverged, over 10%, .*wrong flags/);
  assert.match(bad[1], /ZxFastFlip's 80 .* the class's flags, not the actor's/);
  assert.equal(DIVERGED_SHARE, 0.1);
});

test("censusText gives each barrel's diverged decisions, or that it went unlisted", () => {
  assert.equal(censusText({ ZxFastFlip: { decisions: 80, reasons: { "no base": 2 } },
    ZxFastRandom: { decisions: 90, reasons: { diverged: 1, random: 60 } } }),
  "keep unlisted, flip 0 diverged of 80, random 1 diverged of 90");
  assert.equal(barrel("flip").cls, "ZxFastFlip");
});
