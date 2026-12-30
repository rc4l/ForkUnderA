// [Doruk-Aksoy] Walkers of four paces chase the player down a corridor and up its stairs, stepped tic by tic: one that cl_fua_smoothsteps and its flags pick must be drawn moving on every tic without a jump, at most a step behind where it stands, any other where it stands, and all stand where they do without the setting (features/smooth-steps).
//
// usage:  node scenarios/smoothsteps.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { stepPausedTics } from "../src/shot.mjs";
import { parseCopyReport } from "../src/fixtures.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const LANE = 192, LENGTH = 2400, STAIRS = [700, 732, 764, 796], RISE = 16, START_TIC = 170, TICS = 90;

// [Doruk-Aksoy] Each walker's speed, the tics between its steps and the flag it has, if any; the last calls A_Chase from a state of no tics, before one that lasts.
export const WALKERS = [
  { name: "ZxStepTwo", num: 20360, speed: 10, gap: 2, flag: "FUA_SMOOTHSTEPS", first: 'SARG A 0 A_SpawnItemEx("ZxFollower", 0, 0, 0, 0, 0, 0, 0, SXF_SETMASTER)', see: ["SARG AABBCCDD 2 A_Chase"] },
  { name: "ZxStepThree", num: 20361, speed: 8, gap: 3, see: ["TROO AABBCCDD 3 A_Chase"] },
  { name: "ZxStepFour", num: 20362, speed: 8, gap: 4, flag: "FUA_NOSMOOTHSTEPS", see: ["POSS AABBCCDD 4 A_Chase"] },
  { name: "ZxStepBetween", num: 20363, speed: 12, gap: 5, flag: "FUA_SMOOTHSTEPS", see: ["BOSS A 0 A_Chase", "BOSS A 5", "BOSS B 0 A_Chase", "BOSS B 5"] },
];

// [Doruk-Aksoy] Warped onto the first walker every tic, without a flag of its own.
export const HOST = "ZxStepTwo", FOLLOWS = "ZxFollower";
const FOLLOWER = [`actor ${FOLLOWS}`, "{", "\t+ISMONSTER", "\t+NOINTERACTION", "\t+NOBLOCKMAP", "\tStates", "\t{", "\tSpawn:",
  "\t\tBAL1 A 1 BRIGHT A_Warp(AAPTR_MASTER, 0, 0, 40, 0, WARPF_NOCHECKPOSITION | WARPF_INTERPOLATE)", "\t\tLoop", "\t}", "}", ""].join("\n");

// [Doruk-Aksoy] Script 1 moves the last walker to SPOT, script 2 takes its flag, and script 3 teleports it to TELEPORT_SPOT as a teleport line does (Teleport_Other).
export const MOVED = "ZxStepBetween", MOVED_TID = 11, SPOT = [200, LANE * 3 + 60, 0], TELEPORT_SPOT = [260, LANE * 3 + 120, 0], DEST_TID = 12;
const SCRIPTS = acsScripts([
  { number: 1, open: false, code: [PCD.PUSHNUMBER, MOVED_TID, ...SPOT.flatMap((v) => [PCD.PUSHNUMBER, v * 65536]), PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP, PCD.TERMINATE] },
  { number: 2, open: false, code: [...callFunc(ACSF.SetActorFlag, [MOVED_TID, 0, 0]), PCD.DROP, PCD.TERMINATE] },
  { number: 3, open: false, code: [...callSpecial(SPECIAL.TeleportOther, [MOVED_TID, DEST_TID, 0]), PCD.TERMINATE] },
], ["FUA_SMOOTHSTEPS"]);

export const DECORATE = WALKERS.map(({ name, num, speed, flag, first, see }) => ["actor " + name + " " + num, "{", "\tMonster", "\tHealth 1000", "\tRadius 20", "\tHeight 56", `\tSpeed ${speed}`, ...(flag ? [`\t+${flag}`] : []),
  "\tStates", "\t{", "\tSpawn:", `\t\t${see[0].slice(0, 4)} A 1 A_Look`, "\t\tLoop", "\tSee:", ...(first ? [`\t\t${first}`] : []), "\tWalk:", ...see.map((s) => `\t\t${s}`), "\t\tLoop", "\t}", "}", ""].join("\n")).join("") + FOLLOWER;

// [Doruk-Aksoy] A corridor a lane wide for each walker, all climbing the same stairs to the player's end.
export function buildStepsMap() {
  const m = new UdmfMap(), W = LANE * WALKERS.length, xs = [0, ...STAIRS, LENGTH], tex = { texturemiddle: "STARTAN2" };
  const floors = xs.slice(0, -1).map((_, i) => m.sector({ ...ROOM, heightfloor: i * RISE }));
  floors.forEach((s, i) => {
    m.wall(xs[i], W, xs[i + 1], W, s, tex);
    m.wall(xs[i + 1], 0, xs[i], 0, s, tex);
    if (i > 0) for (let k = WALKERS.length - 1; k >= 0; k--) m.opening(xs[i], LANE * (k + 1), xs[i], LANE * k, floors[i - 1], s, { texturebottom: "STEP1" }, { texturebottom: "STEP1" });
    for (let k = 1; k < WALKERS.length; k++) m.opening(xs[i], LANE * k, xs[i + 1], LANE * k, s, s, {}, {}, { blockmonsters: true });
  });
  for (let k = 0; k < WALKERS.length; k++) {
    m.wall(0, LANE * k, 0, LANE * (k + 1), floors[0], tex);
    m.wall(LENGTH, LANE * (k + 1), LENGTH, LANE * k, floors[floors.length - 1], tex);
    m.thing({ x: 100, y: LANE * k + LANE / 2, angle: 0, type: WALKERS[k].num, ...(WALKERS[k].name === MOVED ? { id: MOVED_TID } : {}) });
  }
  m.thing({ x: TELEPORT_SPOT[0], y: TELEPORT_SPOT[1], angle: 0, type: THING.TeleportDest, id: DEST_TID });
  m.thing({ x: LENGTH - 64, y: W / 2 + 32, angle: 180, type: 1 });
  return m;
}

export const buildStepsWad = () => wad([...mapLumps("MAP01", buildStepsMap(), { behavior: SCRIPTS }), { name: "DECORATE", data: DECORATE }]);

// [Doruk-Aksoy] fua_copy_monsters' lines as each walker's place and its drawn move over the tic.
export function drawnRows(text) {
  const at = String.raw`(-?[\d.]+) (-?[\d.]+) (-?[\d.]+)`, rows = {};
  for (const m of String(text).matchAll(new RegExp(String.raw`copied \d+ (\w+) at ${at} from ${at} to ${at}`, "g"))) {
    const n = m.slice(2).map(Number);
    rows[m[1]] = { at: n.slice(0, 3), from: n.slice(3, 6), to: n.slice(6, 9) };
  }
  return rows;
}

export const ticOf = (text) => Number(/copied tic (\d+)/.exec(String(text))?.[1] ?? NaN);

const far = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);

// [Doruk-Aksoy] A walker's tics judged: `smooth` moves on every tic it is on its way, and either way it is drawn without a jump and never further behind than a step and the lag one more adds.
export function judgeWalker({ name, speed, gap }, tics, smooth) {
  const faults = [], rows = tics.map((t) => t[name]);
  if (rows.some((r) => !r)) return [`${name} was not listed on every tic`];
  let still = 0, jumps = 0, behind = 0;
  rows.forEach((r, i) => {
    if (far(r.from, r.to) < 0.01) still++;
    if (i && far(rows[i - 1].to, r.from) > 0.01) jumps++;
    behind = Math.max(behind, far(r.to, r.at));
  });
  const walked = rows.reduce((sum, row, i) => sum + (i ? far(rows[i - 1].at, row.at) : 0), 0);
  if (walked < speed * 5) faults.push(`${name} walked only ${walked.toFixed(0)} units`);
  if (jumps) faults.push(`${name} was drawn jumping ${jumps} times`);
  if (behind > (smooth ? speed * 1.01 : 0.01)) faults.push(`${name} was drawn ${behind.toFixed(1)} units behind`);
  if (smooth && still > rows.length * 0.1) faults.push(`${name} was drawn still on ${still} of ${rows.length} tics`);
  if (!smooth && still < rows.length * (1 - 1 / gap) * 0.8) faults.push(`${name} was drawn still on only ${still} of ${rows.length} tics without the setting`);
  return faults;
}

// [Doruk-Aksoy] The follower must be drawn over its host on every tic, both as the tic begins and as it ends.
export function judgeFollower(tics) {
  const off = tics.filter((t) => !t[FOLLOWS] || !t[HOST] || far(t[FOLLOWS].from, t[HOST].from) > 0.01 || far(t[FOLLOWS].to, t[HOST].to) > 0.01).length;
  return off ? [`${FOLLOWS} was drawn off ${HOST} on ${off} of ${tics.length} tics`] : [];
}

// [Doruk-Aksoy] The tic a script moved the walker on must draw it where it stands, without the glide it had.
export function judgeMoved(tics, spot = SPOT, how = "a script moved") {
  const t = tics.map((row) => row[MOVED]).find((r) => r && far(r.at, spot) < 0.01);
  if (!t) return [`${MOVED} was never seen standing on the spot ${how} it to`];
  return far(t.from, t.at) > 0.01 || far(t.to, t.at) > 0.01 ? [`${MOVED} was drawn ${far(t.from, t.at).toFixed(1)} units off the spot ${how} it to`] : [];
}

// [Doruk-Aksoy] Whether a walker's steps are smoothed at a cl_fua_smoothsteps setting.
export const glides = ({ flag }, setting) => (setting === 1 ? flag === "FUA_SMOOTHSTEPS" : setting === 2 && flag !== "FUA_NOSMOOTHSTEPS");

// [Doruk-Aksoy] The map restarted at one level of the setting and judged from the same tic with the same random numbers every time, so the walkers' places can be compared.
async function judgeLevel(c, setting, { step, exec, settle }) {
  for (const cmd of [`cl_fua_smoothsteps ${setting}`, "rngseed set 4242", "map MAP01"]) await exec(c, cmd);
  await settle(c);
  await c.rpc("sim.pause", {});
  const now = ticOf(await exec(c, "fua_copy_monsters"));
  if (!(now < START_TIC)) return { faults: [`paused at tic ${now}, past ${START_TIC}`] };
  await step(c, START_TIC - now);
  const watch = async (n) => {
    const rows = [];
    for (let i = 0; i < n; i++) {
      await step(c, 1);
      rows.push(drawnRows(await exec(c, "fua_copy_monsters")));
    }
    return rows;
  };
  const tics = await watch(TICS);
  await exec(c, "puke 1");
  const moved = await watch(8);
  await exec(c, "puke 3");
  const teleported = await watch(8);
  const faults = WALKERS.flatMap((w) => judgeWalker(w, tics, glides(w, setting)));
  faults.push(...judgeFollower(tics), ...judgeMoved(moved), ...judgeMoved(teleported, TELEPORT_SPOT, "a teleport took"));
  if (setting === 1) {
    await exec(c, "puke 2");
    await step(c, 20);
    faults.push(...judgeWalker(WALKERS.find((w) => w.name === MOVED), await watch(40), false).map((f) => `its flag taken, ${f}`));
  }
  await c.rpc("sim.resume", {});
  return { faults, places: JSON.stringify(tics.map((t) => WALKERS.map((w) => t[w.name] && t[w.name].at))) };
}

// [Doruk-Aksoy] Two seconds of the walk with every drawn record held to one taken afresh from the live game, which a glide must not make differ.
async function copyFaults(c, { exec, settle }) {
  await exec(c, "fua_copy_check 1");
  await exec(c, "fua_copy_report");
  await settle(c, 2000);
  const r = parseCopyReport(await exec(c, "fua_copy_report"));
  await exec(c, "fua_copy_check 0");
  return !r.walked ? ["the drawn copy was not checked"] : r.differed ? [`${r.differed} of ${r.walked} drawn records differed from the live game`] : [];
}

const settleInLevel = (c, ms = 700) => cap.sleep(ms).then(() => cap.waitInLevel(c, 30000));

// [Doruk-Aksoy] Every level in one launch, since a run on another renderer has just the one.
export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const use = { step: stepPausedTics, exec: (cc, text) => cap.exec(cc, text, { quietMs: 60 }), settle: settleInLevel, ...deps };
  const levels = [];
  for (const setting of [0, 1, 2]) levels.push(await judgeLevel(c, setting, use));
  const faults = levels.flatMap(({ faults: found, places }, k) => [...found, ...(places !== levels[0].places ? ["the walkers stood elsewhere than without the setting"] : [])].map((f) => `at ${k}: ${f}`));
  faults.push(...await copyFaults(c, use));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: ${WALKERS.length} walkers over ${TICS} tics at each of ${levels.length} levels`, failed: 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "smoothsteps", wad: buildStepsWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
