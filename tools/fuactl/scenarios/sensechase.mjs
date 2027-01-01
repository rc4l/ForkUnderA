// [Doruk-Aksoy] A_fua_Chase's dodgers and flyers before a still player: how many of the same shots each hits by its fua_DodgeChance, and whether a flyer goes over a ledge without stopping, dives from fua_CruiseHeight and leans into its turns (features/fine-chase).
//
// usage:  node scenarios/sensechase.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { stepPausedTics } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 640, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const LEDGE = { ...ROOM, heightfloor: 256, texturefloor: "FLAT5_4" };
export const LANE = 448, LENGTH = 2600, WAKE_TIC = 140, TICS = 660, SHOT_EVERY = 30, HEALTH = 100000, DAMAGE = 100, LEDGE_X = [1000, 1300];
export const DODGERS = [["SnNever", 20390, 0], ["SnHalf", 20391, 50], ["SnAlways", 20392, 100]].map(([name, num, chance]) => ({ name, num, chance }));
export const FLYERS = [{ name: "SnSoar", num: 20393, x: 560, props: "fua_BankAngle 30" }, { name: "SnDive", num: 20394, x: 1700, props: "fua_CruiseHeight 160" }];
export const KINDS = [...DODGERS, ...FLYERS], laneY = (k) => LANE * k + LANE / 2;
export const PLAYER = [LENGTH - 64, laneY(1)];
export const CRUISE = 160, PLAYER_TOP = 56, EDGE = 256, MOST_RISE = 4, MOST_SINK = 9, MOST_SNAP = 5;

const monster = (name, num, speed, props, chase) => `actor ${name} ${num}
{
	Monster
	Health ${HEALTH}
	Radius 24
	Height 56
	Speed ${speed}
	ReactionTime 0
	Mass 100000
	+LOOKALLAROUND
	+NOPAIN
	+DONTTHRUST
	${props}
	States
	{
	Spawn:
		HEAD A 1
		HEAD A ${WAKE_TIC - 1}
		HEAD A 5 A_Look
		Wait
	See:
		HEAD AAAA 4 ${chase}
		Loop
	}
}
`;
export const DECORATE = DODGERS.map(({ name, num, chance }) => monster(name, num, 12, `fua_DodgeChance ${chance}`, 'A_fua_Chase("", "", CHF_FUA_NOSWAY, 12, 0, 24, 1300)')).join("") +
  FLYERS.map(({ name, num, props }) => monster(name, num, 16, `+FLOAT\n	+NOGRAVITY\n	${props}`, 'A_fua_Chase("", "")')).join("") + `actor SnShot
{
	Radius 8
	Height 8
	Speed 20
	DamageType "Sn"
	Damage (${DAMAGE})
	Projectile
	States
	{
	Spawn:
		BAL1 A -1
		Stop
	Death:
		TNT1 A 1
		Stop
	}
}
actor SnGun : Weapon
{
	+WEAPON.AMMO_OPTIONAL
	States
	{
	Select:
		TNT1 A 0 A_Raise
		Loop
	Deselect:
		TNT1 A 0 A_Lower
		Loop
	Ready:
		TNT1 A 1 A_WeaponReady
		Loop
	Fire:
		TNT1 A 4 A_FireCustomMissile("SnShot", 0, 0, 0, 0, 1, 0)
		Goto Ready
	}
}
`;

// [Doruk-Aksoy] A lane a kind, only monsters kept in, the flyers' crossed by a ledge.
export function buildMap() {
  const m = new UdmfMap(), W = LANE * KINDS.length, tex = { texturemiddle: "STARTAN2" }, s = m.sector(ROOM), up = m.sector(LEDGE), F = LANE * DODGERS.length;
  m.wall(0, W, LEDGE_X[0], W, s, tex);
  m.wall(LEDGE_X[0], W, LEDGE_X[1], W, up, tex);
  m.wall(LEDGE_X[1], W, LENGTH, W, s, tex);
  m.wall(LENGTH, W, LENGTH, 0, s, tex);
  m.wall(LENGTH, 0, 0, 0, s, tex);
  m.wall(0, 0, 0, W, s, tex);
  const lower = { texturebottom: "BRICK7" }, block = { blockmonsters: true };
  m.opening(LEDGE_X[0], W, LEDGE_X[0], F, s, up, lower);
  m.opening(LEDGE_X[1], F, LEDGE_X[1], W, s, up, lower);
  m.opening(LEDGE_X[0], F, LEDGE_X[1], F, up, s, {}, lower, block);
  for (let k = 1; k < KINDS.length; k++)
    m.opening(32, LANE * k, k >= DODGERS.length ? LEDGE_X[0] - (k > DODGERS.length ? 32 : 0) : LENGTH - 160, LANE * k, s, s, {}, {}, block);
  m.opening(LEDGE_X[1], F, LENGTH - 700, F, s, s, {}, {}, block);
  KINDS.forEach(({ num, x = 700 }, k) => m.thing({ x, y: laneY(k), angle: k < DODGERS.length ? 0 : 180, type: num }));
  m.thing({ x: PLAYER[0], y: PLAYER[1], angle: 180, type: 1 });
  return m;
}

export const buildWad = (map = buildMap()) => wad([...mapLumps("MAP01", map), { name: "DECORATE", data: DECORATE }]);

// [Doruk-Aksoy] fua_copy_monsters' lines by class: where it stands, how it is drawn turning and leaning.
export function rowsOf(text) {
  const n = String.raw`(-?[\d.]+)`, rows = {};
  for (const m of String(text).matchAll(new RegExp(String.raw`copied \d+ (\w+) at ${n} ${n} ${n} .*? facing ${n} from ${n} to ${n} frame \d+ rolled ${n}`, "g"))) {
    const [x, y, z, facing, from, to, roll] = m.slice(2).map(Number);
    rows[m[1]] = { x, y, z, facing, from, to, roll };
  }
  return rows;
}
export const apart = (a, b) => ((a - b + 540) % 360) - 180;
const off = (r) => Math.hypot(PLAYER[0] - r.x, PLAYER[1] - r.y);
// [Doruk-Aksoy] Whether it touches the player, over whose head the engine lifts it at once.
const over = (r) => Math.max(Math.abs(PLAYER[0] - r.x), Math.abs(PLAYER[1] - r.y)) < 48;

export function judgeFlight(tics) {
  const faults = [], told = [];
  for (const { name } of FLYERS) {
    const t = tics.map((row) => row[name]).filter(Boolean);
    if (t.length !== tics.length) { faults.push(`${name}: listed on ${t.length} of ${tics.length} tics`); continue; }
    const climbs = t.slice(1).map((r, i) => r.z - t[i].z), jerk = Math.max(...climbs.slice(1).map((c, i) => (over(t[i]) || over(t[i + 1]) || over(t[i + 2]) ? 0 : Math.abs(c - climbs[i]))));
    // [Doruk-Aksoy] The longest it stood before the ledge or over it, in tics.
    let still = 0, longest = 0;
    t.slice(1).forEach((r, i) => { const near = r.x > LEDGE_X[0] - 200 && r.x < LEDGE_X[1] + 60; still = near && Math.hypot(r.x - t[i].x, r.y - t[i].y) < 0.5 ? still + 1 : 0; longest = Math.max(longest, still); });
    const nearest = Math.min(...t.map(off)), high = Math.max(...t.filter((r) => r.x > LEDGE_X[1] + 200).map((r) => r.z)), low = Math.min(...t.filter((r) => off(r) < 160).map((r) => r.z));
    told.push(`${name} jerk ${jerk.toFixed(2)}, stood ${longest}, ${high.toFixed(0)} down to ${low.toFixed(0)}`);
    if (jerk > 2.5) faults.push(`${name}: its climb changed by ${jerk.toFixed(1)} units in a tic`);
    // [Doruk-Aksoy] With no ledge before it, it goes up in no hurry and down in a slope.
    const free = climbs.filter((_, i) => name === "SnDive" && !over(t[i]) && !over(t[i + 1])), rise = Math.max(0, ...free), sink = Math.max(0, ...free.map((c) => -c));
    if (name === "SnDive") told.push(`rose ${rise.toFixed(1)} and sank ${sink.toFixed(1)} a tic`);
    if (rise > MOST_RISE) faults.push(`${name}: rose by ${rise.toFixed(1)} units a tic`);
    if (sink > MOST_SINK) faults.push(`${name}: dropped by ${sink.toFixed(1)} units a tic`);
    if (longest > 7) faults.push(`${name}: stood ${longest} tics at the ledge`);
    if (nearest > 120) faults.push(`${name}: came no nearer than ${nearest.toFixed(0)} units`);
    if (name === "SnDive" && !(high > CRUISE - 20)) faults.push(`${name}: flew ${high.toFixed(0)} units high, not about ${CRUISE + PLAYER_TOP}`);
    // [Doruk-Aksoy] After its dive it climbs back and comes round, not hanging over the player.
    const rest = t.slice(t.findIndex((r) => off(r) < 160 && r.z < PLAYER_TOP + 30));
    if (name === "SnDive" && !(Math.max(...rest.map((r) => r.z)) > CRUISE && Math.max(...rest.map(off)) > CRUISE * 1.2)) faults.push(`${name}: did not fly off after its dive`);
    if (name === "SnDive" && !(low < PLAYER_TOP + 30)) faults.push(`${name}: dived to ${low.toFixed(0)} units only`);
  }
  const t = tics.map((row) => row.SnSoar).filter(Boolean), lean = Math.max(0, ...t.map((r) => Math.abs(apart(r.roll, 0))));
  const jump = Math.max(0, ...t.slice(1).map((r, i) => Math.abs(apart(r.roll, t[i].roll))));
  // [Doruk-Aksoy] A roll above zero lowers its right side, so in a turn to the left, by which it faces a growing angle, it is below zero.
  const into = t.reduce((sum, r) => sum - apart(r.to, r.from) * apart(r.roll, 0), 0);
  told.push(`leaned ${lean.toFixed(0)} degrees, ${jump.toFixed(1)} a tic`);
  // [Doruk-Aksoy] It gathers its turns, where one that starts at once is round before it leans.
  const turns = t.map((r) => apart(r.to, r.from)), snap = Math.max(0, ...turns.slice(1).map((d, i) => (over(t[i]) || over(t[i + 1]) ? 0 : Math.abs(d - turns[i]))));
  told.push(`its turn changed by ${snap.toFixed(1)} degrees a tic`);
  if (snap > MOST_SNAP) faults.push(`SnSoar: its turn changed by ${snap.toFixed(1)} degrees in one tic`);
  if (lean < 10 || lean > 30.1) faults.push(`SnSoar: leaned by ${lean.toFixed(0)} degrees, not up to 30`);
  if (!(into > 0)) faults.push("SnSoar: leaned out of its turns");
  if (jump > 4) faults.push(`SnSoar: leaned by ${jump.toFixed(1)} degrees in one tic`);
  return { faults, told };
}

export function judgeHits(health) {
  const hits = DODGERS.map(({ name }) => (health[name] === undefined ? NaN : (HEALTH - health[name]) / DAMAGE)), [never, half, always] = hits, faults = [];
  if (!(never >= 12)) faults.push(`SnNever: hit only ${never} times`);
  if (!(always <= never * 0.3)) faults.push(`SnAlways: hit ${always} times, SnNever ${never}`);
  if (!(half > always && half < never)) faults.push(`SnHalf: hit ${half} times, not between ${always} and ${never}`);
  return { faults, told: [`hits ${hits.join(" / ")}`] };
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { step, exec, settle } = { step: stepPausedTics, exec: (cc, text) => cap.exec(cc, text, { quietMs: 30 }), settle: (cc) => cap.sleep(300).then(() => cap.waitInLevel(cc, 30000)), ...deps };
  for (const cmd of ["rngseed set 4242", "map MAP01"]) await exec(c, cmd);
  await settle(c);
  await c.rpc("sim.pause", {});
  await exec(c, "god");
  const first = Number(/copied tic (\d+)/.exec(await exec(c, "fua_copy_monsters"))?.[1] ?? NaN);
  if (!(first < WAKE_TIC - 60)) return { line: `FAIL ${label}: paused at tic ${first}, too late to watch the monsters wake at ${WAKE_TIC}`, failed: 1 };
  // [Doruk-Aksoy] It fires at a wall until they wake, which they hear, then at each dodger in turn.
  const aim = (angle) => c.rpc("player.setpos", { x: PLAYER[0], y: PLAYER[1], z: 0, angle, pitch: 0 });
  await aim(90);
  for (const cmd of ["give SnGun", "use SnGun", "+attack"]) await exec(c, cmd);
  await step(c, WAKE_TIC - first);
  await exec(c, "-attack");
  const tics = [], turn = SHOT_EVERY / DODGERS.length;
  let now = rowsOf(await exec(c, "fua_copy_monsters"));
  for (let i = 0; i < TICS; i++) {
    const at = now[DODGERS[Math.floor(i / turn) % DODGERS.length].name];
    // [Doruk-Aksoy] Not while a flyer is over the player, whom each aiming places anew, onto it.
    if (i % turn === 0 && at && !FLYERS.some(({ name }) => now[name] && over(now[name]))) {
      await aim((Math.atan2(at.y - PLAYER[1], at.x - PLAYER[0]) * 180) / Math.PI);
      await exec(c, "+attack");
    } else if (i % turn === 2) await exec(c, "-attack");
    await step(c, 1);
    now = rowsOf(await exec(c, "fua_copy_monsters"));
    tics.push(now);
  }
  const { actors } = await c.rpc("world.actors", { limit: 1000 });
  await exec(c, "-attack");
  await c.rpc("sim.resume", {});
  const hits = judgeHits(Object.fromEntries((actors ?? []).map((a) => [a.c, a.health ?? a.hp]))), flight = judgeFlight(tics);
  const faults = [...hits.faults, ...flight.faults], told = [...hits.told, ...flight.told].join("; ");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${told})`, failed: 1 } : { line: `PASS ${label}: ${told}`, failed: 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 1, sv_cheats: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "sensechase", wad: buildWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
