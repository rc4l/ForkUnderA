// [Doruk-Aksoy] MAKEFOOTSTEPS (features/decorate-uzdoom): a player class with the flag walks forward on a floor whose TERRAIN steps and splashes, and every
// [Doruk-Aksoy] machine that hears must play the floor's step sounds at its volume times snd_footstepvolume, splash as often as UZDoom does, and stop once it
// [Doruk-Aksoy] stands; MAP01 steps every few tics, MAP02 alternates feet under the older seconds keywords, MAP03 steps by distance walked.
// [Doruk-Aksoy] In a netgame the server makes nothing, the player's client steps from its input and the observer from the player's speed.
//
// usage:  node scenarios/decoratefootsteps.mjs [--uzdoom]   (--uzdoom walks each map in a UZDoom build and holds its splash count to the same numbers)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain, MUTE } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { dmxSound } from "./mbfdehsounds.mjs";

export const FOOTSTEP_VOLUME = 0.5;
export const WALK_TICS = 35;
export const MAPS = ["MAP01", "MAP02", "MAP03"];
export const SPLASH = "ZxStepSplash";
// [Doruk-Aksoy] Each map's floor and terrain, the sounds a walk plays at what volume and the ones it must not, and the steps a 35-tic walk takes in UZDoom.
export const FLOORS = {
  MAP01: { flat: "FLOOR4_8", terrain: "ZxStepTics", sounds: ["zx/stepgen"], absent: ["zx/stepl", "zx/stepr"], volume: 0.8, steps: 4 },
  MAP02: { flat: "FLAT14", terrain: "ZxStepFeet", sounds: ["zx/stepl", "zx/stepr"], absent: ["zx/stepgen"], volume: 1.0, steps: 4 },
  MAP03: { flat: "FLAT1", terrain: "ZxStepDistance", sounds: ["zx/stepd"], absent: [], volume: 0.6, steps: 5 },
};

// [Doruk-Aksoy] The TERRAIN lump: UZDoom no longer reads the seconds keywords, so its copy gives MAP02 the same times in tics.
export function terrainLump({ uzdoom = false } = {}) {
  const feetTimes = uzdoom ? ["\twalksteptics 10", "\trunsteptics 5"] : ["\twalkingsteptime 0.3", "\trunningsteptime 0.15"];
  return [
    "splash ZxStepWater", "{", `\tsmallclass ${SPLASH}`, "\tsmallclip 0", "}",
    "terrain ZxStepTics", "{", "\tstepsounds zx/stepgen", "\tstepvolume 0.8", "\twalksteptics 10", "\trunsteptics 5", "\tsplash ZxStepWater", "}",
    "terrain ZxStepFeet", "{", "\tleftstepsounds zx/stepl", "\trightstepsounds zx/stepr", "\tstepvolume 1.0", ...feetTimes, "\tsplash ZxStepWater", "}",
    "terrain ZxStepDistance", "{", "\tstepsounds zx/stepd", "\tstepvolume 0.6", "\tstepdistance 48", "\tstepdistanceminvel 2", "\tsplash ZxStepWater", "}",
    ...Object.values(FLOORS).map((f) => `floor ${f.flat} ${f.terrain}`),
  ].join("\n") + "\n";
}

const LUMPS = { "zx/stepgen": "DSZXSG", "zx/stepl": "DSZXSL", "zx/stepr": "DSZXSR", "zx/stepd": "DSZXSD" };
export const SNDINFO = Object.entries(LUMPS).flatMap(([name, lump]) => [`${name} ${lump}`, `$limit ${name} 0`]).join("\n") + "\n";

export const DECORATE = [
  "actor ZxStepper : DoomPlayer", "{", "\t+PLAYERPAWN.MAKEFOOTSTEPS", "}",
  `actor ${SPLASH}`, "{", "\t+NOBLOCKMAP", "\t+NOGRAVITY", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A 70", "\t\tStop", "\t}", "}",
].join("\n") + "\n";

export const MAPINFO = `gameinfo\n{\n\tplayerclasses = "ZxStepper"\n}\n`;

// [Doruk-Aksoy] Script 1 logs how many splashes the map holds, as "zxsplash N", in either engine.
export const STRINGS = ["zxsplash ", SPLASH];
export const countScript = () => acsScripts([{ number: 1, open: false, code: [PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 0,
  PCD.THINGCOUNTNAME, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE] }], STRINGS);

// [Doruk-Aksoy] A long room of one floor, the players' starts at its south end facing north.
export function buildMap(flat) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 2048, { heightfloor: 0, heightceiling: 256, texturefloor: flat, textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 96, angle: 90, type: 1 });
  addPlayerStarts(m, [[128, 96], [384, 96]]);
  return m;
}

export const buildFootstepsPk3 = (opts = {}) => pk3([
  ...MAPS.map((name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, buildMap(FLOORS[name].flat), { behavior: countScript() })) })),
  { name: "decorate.txt", data: DECORATE },
  { name: "terrain.txt", data: terrainLump(opts) },
  { name: "sndinfo.txt", data: SNDINFO },
  { name: "mapinfo.txt", data: MAPINFO },
  ...Object.values(LUMPS).map((lump) => ({ name: `sounds/${lump.toLowerCase()}.lmp`, data: dmxSound(11025) })),
]);

// [Doruk-Aksoy] Each step sound listsoundchannels lists, by name, with every copy's volume.
export function stepSounds(text) {
  const out = {};
  for (const m of String(text).matchAll(/^(zx\/step\w+) at .*?volume ([\d.]+)/gm)) (out[m[1]] ||= []).push(Number(m[2]));
  return out;
}

// [Doruk-Aksoy] What is wrong with one machine's sounds while the player walks: each wanted sound playing at the floor's volume times the cvar's, none unwanted.
export function walkFaults(who, text, floor) {
  const got = stepSounds(text);
  const want = (floor.volume * FOOTSTEP_VOLUME).toFixed(2);
  const faults = floor.sounds.filter((s) => !got[s]).map((s) => `${who} plays no ${s}`);
  faults.push(...floor.sounds.filter((s) => got[s] && got[s].some((v) => v.toFixed(2) !== want)).map((s) => `${who} plays ${s} at ${got[s].join(", ")}, not ${want}`));
  faults.push(...floor.absent.filter((s) => got[s]).map((s) => `${who} plays ${s}, which this floor does not step`));
  return faults;
}

// [Doruk-Aksoy] What is wrong with a machine that must play no step sound: one standing still, or a server.
export function silentFaults(who, text) {
  const got = Object.keys(stepSounds(text));
  return got.length ? [`${who} still plays ${got.join(", ")}`] : [];
}

// [Doruk-Aksoy] The splash count script 1 logged, or null.
export function loggedSplashes(text) {
  const m = /zxsplash (\d+)/.exec(String(text));
  return m ? Number(m[1]) : null;
}

// [Doruk-Aksoy] What is wrong with a walk's splash count against the steps UZDoom takes, a step either way allowed for when the count is read.
export function stepCountFaults(who, count, floor) {
  if (count === null) return [`${who} logged no splash count`];
  return Math.abs(count - floor.steps) <= 1 ? [] : [`${who} splashed ${count} times in a ${WALK_TICS}-tic walk, not ${floor.steps}`];
}

const mapOf = (label) => String(label).split(" ")[0];
const channels = (c) => cap.exec(c, "listsoundchannels", { quietMs: 300 });
const splashes = async (c) => ((await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || []).filter((a) => a.c === SPLASH).length;

// [Doruk-Aksoy] The player walks, each machine is read, then it stands until every step has faded and each is read again.
async function walkAndStand(walker, readers, floor, faults, waitOn, { counted = null } = {}) {
  await cap.exec(walker, "+forward", { quietMs: 60 });
  await cap.waitTics(waitOn, WALK_TICS);
  if (counted) faults.push(...stepCountFaults(counted[0], loggedSplashes(await cap.exec(counted[1], "puke 1", { quietMs: 300 })), floor));
  const held = [];
  for (const [who, c, hears] of readers) {
    const n = await splashes(c);
    held.push([who, n, hears]);
    faults.push(...(hears ? walkFaults(who, await channels(c), floor) : silentFaults(who, await channels(c))));
    if (hears && n === 0) faults.push(`${who} holds no ${SPLASH}`);
    if (!hears && n > 0) faults.push(`${who} holds ${n} ${SPLASH}, a splash nobody is sent`);
  }
  await cap.exec(walker, "-forward", { quietMs: 60 });
  await cap.waitTics(waitOn, 70);
  for (const [who, c] of readers) faults.push(...silentFaults(`${who} after the player stood`, await channels(c)));
  return held;
}

export async function judgeLaunch(c, inst, label) {
  const floor = FLOORS[mapOf(label)];
  await cap.waitTics(c, 5);
  const faults = [];
  await walkAndStand(c, [["the game", c, true]], floor, faults, c, { counted: ["the game", c] });
  return result(label, faults, `a walk on ${floor.terrain} plays ${floor.sounds.join(" and ")}, splashes ${floor.steps} times as in UZDoom, and standing stops them`);
}

export async function judgeNetplay(set, label) {
  const floor = FLOORS[mapOf(label)];
  const player = set.clients.find((m) => m.role === "player");
  const readers = [["the server", set.server.c, false], ...set.clients.map((m) => [`the ${m.role}`, m.c, true])];
  const faults = [];
  const held = await walkAndStand(player.c, readers, floor, faults, set.server.c);
  // [Doruk-Aksoy] The observer judges the walk from the player's speed, a tic or two behind the player's own input.
  const counts = held.filter(([, , hears]) => hears).map(([who, n]) => `${who} ${n}`);
  const ns = held.filter(([, , hears]) => hears).map(([, n]) => n);
  if (Math.max(...ns) - Math.min(...ns) > 1) faults.push(`the clients' splash counts part: ${counts.join(", ")}`);
  return result(label, faults, `the player's and the observer's walk on ${floor.terrain} plays ${floor.sounds.join(" and ")} and splashes alike, the server makes none, and standing stops them`);
}

// [Doruk-Aksoy] UZDoom on one map: the walk, then script 1's count; one launch per map, as its hidden runner wants.
export const uzdoomChain = () => ["cl_run 0", "wait 35", "+forward", `wait ${WALK_TICS}`, "puke 1", "-forward", "wait 5", "quit"].join(";");

export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "decoratefootsteps-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "decoratefootsteps-uz.pk3");
  fs.writeFileSync(file, buildFootstepsPk3({ uzdoom: true }));
  const faults = MAPS.flatMap((map) => stepCountFaults(`UZDoom on ${map}`, loggedSplashes(run({ pk3: file, map, chain: uzdoomChain(), dir: path.join(dir, map), timeoutMs: 60000 })), FLOORS[map]));
  return result("uzdoom", faults, `UZDoom's walks splash ${MAPS.map((m) => FLOORS[m].steps).join(", ")} times`);
}

const CVARS = { snd_footstepvolume: FOOTSTEP_VOLUME, cl_run: 0 };
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, ...CVARS } }];
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS, clientCvars: CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS, clientCvars: CVARS },
];

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "decoratefootsteps", wad: buildFootstepsPk3(), maps: MAPS, sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
    compareOfflineAndOnline);
}
