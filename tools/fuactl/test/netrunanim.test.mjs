import { test } from "node:test";
import assert from "node:assert/strict";
import { CLASS, decorate, SAMPLES, MAX_A_SHARE, CONFIGS, drawnRow, judgeFrames, buildRunAnimPk3 } from "../scenarios/netrunanim.mjs";

test("the configs are legacy and the snapshot at levels 2 and 3, then levels 2 and 3 with a rest ending in Stop", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers, Boolean(c.wad)]),
    [["legacy", 1, 1, false], ["snap2", 1, 1, false], ["snap3", 1, 1, false], ["snap2stop", 1, 1, true], ["snap3stop", 1, 1, true]]);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 0);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
  assert.equal(CONFIGS[4].serverCvars.fua_snap_nolegacy, 3);
});

// [Doruk-Aksoy] The class's run must end in Spawn's final frame, or the scenario tests a looping See as every stock class has.
test("the player class runs See once into Spawn's final frame", () => {
  assert.match(decorate(), new RegExp(`actor ${CLASS} : DoomPlayer`));
  assert.match(decorate(), /PLAY A -1\s+Goto Spawn/);
  assert.match(decorate(), /PLAY D 6\s+Goto Spawn/);
  assert.ok(buildRunAnimPk3().length > 0);
});

// [Doruk-Aksoy] The Stop rest has no successor, so no walk from it reaches it again.
test("the Stop variant's rest ends in Stop and keeps the same run", () => {
  assert.match(decorate("stop"), /Spawn:\s+PLAY A -1\s+Stop/);
  assert.match(decorate("stop"), /PLAY D 6\s+Goto Spawn/);
  assert.ok(buildRunAnimPk3("stop").length > 0);
});

test("an instance's row for a player is its mirror where it holds one, else its own copy", () => {
  const copy = { player: 0, sprite: "PLAYA1" };
  const mirror = { player: 0, sprite: "PLAYB1", mirror: 1 };
  const other = { player: 1, sprite: "PLAYC1" };
  assert.equal(drawnRow([copy, mirror, other], 0), mirror);
  assert.equal(drawnRow([copy, other], 0), copy);
  assert.equal(drawnRow([other], 0), null);
  assert.equal(drawnRow(undefined, 0), null);
});

test("a cycling run passes", () => {
  const frames = Array.from({ length: SAMPLES }, (_, i) => "ABCD"[Math.floor(i / 6) % 4]);
  assert.deepEqual(judgeFrames(frames), []);
});

test("a glide held on one frame fails on both counts", () => {
  assert.deepEqual(judgeFrames(Array(SAMPLES).fill("A")), ["drew only frame A while it walked", "held frame A in 100% of samples"]);
});

test("two frames fail, and A past its share fails", () => {
  assert.deepEqual(judgeFrames(Array(SAMPLES).fill("B").map((f, i) => (i % 2 ? "C" : f))), ["drew only frames BC while it walked"]);
  const heavy = Math.ceil(SAMPLES * MAX_A_SHARE) + 1;
  const frames = [...Array(heavy).fill("A"), ...Array.from({ length: SAMPLES - heavy }, (_, i) => "BCD"[i % 3])];
  assert.deepEqual(judgeFrames(frames), [`held frame A in ${Math.round((heavy / SAMPLES) * 100)}% of samples`]);
});

test("too few samples fail before any frame is judged", () => {
  assert.deepEqual(judgeFrames(["A", "B", "C"]), ["drew the player in only 3 samples"]);
});
