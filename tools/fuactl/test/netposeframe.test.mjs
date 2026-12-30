// [Kaori-Chani] netposeframe's map, actors and script, the frame pose lines read, and the verdict.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { WALKER_ED, GUNNER_ED, CHARGER_ED, ROOMS, GUNNER_X, GUNNER_YS, LEAVE_SPOTS, LEAVE_TID,
  STEPS, STEP, EVERY, LEAVE_AFTER, LEAVE_GAP, KINDS, REPORTED, STATS_S, TICRATE, CONFIGS, DECORATE,
  SCRIPTS, buildPoseFrameMap, buildPoseFramePk3, readPose, judgePose, readLeaves, judgeLeaves,
  burstTillCaught, BURST_TRIES,
  CYCLE_TICS, BURST_PING, BURST_MS, TARGET_AT, TARGET_TID, SHOT_SCRIPT, TARGET_STAND, TARGET_PACE,
  TARGET_LEAVE, TARGET_GAP, TARGET_STEP, judgeShotHolds, steadyShots, GUN, GUN_SCRIPT, FIRE_MS,
  FIRE_WINDOWS, SHOTS_KEPT, MIN_HOLDS, PCD_SETWEAPON, STRINGS,
  PAUSES_TOLD, pausesIn, lateFills } from "../scenarios/netposeframe.mjs";
import { SCRIPT } from "../src/acs.mjs";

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
    c.clientCvars?.fua_csnap_smooth_entities, !!c.burst, !!c.shot, !!c.threaded]),
    [["level3-lan-smoothall", undefined, 3, 2, false, false, false],
      ["level3-ping40-smoothall", "40", 3, 2, false, false, false],
      ["level3-lan-burst", undefined, 3, undefined, true, false, false],
      ["level3-lan-shot", undefined, 3, 2, false, true, false],
      ["level3-lan-shot-threaded", undefined, 3, 2, false, true, true]]);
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

// [Kaori-Chani] The leave log's lines as this commit's engine prints them.
const leaveLine = (id, newest, drawn, way) => `leavelog: id ${id} leaves at tic 526: newest x `
  + `${newest} at tic 525, renderMS 18000, posAheadMS 0, sampled x ${newest}, offset 0.00 (owed `
  + `0.00), drawn off ${Math.abs(newest - drawn).toFixed(2)}, drawn x ${drawn}: ${way}`;
const endLine = (id, way, x) => `leavelog: id ${id} hold ends (${way}) at tic 530 after 4 `
  + `frames, last drawn x ${x}`;

test("the burst holds each client's packets past a whole leaver cycle", () => {
  assert.ok(BURST_MS > CYCLE_TICS * 1000 / TICRATE);
  assert.ok(BURST_PING / 2 > BURST_MS, "each way's hold outlasts the burst");
});

test("the leave log is read in order, each hold's end matched to its leave", () => {
  const leaves = readLeaves([leaveLine(147, "1432.00", "1352.00", "held"), "noise",
    `[12:00:01] ${leaveLine(148, "1656.00", "1656.00", "never held")}`,
    endLine(147, "landed", "1432.00"), endLine(149, "landed", "1.00")].join("\n"));
  assert.deepEqual(leaves, [
    { id: 147, tic: 526, newest: 1432, drawn: 1352, held: true,
      end: { way: "landed", tic: 530, x: 1432 } },
    { id: 148, tic: 526, newest: 1656, drawn: 1656, held: false, end: null }]);
});

test("a client passes when every leave goes at its record, the burst's ones held home", () => {
  const home = judgeLeaves(readLeaves([leaveLine(147, "1432.00", "1352.00", "held"),
    endLine(147, "landed", "1432.00"), leaveLine(148, "1656.00", "1656.00", "never held")]
    .join("\n")));
  assert.deepEqual(home.faults, []);
  assert.equal(home.figures, "2 leaves, 1 in the burst, 1 held");

  const short = judgeLeaves(readLeaves(leaveLine(147, "1432.00", "1352.00", "never held")));
  assert.deepEqual(short.faults, ["id 147 went 80.00 u from its record, never held"]);
  const ended = judgeLeaves(readLeaves([leaveLine(147, "1432.00", "1352.00", "held"),
    endLine(147, "the cap", "1412.00")].join("\n")));
  assert.deepEqual(ended.faults, ["id 147's hold ended (the cap) 20.00 u short"]);
  const none = judgeLeaves(readLeaves(leaveLine(148, "1656.00", "1656.00", "never held")));
  assert.deepEqual(none.faults,
    ["no leave was drawn half a step short, so the burst missed every leave"]);
});

test("it bursts till each client caught a leave, and fails if none did by the limit", async () => {
  const bursts = async (catches) => {
    let n = 0;
    const { made, judged } = await burstTillCaught(async () => { n++; },
      () => catches.map((at) => judgeLeaves(readLeaves(
        leaveLine(147, "1432.00", (n >= at) ? "1352.00" : "1432.00", "held")))));
    assert.equal(made, n);
    return [made, judged.map((j) => j.faults.length)];
  };
  assert.deepEqual(await bursts([1, 1]), [1, [0, 0]]);
  assert.deepEqual(await bursts([1, 3]), [3, [0, 0]]);
  assert.deepEqual(await bursts([1, BURST_TRIES + 1]), [BURST_TRIES, [0, 1]]);
});

test("the target stands on the player's line of fire, solid and shootable, never thrust", () => {
  const start = buildPoseFrameMap().things.find((t) => t.type === 1);
  assert.deepEqual([start.x, start.angle], [TARGET_AT[0], 90], "the player faces it, north");
  assert.ok(inside(ROOMS.start, TARGET_AT[0] - 20, TARGET_AT[1] - 20)
    && inside(ROOMS.start, TARGET_AT[0] + 20, TARGET_AT[1] + 2 * TARGET_STEP + 20));
  assert.match(DECORATE, /Actor ZxPoseTarget\n\{[^}]*\+SHOOTABLE\n\s*\+SOLID\n\s*\+DONTTHRUST/);
  assert.ok(CONFIGS.filter((c) => c.shot).every((c) => c.clientCvars.cl_clientsidepuffs === 1));
});

test("the shot script stands the target, steps it twice and removes it a tic later", () => {
  const s = SCRIPTS[1];
  assert.deepEqual([s.number, s.type], [SHOT_SCRIPT, SCRIPT.CLOSED]);
  const start = SCRIPTS[0].code.length, code = s.code(start);
  assert.equal(code.filter((w) => w === 149).length, 1);
  assert.equal(code.filter((w) => w === PCD.SETACTORPOSITION).length, 2);
  const delays = code.flatMap((w, i) => (w === PCD.DELAYDIRECT ? [code[i + 1]] : []));
  assert.deepEqual(delays, [TARGET_STAND, TARGET_PACE, TARGET_LEAVE, TARGET_GAP]);
  // [Kaori-Chani] The engine's tics within which a script's next move is motion and no teleport.
  const series = Number(readFileSync(new URL("../../../src/zandronum/src/features/net-snapshot/"
    + "computation/teleport_compute.h", import.meta.url), "utf8")
    .match(/#define SNAP_TELEPORT_SERIES_TICS\s+(\d+)/)[1]);
  assert.ok(TARGET_PACE <= series, "the second step is drawn as motion, not a teleport");
  assert.ok(TARGET_LEAVE < TARGET_PACE, "which the smoothing pays over the pace, one tic gone");
  const last = code.lastIndexOf(PCD.SETACTORPOSITION);
  assert.deepEqual(code.slice(last + 1, last + 7), [PCD.DROP, PCD.DELAYDIRECT, TARGET_LEAVE,
    PCD.PUSHNUMBER, TARGET_TID, PCD.LSPEC1]);
  assert.deepEqual(code.slice(last - 8, last - 5), [PCD.PUSHNUMBER, TARGET_STEP * 65536, PCD.ADD]);
  assert.deepEqual(code.slice(-3), [PCD.GOTO, 8 + 4 * start, PCD.TERMINATE]);
  assert.equal(TARGET_STAND + TARGET_PACE + TARGET_LEAVE + TARGET_GAP, 37, "an odd cycle");
});

test("the gun fires a shot a tic, given and selected as the player enters", () => {
  assert.match(DECORATE, /Actor ZxPoseGun : Weapon\n[^]*Fire:\n\s*PISG B 1 A_FireBullets/);
  assert.match(DECORATE, /A_FireBullets\(0, 0, 1, 5, "BulletPuff"\)\n\s*PISG A 0 A_ReFire\n/);
  const s = SCRIPTS[2], g = STRINGS.indexOf(GUN);
  assert.deepEqual([s.number, s.type, GUN], [GUN_SCRIPT, SCRIPT.ENTER, "ZxPoseGun"]);
  assert.deepEqual(s.code, [PCD.PUSHNUMBER, g, PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY,
    PCD.PUSHNUMBER, g, PCD_SETWEAPON, PCD.DROP, PCD.TERMINATE]);
  assert.equal(PCD.GIVEINVENTORY, 143);
  const tics = FIRE_MS * TICRATE / 1000;
  assert.ok(tics < SHOTS_KEPT - 10, "a window's shots all kept");
  assert.ok(tics > 2 * 37 + 10 && FIRE_WINDOWS * 2 >= MIN_HOLDS, "two holds a window at least");
});

const held = (id, tic, end) => ({ id, tic, newest: TARGET_AT[0], drawn: TARGET_AT[0], held: true,
  end: { way: "landed", tic: end, x: TARGET_AT[0] } });
const shot = (n, tic, hitNetId = -1) => ({ n, tic, traced: true, hitNetId });
// [Kaori-Chani] Shots every `every` tics from `from` to `to`, `hit` naming what each one hit.
const fire = (from, to, every = 1, hit = () => -1) => Array.from(
  { length: Math.floor((to - from) / every) + 1 }, (_, k) => shot(k + 1, from + k * every,
    hit(from + k * every)));
// [Kaori-Chani] MIN_HOLDS one-tic holds a 37-tic cycle apart, and a leaver's far off.
const holds = Array.from({ length: MIN_HOLDS },
  (_, k) => held(300 + k, 100 + 37 * k, 101 + 37 * k));
const leaver = { ...held(9, 100, 104), newest: 1432 };

test("a window's count starts once its shots arrive a tic apart", () => {
  assert.deepEqual(steadyShots([shot(3, 20), shot(1, 10), { ...shot(2, 19), traced: false },
    shot(4, 21)]).map((s) => s.n), [3, 4]);
  assert.deepEqual(steadyShots(fire(10, 30, 2)), []);
});

test("a shot inside a target's hold, its leave's tic on, may not hit it", () => {
  const landed = { ...held(400, 500, 501), held: false, end: null };
  const passes = judgeShotHolds([...holds, leaver, landed],
    [{ client: fire(95, 440), server: [] }]);
  assert.deepEqual(passes.faults, []);
  assert.equal(passes.figures, "10 of 11 targets held, 10 with a shot inside, 10 shots inside "
    + "them, 0 hit the held target and 0 the server's, over 1 fire windows with shots 1 tic apart");
  const onLeave = judgeShotHolds(holds, [{ client: fire(95, 440, 1, (t) => (t === 211 ? 303 : -1)),
    server: [] }]);
  assert.deepEqual(onLeave.faults, ["1 of 10 shots inside a hold hit the held target, the first "
    + "shot 117 at tic 211 on id 303, held from tic 211"]);
  const atEnd = judgeShotHolds(holds, [{ client: fire(95, 440, 1, (t) => (t === 101 ? 300 : -1)),
    server: [] }]);
  assert.deepEqual(atEnd.faults, [], "the end tic's fill destroys it before that tic's shots");
});

test("the fixture is invalid off a one-tic cadence or with too few holds covered", () => {
  assert.deepEqual(judgeShotHolds(holds, [{ client: fire(95, 440, 2), server: [] }]).faults,
    ["the gun fired no two shots a tic apart, so the shot tested nothing",
      "0 of 10 target holds had a shot inside, under 10, so the shot tested too little"]);
  const uneven = [shot(1, 95), shot(2, 96), ...fire(98, 440, 2).map((s) => ({ ...s, n: s.n + 2 }))];
  assert.equal(judgeShotHolds(holds, [{ client: uneven, server: [] }]).faults[0],
    "the gun fired every 2 tics, not every tic, so the shot tested nothing");
  assert.deepEqual(judgeShotHolds(holds.slice(0, 3), [{ client: fire(95, 440), server: [] }])
    .faults, ["3 of 3 target holds had a shot inside, under 10, so the shot tested too little"]);
  assert.deepEqual(judgeShotHolds([], [{ client: fire(95, 100), server: [] }]).faults,
    ["no target's leave was held, so the shot tested nothing"]);
});

test("a client's paused mirrors and late snapshots are told, the first few in full", () => {
  assert.equal(pausesIn(null), "");
  assert.equal(pausesIn("x\npauselog: id 9 held\r\nleavelog: id 1\n"), "id 9 held");
  const many = Array.from({ length: PAUSES_TOLD + 2 }, (_, k) => `pauselog: id ${k}`).join("\n");
  assert.match(pausesIn(many), /^id 0; id 1; .*id 5; and 2 more$/);
  assert.equal(lateFills(""), "0 of 0 fills had a newer snapshot come before the next");
  const told = "[snap] late snapshots: 1 of 70 fills had a newer one before the next\n";
  assert.match(lateFills(told + told), /^2 of 140 fills/);
});
