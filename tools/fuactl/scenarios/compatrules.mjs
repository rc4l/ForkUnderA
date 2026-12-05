// [Doruk-Aksoy] UZDoom's Nov 2026 compat flags and the MBF pusher rule (features/compat-rules): exit 0 when each flag, set in MAPINFO, changes what the game does exactly as in UZDoom, in ours and, with --uzdoom, in UZDoom.
//
// usage:  node scenarios/compatrules.mjs [port] [--uzdoom]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, doomMapLumps, pk3 } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";
import { compareEachLaunch, runScenarioIfMain, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

const HALL = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [Doruk-Aksoy] Walls of STARTAN2, with the line keys given per edge.
const walls = (lines = {}) => (edge) => ({ side: { texturemiddle: "STARTAN2" }, line: lines[edge] || {} });
const PLAYER1 = 1, LOST_SOUL = 3006, SHOOTER_GUN = "ZxImpactGun", FAT_GUN = "ZxFatGun";
const SKULL = 30002, BITER = 30003;
// [Doruk-Aksoy] Boom's PassUse line flag.
export const PASSUSE = 0x200;
// [Doruk-Aksoy] Doom line types: gun door open, walk door raise (monsters too), walk door open, switch door open, floor carrier, wind.
export const LINE = Object.freeze({ gunDoor: 46, walkRaise: 4, walkOpen: 2, switchDoor: 103, carry: 252, wind: 224 });
// [Doruk-Aksoy] The carrier's control line is 8 long, a scroll of 8/32 a tic, slow enough that ZDoom moves a thing by it without adding it to the velocity.
export const SCROLL_SPEED = 8 / 32;
export const WIND_ZOMBIE_X = 1280;

// [Doruk-Aksoy] A room at (x, y) with a closed door block inside, whose sector index is returned.
function doorRoom(m, x, y, tag) {
  const room = m.room(x, y, x + 256, y + 256, HALL, walls());
  return m.block(x + 96, y + 96, x + 160, y + 160, { ...HALL, heightceiling: 0, id: tag }, room);
}

// [Doruk-Aksoy] A lost soul and a zombieman, deaf in a room the player never sees.
function countMap() {
  const m = new UdmfMap();
  m.room(0, 0, 256, 256, HALL, walls());
  m.room(1024, 0, 1280, 256, HALL, walls());
  m.thing({ x: 128, y: 128, angle: 0, type: PLAYER1 });
  m.thing({ x: 1088, y: 128, angle: 0, type: LOST_SOUL, ambush: true });
  m.thing({ x: 1216, y: 128, angle: 0, type: THING.Zombieman, ambush: true });
  return { map: m };
}

// [Doruk-Aksoy] A hall whose far wall is a gun door line, which the player shoots with an impact projectile.
function hitscanMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 256, HALL, walls({ east: { special: LINE.gunDoor, tag: 1 } }));
  m.thing({ x: 64, y: 128, angle: 0, type: PLAYER1 });
  return { map: m, door: doorRoom(m, 0, 512, 1) };
}

// [Doruk-Aksoy] A hall the player's FatShot crosses a walk door raise line in, a line Doom II's monster projectiles trigger.
function projlinesMap() {
  const m = new UdmfMap();
  const hall = m.room(0, 0, 1024, 256, HALL, walls());
  m.block(512, 96, 576, 160, HALL, hall, () => ({}), () => ({}), (edge) => (edge === "west" ? { special: LINE.walkRaise, tag: 2 } : {}));
  m.thing({ x: 64, y: 128, angle: 0, type: PLAYER1 });
  return { map: m, door: doorRoom(m, 0, 512, 2) };
}

// [Doruk-Aksoy] The player faces a switch door wall through a walk line with a special, PassUse on it when asked.
function useMap({ passUse = false } = {}) {
  const m = new UdmfMap();
  const hall = m.room(0, 0, 512, 256, HALL, walls({ east: { special: LINE.switchDoor, tag: 3 } }));
  m.block(480, 96, 496, 160, HALL, hall, () => ({}), () => ({}), (edge) => (edge === "west" ? { special: LINE.walkOpen, tag: 9, doomflags: passUse ? PASSUSE : 0 } : {}));
  m.thing({ x: 456, y: 128, angle: 0, type: PLAYER1 });
  return { map: m, door: doorRoom(m, 0, 512, 3) };
}

// [Doruk-Aksoy] The player stands mid-way along a long floor that carries things slowly east.
function scrollMap() {
  const m = new UdmfMap();
  m.room(0, 0, 4096, 256, { ...HALL, id: 5 }, walls());
  m.room(8192, 0, 8200, 64, HALL, walls({ north: { special: LINE.carry, tag: 5 } }));
  m.thing({ x: 2048, y: 128, angle: 0, type: PLAYER1 });
  return { map: m };
}

// [Doruk-Aksoy] A charging skull rising in a long room 64 high.
function skullMap() {
  const m = new UdmfMap();
  m.room(0, 0, 256, 256, HALL, walls());
  m.room(0, 512, 4096, 640, { ...HALL, heightceiling: 64 }, walls());
  m.thing({ x: 128, y: 128, angle: 0, type: PLAYER1 });
  m.thing({ x: 64, y: 576, angle: 0, type: SKULL });
  return { map: m };
}

// [Doruk-Aksoy] A deaf zombieman in a windy room the player never sees.
function windMap() {
  const m = new UdmfMap();
  m.room(0, 0, 256, 256, HALL, walls());
  m.room(1024, 0, 1536, 256, { ...HALL, id: 7 }, walls());
  m.room(2048, 0, 2112, 64, HALL, walls({ north: { special: LINE.wind, tag: 7 } }));
  m.thing({ x: 128, y: 128, angle: 0, type: PLAYER1 });
  m.thing({ x: WIND_ZOMBIE_X, y: 128, angle: 0, type: THING.Zombieman, ambush: true });
  return { map: m };
}

// [Doruk-Aksoy] A demon in a pit 128 deep, the player at its edge above it.
function meleeMap() {
  const m = new UdmfMap();
  const ledge = m.room(0, 0, 512, 256, HALL, walls());
  m.block(256, 32, 480, 224, { ...HALL, heightfloor: -128 }, ledge);
  m.thing({ x: 248, y: 128, angle: 0, type: PLAYER1 });
  m.thing({ x: 400, y: 128, angle: 180, type: BITER });
  return { map: m };
}

// [Doruk-Aksoy] Whether a door ceiling reading is open.
const opened = (v) => v > 8;
const DOOR = { yes: "the door opened", no: "the door stayed shut", outcome: opened };

// [Doruk-Aksoy] Each kind: its map, the flag its on case sets, what each case does (true is `yes`), the console steps both engines play, ours turning off first alone, and how ours is read.
export const KINDS = {
  count: { map: "MAP01", build: countMap, flag: "compat_nocountlost", on: true, off: false, yes: "the lost soul is not counted", no: "the lost soul is counted",
    outcome: (v) => v < 2, steps: [[35]], read: async (c) => (await c.rpc("sim.tic"))?.totalmonsters },
  hitscan: { map: "MAP02", build: hitscanMap, flag: "compat_hitscanswitches", on: false, off: true, ...DOOR,
    steps: [[`give ${SHOOTER_GUN}`], [2], [`use ${SHOOTER_GUN}`], [60], ["+attack"], [4], ["-attack"], [150]] },
  projlines: { map: "MAP03", build: projlinesMap, flag: "compat_monsterprojlines", on: true, off: false, ...DOOR,
    steps: [[`give ${FAT_GUN}`], [2], [`use ${FAT_GUN}`], [60], ["+attack"], [4], ["-attack"], [60]] },
  use: { map: "MAP04", build: useMap, flag: "compat_boomuseblocking", on: false, off: true, ...DOOR, steps: [["+use"], [4], ["-use"], [100]] },
  usepass: { map: "MAP05", build: () => useMap({ passUse: true }), flag: "compat_boomuseblocking", on: true, onlyOn: true, ...DOOR, steps: [["+use"], [4], ["-use"], [100]] },
  scroll: { map: "MAP06", build: scrollMap, flag: "compat_boomscrollstrict", on: true, off: false, yes: "the floor carried the player by Boom's strict rule", no: "the floor carried the player by its scroll",
    outcome: (v) => Math.abs(v / SCROLL_SPEED - 1) > 0.2, steps: [], read: readScroll },
  skull: { map: "MAP07", build: skullMap, flag: "compat_nosoulceilbounce", on: false, off: true, yes: "the skull bounced off the ceiling", no: "the skull stayed at the ceiling",
    outcome: (v) => v === 1, steps: [], read: readSkull },
  wind: { map: "MAP08", build: windMap, flag: "compat_mbfmonstermove", on: true, off: false, yes: "the wind pushed the zombieman", no: "the wind left the zombieman",
    outcome: (v) => v > 4, steps: [[70]], read: async (c) => { const z = (await actors(c)).find((a) => a.c === "ZombieMan"); return z ? Math.abs(z.x - WIND_ZOMBIE_X) : undefined; } },
  melee: { map: "MAP09", build: meleeMap, flag: "compat_infinitemelee", on: true, off: false, yes: "the demon bit from the pit", no: "the demon never bit",
    outcome: (v) => v > 0, oursOff: ["notarget"], steps: [[200]], read: async (c) => (await actors(c)).filter((a) => a.c === "ZxBiteMark").length },
};

const BUILT = Object.fromEntries(Object.entries(KINDS).map(([k, kind]) => [k, kind.build()]));
// [Doruk-Aksoy] The door sector each door kind reads.
export const DOORS = Object.fromEntries(Object.entries(BUILT).filter(([, b]) => b.door !== undefined).map(([k, b]) => [k, b.door]));
for (const k of Object.keys(DOORS)) KINDS[k].read = async (c) => (await c.rpc("world.sectorstate", { first: 0, count: DOORS[k] + 1 }))?.sectors?.[DOORS[k]]?.ceiling;

// [Doruk-Aksoy] Every kind with the flag on, and every one but onlyOn with it off.
export const CASES = Object.entries(KINDS).flatMap(([kind, k]) => [
  { name: `${kind}-on`, kind, on: true },
  ...(k.onlyOn ? [] : [{ name: `${kind}-off`, kind, on: false }]),
]);

// [Doruk-Aksoy] The tic UZDoom's probe reports at, after every kind's steps have played out.
export const PROBE_TIC = 400;

// [Doruk-Aksoy] The weapons the player fires with, an impact rocket and Doom II's FatShot; the skull and the demon whose bites leave a mark.
export const DECORATE = `actor ZxImpactBall : Rocket { +IMPACT }
actor ZxGun : Weapon
{
	Weapon.SelectionOrder 1
	Weapon.AmmoUse 0
	States
	{
	Ready:
		PISG A 1 A_WeaponReady
		Loop
	Deselect:
		PISG A 1 A_Lower
		Loop
	Select:
		PISG A 1 A_Raise
		Loop
	Fire:
		PISG A 20
		Goto Ready
	}
}
actor ${SHOOTER_GUN} : ZxGun { States { Fire: PISG A 4 A_FireCustomMissile("ZxImpactBall") PISG A 20 Goto Ready } }
actor ${FAT_GUN} : ZxGun { States { Fire: PISG A 4 A_FireCustomMissile("FatShot") PISG A 20 Goto Ready } }
actor ZxSkull ${SKULL}
{
	Radius 8
	Height 16
	+NOGRAVITY
	States
	{
	Spawn:
		TNT1 A 1
		TNT1 A 0 A_ChangeFlag("SKULLFLY", 1)
		TNT1 A -1 A_ChangeVelocity(1, 0, 4, CVF_REPLACE)
		Stop
	}
}
actor ZxBiteMark { +NOINTERACTION States { Spawn: TNT1 A -1 Stop } }
actor ZxBiter : Demon ${BITER}
{
	States
	{
	Melee:
		SARG E 0 A_SpawnItemEx("ZxBiteMark", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)
		Goto Super::Melee
	}
}
`;

// [Doruk-Aksoy] UZDoom's probe: each map's reading, the doors' highest ceiling and the skull's bounce tracked every tic.
export function probeScript() {
  const doors = Object.entries(DOORS).map(([k, i]) => `		if (level.MapName ~== "${KINDS[k].map}")
		{
			doorTop = max(doorTop, level.sectors[${i}].CenterCeiling());
			if (level.maptime == ${PROBE_TIC}) Console.Printf("zx${k} %f", doorTop);
		}`).join("\n");
  return `version "4.10"
class ZxCompatRulesProbe : StaticEventHandler
{
	double doorTop, scrollFrom, scrollTo;
	bool skullReached, skullBounced;
	override void WorldTick()
	{
${doors}
		let p = players[consoleplayer].mo;
		if (level.MapName ~== "${KINDS.scroll.map}" && p)
		{
			if (level.maptime == 35) scrollFrom = p.pos.x;
			if (level.maptime == 105) scrollTo = p.pos.x;
			if (level.maptime == ${PROBE_TIC}) Console.Printf("zxscroll %f", abs(scrollTo - scrollFrom) / 70.0);
		}
		if (level.MapName ~== "${KINDS.skull.map}")
		{
			let it = ThinkerIterator.Create("ZxSkull");
			Actor a;
			while (a = Actor(it.Next()))
			{
				if (a.pos.z + a.height >= a.ceilingz - 1) skullReached = true;
				else if (skullReached && a.pos.z + a.height < a.ceilingz - 8) skullBounced = true;
			}
			if (level.maptime == ${PROBE_TIC}) Console.Printf("zxskull %d", int(skullBounced));
		}
		if (level.maptime != ${PROBE_TIC}) return;
		if (level.MapName ~== "${KINDS.count.map}") Console.Printf("zxcount %d", level.total_monsters);
		if (level.MapName ~== "${KINDS.wind.map}")
		{
			let it = ThinkerIterator.Create("ZombieMan");
			Actor z;
			while (z = Actor(it.Next())) Console.Printf("zxwind %f", abs(z.pos.x - z.SpawnPoint.x));
		}
		if (level.MapName ~== "${KINDS.melee.map}")
		{
			int marks = 0;
			let it = ThinkerIterator.Create("ZxBiteMark");
			while (it.Next()) marks++;
			Console.Printf("zxmelee %d", marks);
		}
	}
}
`;
}

// [Doruk-Aksoy] A case's pk3: every map, its own map's flag in MAPINFO when on, and the probe for UZDoom.
export function buildPk3(c, { probe = false } = {}) {
  const kind = KINDS[c.kind];
  const mapinfo = (probe ? 'GameInfo { AddEventHandlers = "ZxCompatRulesProbe" }\n' : "") + (c.on ? `map ${kind.map} "Compat" { ${kind.flag} = 1 }\n` : "");
  return pk3([
    ...Object.entries(KINDS).map(([k, { map }]) => ({ name: `maps/${map}.wad`, data: wad(doomMapLumps(map, BUILT[k].map)) })),
    { name: "decorate.txt", data: DECORATE },
    ...(mapinfo ? [{ name: "mapinfo.txt", data: mapinfo }] : []),
    ...(probe ? [{ name: "zscript.txt", data: probeScript() }] : []),
  ]);
}

// [Doruk-Aksoy] What is wrong with a case's reading, or null when it does what UZDoom does; a reading never taken is a fault.
export function judgeCase(c, value) {
  const kind = KINDS[c.kind];
  if (value == null || Number.isNaN(value)) return `${c.name}: never read`;
  const got = kind.outcome(value), want = c.on ? kind.on : kind.off;
  return got === want ? null : `${c.name}: ${got ? kind.yes : kind.no} (${value}), in UZDoom ${want ? kind.yes : kind.no}`;
}

// [Doruk-Aksoy] A kind's steps as a UZDoom console chain that quits once the probe has reported.
export function uzdoomChain(kind) {
  const steps = KINDS[kind].steps.map(([s]) => (typeof s === "number" ? `wait ${s}` : s));
  return ["wait 3", ...steps, `wait ${PROBE_TIC}`, "quit"].join(";");
}

async function actors(c) {
  return (await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || [];
}

// [Doruk-Aksoy] The player's carried speed in units a tic over 70 tics.
async function readScroll(c) {
  const at = async () => ({ t: (await c.rpc("sim.tic"))?.leveltime, x: (await actors(c)).find((a) => a.c === "DoomPlayer")?.x });
  const a = await at();
  await cap.waitTics(c, 70);
  const b = await at();
  return a.x === undefined || b.x === undefined ? undefined : Math.abs(b.x - a.x) / Math.max(1, b.t - a.t);
}

// [Doruk-Aksoy] Whether the skull, once seen at the ceiling of its 64 high room, is later seen 8 below it.
async function readSkull(c) {
  let reached = false, bounced = 0, seen = false;
  for (let i = 0; i < 40; i++) {
    const s = (await actors(c)).find((a) => a.c === "ZxSkull");
    if (s) {
      seen = true;
      if (s.z + s.hgt >= 63) reached = true;
      else if (reached && s.z + s.hgt < 56) bounced = 1;
    }
    await cap.waitTics(c, 2);
  }
  return seen ? bounced : undefined;
}

// [Doruk-Aksoy] Ours turns notarget off by toggling it until it says so, since every scenario launch starts with it on.
async function turnOff(c, cmd) {
  for (let i = 0; i < 2; i++) if (/OFF/i.test(await cap.exec(c, cmd))) return;
  throw new Error(`${cmd} never read OFF`);
}

async function judgeLaunch(c, label, caseInfo) {
  const kind = KINDS[caseInfo.kind];
  for (const cmd of kind.oursOff || []) await turnOff(c, cmd);
  for (const [s] of kind.steps) await (typeof s === "number" ? cap.waitTics(c, s) : cap.exec(c, s));
  const fault = judgeCase(caseInfo, await kind.read(c));
  return fault ? { line: `FAIL ${label}: ${fault}`, failed: 1 } : { line: `PASS ${label}: as in UZDoom`, failed: 0 };
}

// [Doruk-Aksoy] Each case launched with its own pk3, monsters allowed.
export async function compareCases(opts) {
  const lines = [];
  let failed = 0;
  for (const c of CASES) {
    const side = { name: c.name, launchCvars: { sv_nomonsters: 0 } };
    const r = await compareEachLaunch({ ...opts, name: `compatrules-${c.name}`, wad: buildPk3(c), maps: [KINDS[c.kind].map], sides: [side], judgeLaunch: (cl, inst, label) => judgeLaunch(cl, label, c) });
    lines.push(...r.lines);
    failed += r.failed;
  }
  return { lines, failed };
}

// [Doruk-Aksoy] A kind's reading from the probe's log, or null when it never reported.
export function readProbe(kind, log) {
  const m = new RegExp(`zx${kind} (-?[\\d.]+)`).exec(String(log));
  return m ? Number(m[1]) : null;
}

// [Doruk-Aksoy] The same cases in UZDoom, judged by the probe's log line.
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "compatrules-uz-")), run = runUzdoom } = {}) {
  const faults = CASES.map((c) => {
    const file = path.join(dir, `${c.name}.pk3`);
    fs.writeFileSync(file, buildPk3(c, { probe: true }));
    const log = run({ pk3: file, map: KINDS[c.kind].map, chain: uzdoomChain(c.kind), dir: path.join(dir, c.name), extra: [], timeoutMs: 60000 });
    return judgeCase(c, readProbe(c.kind, log));
  }).filter(Boolean);
  return { line: faults.length ? `FAIL uzdoom: ${faults.join("; ")}` : `PASS uzdoom: all ${CASES.length} cases as expected`, failed: faults.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "compatrules", maps: ["MAP01"] }), compareCases);
}
