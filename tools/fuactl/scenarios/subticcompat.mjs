// [Doruk-Aksoy] Sub-tic frames leave stock content alone (features/subtic): exit 0 when stock Freedoom monsters fighting one another and a player
// firing every stock weapon in turn run, tic for tic over a seeded level, the same world (sim.hash: every actor's place, speed, health, tics,
// sprite and frame, and the random numbers drawn) and the same weapon layers on this build as on a reference build without the feature, named by
// FUACTL_REFERENCE_ENGINE; without one it is skipped. A build that changes a stock frame's time differs from the tic that frame runs.
//
// usage:  FUACTL_REFERENCE_ENGINE=<main build's forkundera.exe> node scenarios/subticcompat.mjs
import fs from "node:fs";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Stock monsters by editor number, set on one another in pairs (tid 1 with 2, 3 with 4, ...).
export const MONSTERS = [3004, 9, 65, 3001, 3002, 3005, 69, 66, 67, 68];
// [Doruk-Aksoy] Every stock weapon, each fired for WEAPON_TICS with fire held, switched to by ACS so the switch lands on the same tic on both builds.
export const WEAPONS = ["Fist", "Chainsaw", "Pistol", "Shotgun", "SuperShotgun", "Chaingun", "RocketLauncher", "PlasmaRifle", "BFG9000"];
const AMMO = [["Clip", 400], ["Shell", 100], ["RocketAmmo", 100], ["Cell", 600]];
const WEAPON_TICS = 80, SEED = 20261214, MF_COUNTKILL = 0x400000;
// [Doruk-Aksoy] The level time the trace starts, well after the bridge holds the tics, and how many tics it records.
export const START = 105, TRACE = WEAPONS.length * WEAPON_TICS + 60;
export const STRINGS = [...WEAPONS, ...AMMO.map(([a]) => a)];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] ENTER, so the player is its activator: weapons and ammo given, each pair set on each other; then, once the trace starts, a weapon every WEAPON_TICS.
const enterScript = (at) => {
  const s = new AcsScript().emit(...WEAPONS.flatMap((w) => [PCD.PUSHNUMBER, S[w], PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY]),
    ...AMMO.flatMap(([a, n]) => [PCD.PUSHNUMBER, S[a], PCD.PUSHNUMBER, n, PCD.GIVEINVENTORY]),
    ...MONSTERS.flatMap((_, i) => callSpecial(SPECIAL.Thing_Hate, [i + 1, (i ^ 1) + 1, 0])), PCD.DELAYDIRECT, START);
  for (const w of WEAPONS) s.emit(PCD.PUSHNUMBER, S[w], PCD.SETWEAPON, PCD.DROP, PCD.DELAYDIRECT, WEAPON_TICS);
  return s.emit(PCD.TERMINATE).words(at);
};

export function buildCompatPk3() {
  const m = new UdmfMap();
  const floor = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  // [Doruk-Aksoy] The arena, and apart from it a booth no monster sees into, long enough that the player's rockets burst far from it.
  m.room(0, 0, 1536, 1024, floor, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.room(2048, 0, 2176, 1024, floor, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 2112, y: 64, angle: 90, type: 1 });
  MONSTERS.forEach((type, i) => m.thing({ x: 256 + 1024 * (i % 2), y: 128 + 160 * Math.floor(i / 2), angle: i % 2 ? 180 : 0, type, id: i + 1 }));
  const behavior = acsScripts([{ code: enterScript, type: SCRIPT.ENTER, number: 1 }], STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }]);
}

// [Doruk-Aksoy] One tic of the trace: the world's fingerprint and each weapon layer's state, time and place.
async function ticRow(c) {
  const hash = (await c.rpc("sim.hash", {}))?.hash;
  const layers = ((await c.rpc("player.layers", {}))?.layers || []).map((l) => `${l.layer}:${l.owner}+${l.offset}:${l.tics}:${l.sx},${l.sy}`).join(" ");
  return `${hash} ${layers}`;
}

// [Doruk-Aksoy] Seeded, the level started again, held at START, then fire held and a tic stepped and recorded at a time.
export async function traceLaunch(c) {
  await c.rpc("sim.seed", { op: "set", value: SEED });
  await cap.exec(c, "map MAP01", { quietMs: 200 });
  await cap.waitInLevel(c);
  await cap.exec(c, "fua_debug_holdtics 1", { quietMs: 60 });
  const now = async () => (await c.rpc("sim.tic", {})).leveltime;
  if ((await now()) >= START) throw new Error(`the level ran past tic ${START} before its tics were held`);
  while ((await now()) < START) await cap.stepTic(c);
  await cap.exec(c, "+attack", { quietMs: 60 });
  const rows = [];
  for (let t = 0; t < TRACE; t++) {
    await cap.stepTic(c);
    rows.push(await ticRow(c));
  }
  await cap.exec(c, "-attack", { quietMs: 60 });
  await cap.exec(c, "fua_debug_holdtics 0", { quietMs: 60 });
  const actors = (await c.rpc("world.actors", {}))?.actors || [];
  return { rows, dead: actors.filter((a) => a.player < 0 && a.health <= 0 && (a.fl & MF_COUNTKILL)).length };
}

// [Doruk-Aksoy] What a trace must show to have tested anything: every stock weapon up, a world that keeps changing, and monsters killed by one another.
export function exerciseFaults(trace) {
  const faults = WEAPONS.filter((w) => !trace.rows.some((r) => r.includes(` 1:${w}+`))).map((w) => `the ${w} never showed`);
  const changes = trace.rows.filter((r, i) => i && r.split(" ")[0] !== trace.rows[i - 1].split(" ")[0]).length;
  if (changes < trace.rows.length / 2) faults.push(`the world changed on ${changes} of ${trace.rows.length} tics`);
  if (trace.dead < 1) faults.push("no monster died, so they never fought");
  return faults;
}

// [Doruk-Aksoy] What is wrong between the two traces: a length off, or the first tic they differ at, with what each recorded.
export function traceFaults(reference, ours) {
  if (!reference || !ours) return [`no trace from ${reference ? "this build" : "the reference build"}`];
  if (reference.dead !== ours.dead) return [`${reference.dead} monsters died on the reference build, ${ours.dead} on ours`];
  return rowFaults(reference.rows, ours.rows);
}

function rowFaults(reference, ours) {
  const at = reference.findIndex((row, i) => row !== ours[i]);
  if (at < 0 && reference.length === ours.length) return [];
  if (at < 0) return [`the traces ran ${reference.length} and ${ours.length} tics`];
  return [`from level tic ${START + at + 1} the builds differ: reference ${reference[at].slice(0, 160)} | ours ${String(ours[at]).slice(0, 160)}`];
}

export const SIDES = [{ name: "reference", launchCvars: { ...MUTE, sv_nomonsters: 0 } }, { name: "ours", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

// [Doruk-Aksoy] Both builds traced, the reference first, then judged as one line; skipped with no reference build.
export async function compareCompat(opts, { reference = process.env.FUACTL_REFERENCE_ENGINE, compare = compareEachLaunch } = {}) {
  if (!reference || !fs.existsSync(reference)) return { lines: [`SKIP subticcompat: no reference build at ${reference || "(unset)"} (set FUACTL_REFERENCE_ENGINE)`], failed: 0 };
  const traces = {};
  const sides = opts.sides.map((s) => (s.name === "reference" ? { ...s, engine: reference } : s));
  const out = await compare({ ...opts, sides, judgeLaunch: async (c, inst, label) => {
    traces[label.split(" ").pop()] = await traceLaunch(c);
    return { line: `traced ${label}`, failed: 0 };
  } });
  if (out.failed) return out;
  const faults = [...(traces.ours ? exerciseFaults(traces.ours) : []), ...traceFaults(traces.reference, traces.ours)];
  const label = `${opts.maps[0]} vs reference`;
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: over ${TRACE} tics stock monsters (${traces.ours.dead} killed by one another) and every stock weapon ran the reference build's world and weapon layers tic for tic`], failed: faults.length ? 1 : 0 };
}

compareCompat.judgedAlone = true;
// [Doruk-Aksoy] Two builds' traces, which no backend API changes, so no API pass runs it.
compareCompat.worldOnly = true;

runScenarioIfMain(import.meta.url, () => ({ name: "subticcompat", wad: buildCompatPk3(), maps: ["MAP01"], sides: SIDES }), compareCompat);
