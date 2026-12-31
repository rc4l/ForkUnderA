// [Doruk-Aksoy] Walkers of A_fua_Chase that must go round a block to a still player, by a short side or one a little longer: good trackers all take the short one, bad ones (fua_TrackingError) go astray but arrive, and a group (+FUA_FLANKS) uses both and comes in from more sides (features/fine-chase).
//
// usage:  node scenarios/roamchase.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { stepPausedTics } from "../src/shot.mjs";
import { rowsOf, tracksOf } from "./finechase.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const W = 3200, H = 1600, WAKE_TIC = 140;
// [Doruk-Aksoy] The block between them, nearer the south wall than the north, as the walkers start, so the way by the south is a little shorter.
export const BLOCK = { x0: 1100, x1: 2100, y0: 380, y1: 1160 }, PLAYER = [2950, 760];
// [Doruk-Aksoy] All of them nearer the south way, which is up to a fifth shorter.
export const STARTS = [500, 550, 600, 650].flatMap((y) => [[480, y], [560, y], [640, y]]);
// [Doruk-Aksoy] Nearer to the block than to the height of its corner, so the slant way there meets the block first.
export const NEAR_STARTS = [[860, 700], [880, 720], [900, 740], [880, 740]];
export const EVERY = 10, TICS = 2400, NEAR = 100;

export const KINDS = [
  { name: "RmGood", num: 20380, props: "" },
  { name: "RmWall", num: 20385, props: "", starts: NEAR_STARTS },
  { name: "RmCorner", num: 20384, props: "", flags: "CHF_FUA_CUTCORNERS", starts: NEAR_STARTS },
  // [Doruk-Aksoy] Before those that go astray, whose searches take up the tics before the block.
  { name: "RmFlank", num: 20383, props: "+FUA_FLANKS" },
  { name: "RmBad", num: 20381, props: "fua_TrackingError 100" },
  { name: "RmMixed", num: 20382, props: "fua_TrackingError 10, 60" },
];
export const DECORATE = KINDS.map(({ name, num, props, flags = "0" }) => `actor ${name} ${num}
{
	Monster
	Health 1000
	Radius 20
	Height 56
	Speed 16
	ReactionTime 0
	+LOOKALLAROUND
	+THRUACTORS
	${props}
	States
	{
	Spawn:
		CPOS A 1
		CPOS A ${WAKE_TIC - 1}
		CPOS A 5 A_Look
		Wait
	See:
		CPOS AABBCCDD 4 A_fua_Chase("", "", ${flags})
		Loop
	}
}
`).join("");

export function buildMap() {
  const m = new UdmfMap(), tex = { texturemiddle: "STARTAN2" }, s = m.sector(ROOM), { x0, x1, y0, y1 } = BLOCK;
  m.wall(0, H, W, H, s, tex);
  m.wall(W, H, W, 0, s, tex);
  m.wall(W, 0, 0, 0, s, tex);
  m.wall(0, 0, 0, H, s, tex);
  m.wall(x0, y0, x1, y0, s, tex);
  m.wall(x1, y0, x1, y1, s, tex);
  m.wall(x1, y1, x0, y1, s, tex);
  m.wall(x0, y1, x0, y0, s, tex);
  for (const { num, starts = STARTS } of KINDS) for (const [x, y] of starts) m.thing({ x, y, angle: 0, type: num });
  m.thing({ x: PLAYER[0], y: PLAYER[1], angle: 180, type: 1 });
  return m;
}

export const buildWad = () => wad([...mapLumps("MAP01", buildMap()), { name: "DECORATE", data: DECORATE }]);

const off = (r) => Math.hypot(PLAYER[0] - r.x, PLAYER[1] - r.y);
export const walked = (track) => track.slice(1).reduce((sum, r, i) => sum + Math.hypot(r.x - track[i].x, r.y - track[i].y), 0);
// [Doruk-Aksoy] The sample at which a walker reached the player, or none.
export const arrival = (track) => track.findIndex((r) => off(r) < NEAR);
export const side = (track) => { const by = track.find((r) => r.x > (BLOCK.x0 + BLOCK.x1) / 2); return !by ? "none" : by.y > (BLOCK.y0 + BLOCK.y1) / 2 ? "north" : "south"; };
// [Doruk-Aksoy] At how many samples it walked by the block's near face, before the corner it goes round.
export const scraped = (track) => track.filter((r) => r.x > BLOCK.x0 - 48 && r.x < BLOCK.x0 && r.y > BLOCK.y0 + 32 && r.y < BLOCK.y1 - 32).length;
// [Doruk-Aksoy] Whether the straight line from a walker to the player misses the block.
export function sees(r) {
  let lo = 0, hi = 1;
  for (const [at, to, min, max] of [[r.x, PLAYER[0], BLOCK.x0, BLOCK.x1], [r.y, PLAYER[1], BLOCK.y0, BLOCK.y1]]) {
    if (to === at) { if (at <= min || at >= max) return true; continue; }
    const a = (min - at) / (to - at), b = (max - at) / (to - at);
    lo = Math.max(lo, Math.min(a, b));
    hi = Math.min(hi, Math.max(a, b));
  }
  return lo >= hi;
}
// [Doruk-Aksoy] How far a walker still goes from half a second after it first sees the player, over the straight line from there.
export function strayAfterSight(track) {
  const at = track.findIndex(sees) + Math.ceil(35 / EVERY), end = arrival(track);
  return at < Math.ceil(35 / EVERY) || end <= at ? 1 : walked(track.slice(at, end + 1)) / Math.max(off(track[at]) - off(track[end]), 1);
}
// [Doruk-Aksoy] How wide the group's bearings from the player are, in degrees, as each comes within this many units.
export function spread(tracks, within) {
  const from = tracks.map((t) => t.find((r) => off(r) < within)).filter(Boolean).map((r) => (Math.atan2(r.y - PLAYER[1], PLAYER[0] - r.x) * 180) / Math.PI);
  return Math.max(...from) - Math.min(...from);
}
// [Doruk-Aksoy] The shortest way from a walker's start to where it has arrived, round the block's south corners.
export const shortest = (r) => Math.hypot(BLOCK.x0 - r.x, BLOCK.y0 - r.y) + BLOCK.x1 - BLOCK.x0 + Math.hypot(PLAYER[0] - BLOCK.x1, PLAYER[1] - BLOCK.y0) - NEAR;
const mean = (list) => list.reduce((a, b) => a + b, 0) / list.length;

export function judgeSamples(samples) {
  const faults = [], of = {};
  for (const { name, starts = STARTS } of KINDS) {
    const tracks = tracksOf(samples, name), late = tracks.filter((t) => arrival(t) < 0).length;
    if (tracks.length !== starts.length || tracks.some((t) => t.length !== samples.length)) { faults.push(`${name}: ${tracks.length} of ${starts.length} were listed every time`); continue; }
    if (late) faults.push(`${name}: ${late} of ${tracks.length} never arrived`);
    const ways = tracks.map((t) => walked(t.slice(0, arrival(t) < 0 ? t.length : arrival(t) + 1)));
    of[name] = { ways, over: Math.max(...tracks.map((t, k) => ways[k] / shortest(t[0]))), mean: mean(ways), north: tracks.filter((t) => side(t) === "north").length, spread: spread(tracks, 500), stray: Math.max(...tracks.map(strayAfterSight)), scraped: mean(tracks.map(scraped)) };
  }
  if (Object.keys(of).length < KINDS.length) return { faults, of };
  const { RmGood: good, RmBad: bad, RmMixed: mixed, RmFlank: flank, RmCorner: corner, RmWall: wall } = of;
  if (good.north) faults.push(`RmGood: ${good.north} took the longer side`);
  if (good.over > 1.15) faults.push(`RmGood: walked ${good.over.toFixed(2)} times the shortest way`);
  if (corner.north) faults.push(`RmCorner: ${corner.north} took the longer side`);
  if (corner.mean > wall.mean * 1.01) faults.push(`RmCorner: walked ${corner.mean.toFixed(0)} units on average, more than the ${wall.mean.toFixed(0)} without its flag`);
  if (wall.scraped < 3) faults.push(`RmWall: by the block at ${wall.scraped.toFixed(1)} samples only, so RmCorner has nothing to do better`);
  if (corner.scraped > wall.scraped / 2) faults.push(`RmCorner: walked along the block at ${corner.scraped.toFixed(1)} samples on average, ${wall.scraped.toFixed(1)} without its flag`);
  if (bad.mean < 1.25 * good.mean) faults.push(`RmBad: walked ${bad.mean.toFixed(0)} units on average, hardly more than the ${good.mean.toFixed(0)} of good trackers`);
  if (mixed.mean > bad.mean || mixed.mean < good.mean) faults.push(`RmMixed: walked ${mixed.mean.toFixed(0)} units on average, not between ${good.mean.toFixed(0)} and ${bad.mean.toFixed(0)}`);
  for (const [name, { stray }] of Object.entries({ RmBad: bad, RmMixed: mixed })) if (stray > 1.3) faults.push(`${name}: one still strayed with the player in sight, ${stray.toFixed(2)} times the straight way`);
  if (flank.north < 2 || flank.north > STARTS.length - 2) faults.push(`RmFlank: ${flank.north} of ${STARTS.length} took the longer side`);
  if (flank.mean > 1.35 * good.mean) faults.push(`RmFlank: walked ${flank.mean.toFixed(0)} units on average against ${good.mean.toFixed(0)}`);
  if (flank.spread < good.spread + 30) faults.push(`RmFlank: came in over ${flank.spread.toFixed(0)} degrees, RmGood over ${good.spread.toFixed(0)}`);
  return { faults, of };
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { step, exec, settle } = { step: stepPausedTics, exec: (cc, text) => cap.exec(cc, text, { quietMs: 60 }), settle: (cc) => cap.sleep(300).then(() => cap.waitInLevel(cc, 30000)), ...deps };
  for (const cmd of ["rngseed set 4242", "map MAP01"]) await exec(c, cmd);
  await settle(c);
  await c.rpc("sim.pause", {});
  const first = Number(/copied tic (\d+)/.exec(await exec(c, "fua_copy_monsters"))?.[1] ?? NaN);
  if (!(first < WAKE_TIC - 60)) return { line: `FAIL ${label}: paused at tic ${first}, too late to watch the walkers wake at ${WAKE_TIC}`, failed: 1 };
  // [Doruk-Aksoy] It fires at the block, which they hear.
  await exec(c, "+attack");
  await step(c, WAKE_TIC - first);
  await exec(c, "-attack");
  const samples = [];
  for (let i = 0; i < TICS / EVERY; i++) {
    samples.push(rowsOf(await exec(c, "fua_copy_monsters")));
    if (Object.values(samples.at(-1)).every((r) => off(r) < NEAR)) break;
    await step(c, EVERY);
  }
  await c.rpc("sim.resume", {});
  const { faults, of } = judgeSamples(samples);
  const told = Object.entries(of).map(([name, k]) => `${name} ${k.mean.toFixed(0)} units, ${k.north} by the north, ${k.spread.toFixed(0)} degrees, ${k.scraped.toFixed(1)} by the wall`).join("; ");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${told})`, failed: 1 } : { line: `PASS ${label}: ${told}`, failed: 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "roamchase", wad: buildWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
