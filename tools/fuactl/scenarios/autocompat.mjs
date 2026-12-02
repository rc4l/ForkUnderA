// [rc4l] sv_autocompat, compat_transfersecret and compat_emulatemikoportals (features/autocompat): exit 0 when Boom's special transfers carry secrets, a rocket clears a lamp, and an actor falling past -32768 drops back in from its ceiling exactly where UZDoom does, in ours and, with --uzdoom, in UZDoom.
//
// usage:  node scenarios/autocompat.mjs [port] [--uzdoom]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, doomMapLumps, mapLumps, pk3 } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";
import { compareEachLaunch, runScenarioIfMain, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

const HALL = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALLS = () => ({ side: { texturemiddle: "STARTAN2" } });
// [rc4l] Our SECRET_MASK, the bit a Doom sector type 9 becomes.
export const SECRET = 0x400;
const SECRET_TYPE = 9, PLAYER1 = 1;
// [rc4l] Boom's walk-over transfers: raise 24 taking the front sector's type, take the front sector's type, take the matching neighbour's.
export const LINE = Object.freeze({ raise: 59, trigger: 153, numeric: 239 });

// [rc4l] A hall the player walks east through four blocks, whose west lines feed four target rooms: the first two blocks are secrets the raise and trigger lines take from, the third's numeric line takes from a secret beside its target, and the fourth's trigger line meets a target that is already a secret.
export function secretMap() {
  const m = new UdmfMap();
  const hall = m.room(0, 0, 704, 256, HALL, WALLS);
  const blocks = [[160, LINE.raise, 1, SECRET_TYPE], [288, LINE.trigger, 2, SECRET_TYPE], [416, LINE.numeric, 3, 0], [544, LINE.trigger, 4, 0]];
  for (const [x, special, tag, type] of blocks)
    m.block(x, 64, x + 64, 192, { ...HALL, special: type }, hall, () => ({}), () => ({}), (edge) => (edge === "west" ? { special, tag } : {}));
  const room = (x, props) => m.room(x, 1024, x + 128, 1152, { ...HALL, ...props }, WALLS);
  const raise = room(0, { id: 1 }), trigger = room(256, { id: 2 });
  const beside = room(512, { special: SECRET_TYPE });
  const numeric = m.block(544, 1056, 608, 1120, { ...HALL, id: 3 }, beside);
  const own = room(768, { id: 4, special: SECRET_TYPE });
  m.thing({ x: 32, y: 128, angle: 0, type: PLAYER1 });
  return { map: m, targets: { raise, trigger, numeric, own } };
}

// [rc4l] A hall with a tech lamp, whose ProjectilePassHeight is -16, between the player and a barrel beyond a rocket's splash.
export function missileMap(opts = {}) {
  const m = new UdmfMap(opts);
  m.room(0, 0, 1024, 256, HALL, WALLS);
  m.thing({ x: 64, y: 128, angle: 0, type: PLAYER1 });
  // [rc4l] Starts for netautocompat's other players, off the rocket's line.
  for (const [type, x, y] of [[2, 64, 48], [3, 64, 208], [4, 160, 48]]) m.thing({ x, y, angle: 0, type });
  m.thing({ x: 256, y: 128, angle: 0, type: THING.TechLamp });
  m.thing({ x: 832, y: 128, angle: 0, type: THING.ExplosiveBarrel });
  return m;
}

// [rc4l] The player's room, and a room 1024 tall on vanilla's lowest floor whose medikit, dropped near its ceiling, keeps wrapping through the whole check, since a faller rests once its speed reaches the room's height.
export const MIKO_FLOOR = -32768;
export function mikoMap() {
  const m = new UdmfMap();
  m.room(0, 0, 256, 256, HALL, WALLS);
  m.room(1024, 0, 1280, 256, { ...HALL, heightfloor: MIKO_FLOOR, heightceiling: MIKO_FLOOR + 1024 }, WALLS);
  m.thing({ x: 128, y: 128, angle: 0, type: PLAYER1 });
  m.thing({ x: 1152, y: 128, height: 896, angle: 0, type: THING.Medikit });
  return m;
}

const SECRETS = secretMap();
export const TARGETS = SECRETS.targets;

// [rc4l] Each case: its map, the cvars it launches with, the MAPINFO keys and COMPLVL its wad carries, and what UZDoom does; an oursOnly case checks our own default, which UZDoom's (sv_autocompat on) differs from.
export const CASES = [
  { name: "secrets-autocompat", kind: "secrets", map: "MAP01", cvars: { sv_autocompat: 1 }, expect: { raise: 1, trigger: 1, numeric: 1, own: 1 } },
  { name: "secrets-autocompat-off", kind: "secrets", map: "MAP01", cvars: { sv_autocompat: 0 }, expect: { raise: 0, trigger: 0, numeric: 0, own: 1 } },
  { name: "secrets-transfersecret", kind: "secrets", map: "MAP01", cvars: { sv_autocompat: 0, compat_transfersecret: 1 }, expect: { raise: 1, trigger: 1, numeric: 1, own: 1 } },
  { name: "secrets-our-default", kind: "secrets", map: "MAP01", oursOnly: true, expect: { raise: 0, trigger: 0, numeric: 0, own: 1 } },
  { name: "missile-autocompat", kind: "missile", map: "MAP02", cvars: { sv_autocompat: 1 }, barrelDies: true },
  { name: "missile-autocompat-off", kind: "missile", map: "MAP02", cvars: { sv_autocompat: 0 }, barrelDies: false },
  { name: "missile-missileclip", kind: "missile", map: "MAP02", cvars: { sv_autocompat: 0, compat_missileclip: 1 }, barrelDies: true },
  { name: "missile-udmf", kind: "missile", map: "MAP03", cvars: { sv_autocompat: 1 }, barrelDies: false },
  { name: "missile-our-default", kind: "missile", map: "MAP02", oursOnly: true, barrelDies: false },
  { name: "miko-off", kind: "miko", map: "MAP04", wraps: false },
  { name: "miko-mapinfo", kind: "miko", map: "MAP04", mapinfo: "compat_emulatemikoportals = 1", wraps: true },
  { name: "miko-complvl", kind: "miko", map: "MAP04", mapinfo: "", complvl: "vanilla", wraps: true },
];

// [rc4l] The tic UZDoom's probe reports at, after every case's steps have played out.
export const PROBE_TIC = 200;

// [rc4l] UZDoom's probe: the targets' secrets, the barrels standing, and whether the medikit was ever off its floor after landing.
export const PROBE = `version "4.10"
class ZxAutocompatProbe : StaticEventHandler
{
	bool airborne;
	override void WorldTick()
	{
		if (level.maptime > 70)
		{
			let it = ThinkerIterator.Create("Medikit");
			Actor a;
			while (a = Actor(it.Next())) if (a.pos.z > a.floorz + 1) airborne = true;
		}
		if (level.maptime != ${PROBE_TIC}) return;
		if (level.sectors.Size() > ${Math.max(...Object.values(TARGETS))}) Console.Printf("zxsecret %d %d %d %d", int(level.sectors[${TARGETS.raise}].IsSecret()), int(level.sectors[${TARGETS.trigger}].IsSecret()), int(level.sectors[${TARGETS.numeric}].IsSecret()), int(level.sectors[${TARGETS.own}].IsSecret()));
		int barrels = 0;
		let bt = ThinkerIterator.Create("ExplosiveBarrel");
		Actor b;
		while (b = Actor(bt.Next())) if (b.health > 0) barrels++;
		Console.Printf("zxbarrel %d", barrels);
		Console.Printf("zxmiko %d", int(airborne));
	}
}
`;

export function buildPk3(c, { probe = false } = {}) {
  const defines = c.mapinfo !== undefined ? `map ${c.map} "Autocompat" { ${c.mapinfo} }\n` : "";
  const mapinfo = (probe ? 'GameInfo { AddEventHandlers = "ZxAutocompatProbe" }\n' : "") + defines;
  return pk3([
    { name: "maps/MAP01.wad", data: wad(doomMapLumps("MAP01", SECRETS.map)) },
    { name: "maps/MAP02.wad", data: wad(doomMapLumps("MAP02", missileMap())) },
    { name: "maps/MAP03.wad", data: wad(mapLumps("MAP03", missileMap())) },
    { name: "maps/MAP04.wad", data: wad(mapLumps("MAP04", mikoMap())) },
    ...(c.complvl ? [{ name: "complvl.txt", data: c.complvl }] : []),
    ...(mapinfo ? [{ name: "mapinfo.txt", data: mapinfo }] : []),
    ...(probe ? [{ name: "zscript.txt", data: PROBE }] : []),
  ]);
}

// [rc4l] What is wrong with a case's reading, or null when it matches UZDoom (or, for an oursOnly case, our default); a reading never taken is a fault.
export function judgeCase(c, reading) {
  if (reading == null) return `${c.name}: never read`;
  const ref = c.oursOnly ? "our default's" : "UZDoom's";
  if (c.kind === "secrets") {
    const off = Object.keys(c.expect).filter((k) => reading[k] !== c.expect[k]);
    return off.length ? `${c.name}: ${off.map((k) => `${k} target ${reading[k] ? "is" : "is not"} a secret, ${ref} ${c.expect[k] ? "is" : "is not"}`).join("; ")}` : null;
  }
  if (c.kind === "missile") return reading.barrelDies === c.barrelDies ? null : `${c.name}: the barrel ${reading.barrelDies ? "died" : "stood"}, ${ref} ${c.barrelDies ? "dies" : "stands"}`;
  return reading.wraps === c.wraps ? null : `${c.name}: the medikit ${reading.wraps ? "kept dropping back in" : "stayed on its floor"}, ${ref} ${c.wraps ? "keeps dropping back in" : "stays"}`;
}

// [rc4l] The console steps each kind plays, as UZDoom's chain; ours runs the same steps over the bridge.
export const STEPS = {
  secrets: [["+forward"], [140], ["-forward"], [20]],
  missile: [["give rocketlauncher"], [2], ["use RocketLauncher"], [60], ["+attack"], [4], ["-attack"], [100]],
  miko: [[PROBE_TIC]],
};

// [rc4l] A kind's steps as a UZDoom console chain that quits once the probe has reported.
export function uzdoomChain(kind) {
  const steps = STEPS[kind].map(([s]) => (typeof s === "number" ? `wait ${s}` : s));
  return ["wait 3", ...steps, `wait ${PROBE_TIC}`, "quit"].join(";");
}

async function readOurs(c, kind) {
  if (kind === "secrets") {
    const rows = (await c.rpc("world.sectorstate", { first: 0, count: 1 + Math.max(...Object.values(TARGETS)) }))?.sectors || [];
    return Object.fromEntries(Object.entries(TARGETS).map(([k, i]) => [k, rows[i] ? Number((rows[i].special & SECRET) !== 0) : undefined]));
  }
  const actors = async () => (await c.rpc("world.actors", { limit: 100000 }))?.actors || [];
  if (kind === "missile") return { barrelDies: !(await actors()).some((a) => a.c === "ExplosiveBarrel" && a.health > 0) };
  let wraps = false;
  for (let i = 0; i < 20; i++) {
    if ((await actors()).some((a) => a.c === "Medikit" && a.z > a.fz + 1)) wraps = true;
    await cap.waitTics(c, 5);
  }
  return { wraps };
}

async function judgeLaunch(c, label, caseInfo) {
  if (caseInfo.kind === "miko") await cap.waitTics(c, 70);
  else for (const [s] of STEPS[caseInfo.kind]) await (typeof s === "number" ? cap.waitTics(c, s) : cap.exec(c, s));
  const fault = judgeCase(caseInfo, await readOurs(c, caseInfo.kind));
  return fault ? { line: `FAIL ${label}: ${fault}`, failed: 1 } : { line: `PASS ${label}: ${caseInfo.oursOnly ? "our default, sv_autocompat off" : "as in UZDoom"}`, failed: 0 };
}

// [rc4l] Each case launched with its own pk3 and cvars.
export async function compareCases(opts) {
  const lines = [];
  let failed = 0;
  for (const c of CASES) {
    const side = { name: c.name, launchCvars: c.cvars || {} };
    const r = await compareEachLaunch({ ...opts, name: `autocompat-${c.name}`, wad: buildPk3(c), maps: [c.map], sides: [side], judgeLaunch: (cl, inst, label) => judgeLaunch(cl, label, c) });
    lines.push(...r.lines);
    failed += r.failed;
  }
  return { lines, failed };
}

// [rc4l] A case's reading from the probe's log, or null when it never reported.
export function readProbe(kind, log) {
  const text = String(log);
  if (kind === "secrets") {
    const m = /zxsecret (\d) (\d) (\d) (\d)/.exec(text);
    return m ? { raise: Number(m[1]), trigger: Number(m[2]), numeric: Number(m[3]), own: Number(m[4]) } : null;
  }
  if (kind === "missile") {
    const m = /zxbarrel (\d+)/.exec(text);
    return m ? { barrelDies: Number(m[1]) === 0 } : null;
  }
  const m = /zxmiko (\d)/.exec(text);
  return m ? { wraps: m[1] === "1" } : null;
}

// [rc4l] The cases UZDoom runs: every one but those checking our own default.
export const UZDOOM_CASES = CASES.filter((c) => !c.oursOnly);

// [rc4l] The same cases in UZDoom, judged by the probe's log line.
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "autocompat-uz-")), run = runUzdoom } = {}) {
  const faults = UZDOOM_CASES.map((c) => {
    const file = path.join(dir, `${c.name}.pk3`);
    fs.writeFileSync(file, buildPk3(c, { probe: true }));
    const extra = Object.entries(c.cvars || {}).flatMap(([k, v]) => [`+${k}`, String(v)]);
    const log = run({ pk3: file, map: c.map, chain: uzdoomChain(c.kind), dir: path.join(dir, c.name), extra, timeoutMs: 60000 });
    return judgeCase(c, readProbe(c.kind, log));
  }).filter(Boolean);
  return { line: faults.length ? `FAIL uzdoom: ${faults.join("; ")}` : `PASS uzdoom: all ${UZDOOM_CASES.length} cases as expected`, failed: faults.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "autocompat", maps: ["MAP01"] }), compareCases);
}
