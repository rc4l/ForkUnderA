// [Doruk-Aksoy] A_fua_Chase's walkers in lanes before a still player, stepped tic by tic, each judged by one thing the function promises: its turn rate and any angle, its own speed, lining a shot up, keeping its distance, sidestepping and groups out of step (features/fine-chase).
//
// usage:  node scenarios/finechase.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { stepPausedTics } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const LANE = 384, LENGTH = 2400, TICS = 340, WAKE_TIC = 140, WATCH_TIC = WAKE_TIC - 6, PLAYER_X = LENGTH - 64;

// [Doruk-Aksoy] Each kind's chase, its Speed, and where in its lane it starts, facing away from the player; its missile state never turns it.
export const KINDS = [
  { name: "FzTurn", num: 20370, speed: 8, at: [[1500, 0]], chase: 'A_fua_Chase("", "", CHF_FUA_NOSWAY)' },
  { name: "FzSpeed", num: 20371, speed: 12, at: [[1500, 0]], chase: 'A_fua_Chase("", "", CHF_FUA_NOSWAY, 12, 3)' },
  { name: "FzAim", num: 20372, speed: 8, at: [[1500, 0]], fires: true, chase: 'A_fua_Chase("", "Missile", CHF_DONTMOVE, 1)' },
  { name: "FzSide", num: 20375, speed: 8, at: [[1400, 0]], chase: 'A_fua_Chase("", "", CHF_FUA_SIDESTEP)' },
  { name: "FzKeep", num: 20374, speed: 8, at: [[2000, 0]], chase: 'A_fua_Chase("", "", 0, 12, 0, 24, 600)' },
  { name: "FzSnap", num: 20373, speed: 8, at: [[1500, 0]], fires: true, chase: 'A_fua_Chase("", "Missile", CHF_DONTMOVE | CHF_FUA_NOAIMTURN, 1)' },
  { name: "FzGroup", num: 20376, speed: 4, at: [-140, -84, -28, 28, 84, 140].map((y) => [1200, y]), chase: 'A_fua_Chase("", "")' },
  { name: "FzMarch", num: 20377, speed: 4, at: [-140, -84, -28, 28, 84, 140].map((y) => [1200, y]), chase: 'A_fua_Chase("", "", CHF_FUA_NOSTAGGER)' },
];
export const STEP_TICS = 4, KEEP = 600;
const MISSILE_FRAME = 5;

export const DECORATE = KINDS.map(({ name, num, speed, chase, fires }) => `actor ${name} ${num}
{
	Monster
	Health 1000
	Radius 20
	Height 56
	Speed ${speed}
	ReactionTime 0
	+LOOKALLAROUND
	+SYNCHRONIZED
${fires ? "	+MISSILEMORE\n	+MISSILEEVENMORE\n	MinMissileChance 0\n" : ""}	States
	{
	Spawn:
		CPOS A ${WAKE_TIC}
		CPOS A 5 A_Look
		Wait
	See:
		CPOS AABBCCDD ${STEP_TICS} ${chase}
		Loop
	Missile:
		CPOS F 35
		Goto See
	}
}
`).join("");

export const laneY = (k) => LANE * k + LANE / 2;
export const PLAYER = [PLAYER_X, laneY(KINDS.findIndex((k) => k.name === "FzSide"))];

// [Doruk-Aksoy] One hall with the player at the end of the sidestepper's lane, which so has room on both sides, and lanes only monsters are kept in.
export function buildMap() {
  const m = new UdmfMap(), W = LANE * KINDS.length, tex = { texturemiddle: "STARTAN2" }, s = m.sector(ROOM);
  m.wall(0, W, LENGTH, W, s, tex);
  m.wall(LENGTH, W, LENGTH, 0, s, tex);
  m.wall(LENGTH, 0, 0, 0, s, tex);
  m.wall(0, 0, 0, W, s, tex);
  for (let k = 1; k < KINDS.length; k++) m.opening(32, LANE * k, LENGTH - 160, LANE * k, s, s, {}, {}, { blockmonsters: true });
  KINDS.forEach(({ num, at }, k) => at.forEach(([x, dy]) => m.thing({ x, y: laneY(k) + dy, angle: 180, type: num })));
  m.thing({ x: PLAYER[0], y: PLAYER[1], angle: 180, type: 1 });
  return m;
}

export const buildWad = () => wad([...mapLumps("MAP01", buildMap()), { name: "DECORATE", data: DECORATE }]);

// [Doruk-Aksoy] fua_copy_monsters' lines by actor: where it stands and faces, what it is drawn facing as the tic begins and ends, and its frame.
export function rowsOf(text) {
  const n = String.raw`(-?[\d.]+)`, rows = {};
  for (const m of String(text).matchAll(new RegExp(String.raw`copied (\d+) (\w+) at ${n} ${n} .*? facing ${n} from ${n} to ${n} frame (\d+)`, "g"))) {
    const [x, y, facing, from, to, frame] = m.slice(3).map(Number);
    rows[`${m[2]}#${m[1]}`] = { x, y, facing, from, to, frame };
  }
  return rows;
}

export const apart = (a, b) => ((a - b + 540) % 360) - 180;
const facingPlayer = (r) => (Math.atan2(PLAYER[1] - r.y, PLAYER[0] - r.x) * 180) / Math.PI;
const offPlayer = (r) => Math.abs(apart(facingPlayer(r), r.facing));
const gone = (r) => Math.hypot(PLAYER[0] - r.x, PLAYER[1] - r.y);
export const tracksOf = (tics, name) => [...new Set(tics.flatMap(Object.keys))].filter((k) => k.startsWith(`${name}#`)).map((k) => tics.map((t) => t[k]).filter(Boolean));
const biggest = (track, of) => Math.max(0, ...track.slice(1).map((r, i) => Math.abs(of(r, track[i]))));

// [Doruk-Aksoy] What each kind did wrong over the watched tics, one judge a kind.
export const JUDGES = {
  FzTurn(track) {
    const faults = [], turn = biggest(track, (r, l) => apart(r.facing, l.facing)), drawn = Math.max(...track.map((r) => Math.abs(apart(r.to, r.from))));
    if (turn > 12 * STEP_TICS + 0.1) faults.push(`turned ${turn.toFixed(1)} degrees in one step`);
    if (turn < 12 * STEP_TICS - 1) faults.push(`turned only ${turn.toFixed(1)} degrees a step from facing away`);
    if (drawn > 12.5) faults.push(`was drawn turning ${drawn.toFixed(1)} degrees in one tic`);
    if (track.slice(1).some((r, i) => Math.abs(apart(r.from, track[i].to)) > 0.1)) faults.push("was drawn turning in jumps");
    if (!track.some((r) => Math.abs(r.facing / 45 - Math.round(r.facing / 45)) > 0.1 && offPlayer(r) < 1)) faults.push("never faced the player at an angle of its own");
    if (gone(track[0]) - gone(track[track.length - 1]) < 200) faults.push("came no nearer");
    return faults;
  },
  FzSpeed(track) {
    const step = biggest(track, (r, l) => Math.hypot(r.x - l.x, r.y - l.y));
    return Math.abs(step - 3) > 0.1 ? [`walked ${step.toFixed(1)} units a step, not 3`] : [];
  },
  FzAim(track) {
    const fired = track.findIndex((r) => r.frame === MISSILE_FRAME);
    if (fired < 1) return ["never fired"];
    const turn = biggest(track, (r, l) => apart(r.facing, l.facing));
    return [...(offPlayer(track[fired]) > 1 ? [`fired ${offPlayer(track[fired]).toFixed(0)} degrees off the player`] : []),
      ...(turn > 24 * STEP_TICS + 0.1 || turn < 24 * STEP_TICS - 1 ? [`lined up by ${turn.toFixed(1)} degrees a step, not ${24 * STEP_TICS}`] : [])];
  },
  FzSnap(track) {
    const fired = track.find((r) => r.frame === MISSILE_FRAME);
    return !fired ? ["never fired"] : offPlayer(fired) < 90 ? [`had turned to ${offPlayer(fired).toFixed(0)} degrees off the player before it fired`] : [];
  },
  FzKeep(track) {
    const end = track.slice(-100), nearest = Math.min(...end.map(gone)), furthest = Math.max(...end.map(gone)), off = Math.max(...end.map(offPlayer));
    return [...(nearest < KEEP - 40 || furthest > KEEP * 1.6 ? [`stood ${nearest.toFixed(0)} to ${furthest.toFixed(0)} units off, not about ${KEEP}`] : []), ...(off > 60 ? [`faced ${off.toFixed(0)} degrees off the player`] : [])];
  },
  FzSide(track) {
    const near = track.filter((r) => gone(r) < 950), ways = near.slice(1).map((r, i) => Math.sign(Math.round(Math.sin(((facingPlayer(near[i]) - (Math.atan2(r.y - near[i].y, r.x - near[i].x) * 180) / Math.PI) * Math.PI) / 180) * Math.hypot(r.x - near[i].x, r.y - near[i].y)))).filter(Boolean);
    const turns = ways.slice(1).filter((w, i) => w !== ways[i]).length, off = Math.max(...track.slice(80).map(offPlayer));
    return [...(ways.length < 15 ? [`sidestepped only ${ways.length} times`] : turns < 1 ? ["kept to one side"] : turns > ways.length / 3 ? [`changed sides ${turns} times in ${ways.length} steps`] : []), ...(off > 60 ? [`faced ${off.toFixed(0)} degrees off the player`] : [])];
  },
};
// [Doruk-Aksoy] On how many tics a group's walkers all show the same frame.
export function inStep(tracks) {
  const walks = tracks.map((t) => t.slice(-120));
  return walks[0].filter((r, i) => walks.every((w) => w[i]?.frame === r.frame)).length / walks[0].length;
}

export function judgeTics(tics) {
  const faults = [];
  for (const { name, at } of KINDS) {
    const tracks = tracksOf(tics, name);
    if (tracks.length !== at.length || tracks.some((t) => t.length !== tics.length)) { faults.push(`${name}: ${tracks.length} of ${at.length} were listed on every tic`); continue; }
    if (JUDGES[name]) faults.push(...JUDGES[name](tracks[0]).map((f) => `${name} ${f}`));
  }
  const loose = tracksOf(tics, "FzGroup"), march = tracksOf(tics, "FzMarch");
  if (loose.length && inStep(loose) > 0.2) faults.push(`FzGroup walked in step on ${Math.round(inStep(loose) * 100)}% of tics`);
  if (march.length && inStep(march) < 0.9) faults.push(`FzMarch walked in step on only ${Math.round(inStep(march) * 100)}% of tics`);
  return faults;
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { step, exec, settle } = { step: stepPausedTics, exec: (cc, text) => cap.exec(cc, text, { quietMs: 60 }), settle: (cc) => cap.sleep(300).then(() => cap.waitInLevel(cc, 30000)), ...deps };
  for (const cmd of ["cl_fua_smoothsteps 1", "rngseed set 4242", "map MAP01"]) await exec(c, cmd);
  await settle(c);
  await c.rpc("sim.pause", {});
  const first = Number(/copied tic (\d+)/.exec(await exec(c, "fua_copy_monsters"))?.[1] ?? NaN);
  if (!(first < WATCH_TIC)) return { line: `FAIL ${label}: paused at tic ${first}, too late to watch the walkers wake at ${WAKE_TIC}`, failed: 1 };
  await step(c, WATCH_TIC - first);
  const tics = [];
  for (let i = 0; i < TICS; i++) {
    await step(c, 1);
    tics.push(rowsOf(await exec(c, "fua_copy_monsters")));
  }
  await c.rpc("sim.resume", {});
  const faults = judgeTics(tics);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: ${KINDS.length} kinds of walker over ${TICS} tics`, failed: 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "finechase", wad: buildWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
