// [Kaori-Chani] netposeframe's map, actors and script, the frame pose lines read, and the verdict.
import { test } from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { WALKER_ED, GUNNER_ED, CHARGER_ED, ROOMS, GUNNER_X, GUNNER_YS, LEAVE_SPOTS, LEAVE_TID,
  STEPS, STEP, EVERY, LEAVE_AFTER, LEAVE_GAP, KINDS, REPORTED, STATS_S, TICRATE, CONFIGS, DECORATE,
  SCRIPTS, buildPoseFrameMap, buildPoseFramePk3, readPose, judgePose }
  from "../scenarios/netposeframe.mjs";

// [Kaori-Chani] The lines as this commit's engine prints them (ComputePoseCellText).
const head = (frames, mirrors, ms) =>
  `[snap] frame pose: ${frames} frames, ${mirrors} mirrors a frame, ${ms} ms a frame`;
const cell = (kind, [frames, moving, still, unsampledFrames, mean, most, visits, unsampled,
  anchored, gaveUp]) => `[snap] frame pose ${kind}: ${frames} frames, ${moving} moving, ${still} `
  + `drawn still while moving, ${unsampledFrames} unsampled, the drawn place ${mean} u off its pose`
  + ` on average and ${most} at most | at the fills ${visits} visits, ${unsampled} unsampled, `
  + `${anchored} anchored, ${gaveUp} gave up`;
const windowOf = (still) => [head(560, "12.5", "0.040"),
  ...["walker", ...KINDS].map((k) => cell(k, [560, 500, still, 0, "0.50", "2.00", 70, 1, 60, 2]))]
  .join("\n");

const inside = ([x0, y0, x1, y1], x, y) => x > x0 && x < x1 && y > y0 && y < y1;

test("each actor stands in its own room, none of the rooms overlapping", () => {
  const m = buildPoseFrameMap();
  const at = (type) => m.things.filter((t) => t.type === type);
  assert.ok(at(1).every((t) => inside(ROOMS.start, t.x, t.y)));
  assert.ok(at(WALKER_ED).every((t) => inside(ROOMS.walker, t.x, t.y)));
  assert.deepEqual(at(GUNNER_ED).map((t) => [t.x, t.y, t.angle]),
    GUNNER_YS.map((y) => [GUNNER_X, y, 0]));
  assert.ok(at(GUNNER_ED).every((t) => inside(ROOMS.missiles, t.x, t.y)));
  assert.ok(at(CHARGER_ED).length === 1 && inside(ROOMS.charge, at(CHARGER_ED)[0].x,
    at(CHARGER_ED)[0].y));
  assert.ok(LEAVE_SPOTS.every(([x, y]) => inside(ROOMS.leavers, x - 20, y)
    && inside(ROOMS.leavers, x + STEPS * STEP + 20, y)), "every step stays inside the pen");
  const rooms = Object.values(ROOMS);
  for (const [i, a] of rooms.entries()) for (const b of rooms.slice(i + 1))
    assert.ok(a[2] <= b[0] || b[2] <= a[0] || a[3] <= b[1] || b[3] <= a[1], `${a} and ${b}`);
  assert.ok(buildPoseFramePk3().toString("latin1").includes("decorate.txt"));
});

test("the walkers wander, the gunners fire straight, and the charger turns to charge again", () => {
  assert.match(DECORATE, /POSS AABBCCDD 3 A_Wander\n\s*Loop/);
  assert.match(DECORATE, /Actor ZxPoseLeaver\n\{\n  Radius 20\n  Height 56[^]*POSS A 10\n\s*Loop/);
  assert.match(DECORATE, /A_SpawnProjectile\("ZxPoseBall", 32, 0, 0, CMF_AIMDIRECTION\)\n\s*Loop/);
  assert.match(DECORATE, /Actor ZxPoseCharger : LostSoul 20683/);
  assert.match(DECORATE, /See:\n\s*SKUL A 0 A_SetAngle\(angle \+ 180\)\n/);
  assert.match(DECORATE, /A_ChangeFlag\("SKULLFLY", 1\)\n\s*SKUL A 1 A_ChangeVelocity\(10,/);
});

test("the script spawns each leaver, steps them, removes them a tic on, and starts over", () => {
  const code = SCRIPTS[0].code;
  assert.equal(code.filter((w) => w === 149).length, LEAVE_SPOTS.length);
  assert.equal(code.filter((w) => w === PCD.SETACTORPOSITION).length, STEPS * LEAVE_SPOTS.length);
  const delays = code.flatMap((w, i) => (w === PCD.DELAYDIRECT ? [code[i + 1]] : []));
  assert.deepEqual(delays, [...Array(STEPS).fill(EVERY), LEAVE_AFTER, LEAVE_GAP]);
  assert.equal(SPECIAL.Thing_Remove, 132);
  const removes = LEAVE_SPOTS.map((_, k) => code.findIndex((w, i) => w === LEAVE_TID + k
    && code[i + 1] === PCD.LSPEC1 && code[i + 2] === SPECIAL.Thing_Remove));
  assert.ok(removes.every((i) => i > code.lastIndexOf(PCD.SETACTORPOSITION)));
  assert.deepEqual(REPORTED, ["walker", ...KINDS, "other"]);
  const step = code.indexOf(PCD.SETACTORPOSITION);
  assert.deepEqual(code.slice(step - 16, step), [PCD.PUSHNUMBER, LEAVE_TID, PCD.PUSHNUMBER,
    LEAVE_TID, PCD.GETACTORX, PCD.PUSHNUMBER, STEP * 65536, PCD.ADD, PCD.PUSHNUMBER, LEAVE_TID,
    PCD.GETACTORY, PCD.PUSHNUMBER, LEAVE_TID, PCD.GETACTORZ, PCD.PUSHNUMBER, 0]);
  assert.deepEqual(code.slice(-5), [PCD.DELAYDIRECT, LEAVE_GAP, PCD.GOTO, 8, PCD.TERMINATE]);
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.lag, c.serverCvars.fua_snap_nolegacy,
    c.clientCvars.fua_csnap_smooth_entities]),
    [["level3-lan-smoothall", undefined, 3, 2], ["level3-ping40-smoothall", "40", 3, 2]]);
});

test("the frame pose lines are summed over the windows, each kind apart", () => {
  const pose = readPose(`${windowOf(0)}\nnoise\n${head(280, "10.0", "0.100")}\n`
    + cell("leave", [100, 80, 7, 3, "1.00", "4.50", 20, 2, 15, 1]));
  assert.equal(pose.windows, 2);
  assert.equal(pose.frames, 840);
  assert.ok(Math.abs(pose.mirrors / pose.frames - (560 * 12.5 + 280 * 10) / 840) < 1e-9);
  assert.ok(Math.abs(pose.ms / pose.frames - (560 * 0.04 + 280 * 0.1) / 840) < 1e-9);
  assert.deepEqual(pose.kinds.leave, { frames: 660, moving: 580, still: 7, unsampledFrames: 3,
    offSum: 560 * 0.5 + 100, offMax: 4.5, visits: 90, unsampled: 3, anchored: 75, gaveUp: 3,
    heldReach: 0, heldRecord: 0, drawnMissed: 0, posedMissed: 0 },
    "pose 3's lines, with no held counts");
  assert.equal(pose.kinds.walker.frames, 560);
  assert.equal(readPose("nothing here"), null);
  assert.equal(readPose(undefined), null);
});

test("a client passes with every kind moving and none drawn still, and fails otherwise", () => {
  const frames = STATS_S * TICRATE * 4;
  const pass = judgePose(readPose(windowOf(0).replace("560 frames,", `${frames} frames,`)));
  assert.deepEqual(pass.faults, []);
  assert.match(pass.figures, /^4\.0 frames a tic, 12\.5 mirrors and 0\.040 ms a frame; /);
  assert.match(pass.figures, /; walker 0\/500 moving frames still, off 0\.50 u \(most 2\.00\)/);
  assert.deepEqual(judgePose(readPose(windowOf(0).replace("560 frames,", `${frames} frames,`)
    .replace(/walker: 560 frames, 500 moving, 0/, "walker: 560 frames, 500 moving, 9"))).faults, [],
    "the walker is only reported");
  assert.match(pass.figures, /at the fills 2\/60 anchors gave up and 1\/70 samples failed; /);
  assert.match(pass.figures, /; other none$/);

  const still = judgePose(readPose(windowOf(3).replace("560 frames,", `${frames} frames,`)));
  assert.deepEqual(still.faults, KINDS.map((k) => `${k}: 3 of 500 moving frames drawn still`));

  const slow = judgePose(readPose(head(STATS_S * TICRATE, "1.0", "0.010")));
  assert.deepEqual(slow.faults, ["1.00 frames a tic, not more than one",
    ...KINDS.map((k) => `no ${k} moved on a measured frame`)]);
  assert.match(slow.figures, /walker none/);

  assert.deepEqual(judgePose(null).faults,
    ["no [snap] frame pose line, so its pose source never ran"]);
});

test("pose 4's cells add the frames held at a trace's reach and at an untraced record", () => {
  const line = `${head(70, "3.0", "0.020")}\n`
    + `${cell("missile", [70, 60, 0, 0, "0.10", "0.50", 35, 0, 30, 0])} | held 4 frames at the `
    + "trace's reach, 5 at the newest record";
  const pose = readPose(line);
  assert.equal(pose.kinds.missile.heldReach, 4);
  assert.equal(pose.kinds.missile.heldRecord, 5);
  assert.equal(pose.kinds.missile.visits, 35);
  const { figures } = judgePose(pose);
  assert.match(figures, /missile 0\/60 moving frames still, off 0\.10 u \(most 0\.50\), 0 /);
  assert.match(figures, /0 unsampled frames, 4 held at the reach and 5 at the record, /);
});

test("pose 5's cells add the records the last fill lacked for the measure or the write", () => {
  const line = `${head(70, "3.0", "0.020")}\n`
    + `${cell("leave", [70, 60, 0, 0, "0.10", "0.50", 0, 0, 0, 0])} | held 0 frames at the `
    + "trace's reach, 0 at the newest record | records missed: 2 drawn, 3 posed";
  const k = readPose(line).kinds.leave;
  assert.deepEqual([k.heldReach, k.drawnMissed, k.posedMissed, k.frames], [0, 2, 3, 70]);
  assert.match(judgePose(readPose(line)).figures, /0 at the record, 2 draws and 3 poses missed, /);
});
