// [Doruk-Aksoy] A DEHACKED thing's "FUA Bits" line, and debris that patch takes off the net. Exit 0 when a thing's flags are set and cleared by name, a CLIENTSIDEONLY spawner sees the
// [Doruk-Aksoy] player on its own client and spawns an FUA_EFFECT missile that becomes an effect though it tracks the player, and a synced thing's DEHACKED frame spawns CLIENTSIDEONLY
// [Doruk-Aksoy] debris: all of it in a game offline, and in a netgame only the synced things on the server and the rest on every client, a late joiner's included.
//
// usage:  node scenarios/fuabits.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addClient } from "../src/netplay.mjs";
import { onSnapshots, addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { parseEffects } from "./effects.mjs";

// [Doruk-Aksoy] DeHackEd thing N is the pool's Deh_Actor_N-1.
export const SPAWNER = "Deh_Actor_156", FLAKE = "Deh_Actor_157", FLAGGED = "Deh_Actor_158", GUSHER = "Deh_Actor_159", DEBRIS = "Deh_Actor_160";
// [Doruk-Aksoy] The vanilla flag word's bits the flagged thing is judged by.
export const SOLID = 0x2, NOGRAVITY = 0x200;
const FIX = (n) => Math.round(n * 65536);
const BAL1 = 18, BAL2 = 19;
const thing = (n, num, lines) => [`Thing ${n}`, `ID # = ${num}`, ...lines, ""];
const frame = (n, sprite, tics, next, lines = []) => [`Frame ${n}`, `Sprite number = ${sprite}`, "Sprite subnumber = 0", `Duration = ${tics}`, `Next frame = ${next}`, ...lines, ""];

// [Doruk-Aksoy] The spawner looks at 1200 and spawns from 1201 once it sees the player, 1210 is the flake, 1220 the flagged thing, 1230 the synced gusher and 1240 its debris.
export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  ...thing(157, 20397, ["Bits = NOGRAVITY", "FUA Bits = CLIENTSIDEONLY", "Initial frame = 1200", "First moving frame = 1201"]),
  ...thing(158, 20398, ["Bits = MISSILE+NOGRAVITY", `Width = ${FIX(2)}`, `Height = ${FIX(2)}`, "FUA Bits = FUA_EFFECT", "Initial frame = 1210", "Death frame = 0"]),
  ...thing(159, 20399, ["Bits = SOLID", "FUA Bits = -SOLID, NOGRAVITY | NOBLOCKMAP", "Initial frame = 1220"]),
  ...thing(160, 20400, ["Bits = NOGRAVITY", "Initial frame = 1230"]),
  ...thing(161, 20401, ["Bits = NOGRAVITY", "FUA Bits = +CLIENTSIDEONLY", "Initial frame = 1240"]),
  ...frame(1200, BAL1, 1, 1200),
  ...frame(1201, BAL1, 8, 1201, ["Args1 = 158", `Args5 = ${FIX(96)}`, `Args8 = ${FIX(-1)}`]),
  ...frame(1210, BAL2, 4, 1210),
  ...frame(1220, BAL2, -1, 1220),
  ...frame(1230, BAL1, 8, 1230, ["Args1 = 161", `Args5 = ${FIX(32)}`]),
  ...frame(1240, BAL2, 70, 0),
  "[CODEPTR]", "FRAME 1200 = Look", "FRAME 1201 = SpawnObject", "FRAME 1230 = SpawnObject", "",
].join("\n");

export function buildFuaBitsMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  m.thing({ x: 512, y: 512, angle: 270, type: 20397 });
  m.thing({ x: 256, y: 512, angle: 270, type: 20399 });
  m.thing({ x: 768, y: 512, angle: 270, type: 20400 });
  return m;
}

export const buildFuaBitsPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildFuaBitsMap())) },
  { name: "dehacked.txt", data: DEHACKED },
]);

// [Doruk-Aksoy] What one machine holds of the patch's cosmetic things: how many of each class are actors, and how many flakes are effects.
export async function census(c, { exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = {}) {
  const held = {};
  for (const cls of [SPAWNER, FLAKE, DEBRIS]) held[cls] = ((await c.rpc("world.thinkers", { class: cls }))?.thinkers || []).filter((t) => t.class === cls).reduce((n, t) => n + t.count, 0);
  held.effects = parseEffects(await exec(c, "fua_dev_effects list")).rows.filter((r) => r.cls === FLAKE && r.kind === "record").length;
  return held;
}

// [Doruk-Aksoy] Where a machine that draws falls short: the spawner, flakes that are effects and no more actors than one just spawned, and debris.
export function drawnFaults(held) {
  const faults = [];
  if (held[SPAWNER] < 1) faults.push("no spawner");
  if (held.effects < 3) faults.push(`${held.effects} flakes are effects`);
  if (held[FLAKE] > 1) faults.push(`${held[FLAKE]} flakes are actors`);
  if (held[DEBRIS] < 3) faults.push(`${held[DEBRIS]} pieces of debris`);
  return faults;
}

// [Doruk-Aksoy] And a server, which holds none of them.
export const serverFaults = (held) => Object.entries(held).filter(([, n]) => n > 0).map(([what, n]) => `holds ${n} ${what}`);

// [Doruk-Aksoy] The flagged thing's SOLID cleared and its NOGRAVITY set by name.
export function flagFaults(rows) {
  const row = rows.find((r) => r.c === FLAGGED);
  if (!row) return [`no ${FLAGGED}`];
  return (row.fl & SOLID) || !(row.fl & NOGRAVITY) ? [`${FLAGGED}'s flags are 0x${(row.fl >>> 0).toString(16)}`] : [];
}

export const SETTLE_TICS = 70;

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows, count = census } = deps;
  await waitTics(c, SETTLE_TICS);
  return result(label, [...drawnFaults(await count(c)), ...flagFaults(await rows(c, { members: 1 }))],
    "the spawner saw the player, its tracking flakes are effects, the frame threw its debris and the flags took their names");
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows, count = census, join = addClient } = deps;
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(set.server.c, SETTLE_TICS);
  const faults = [...serverFaults(await count(set.server.c)), ...flagFaults(await rows(set.server.c, { members: 1 }))].map((f) => `the server: ${f}`);
  for (const m of set.clients.includes(joiner) ? set.clients : [...set.clients, joiner]) faults.push(...drawnFaults(await count(m.c)).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "the server holds none of the snow or debris, every client and a late joiner its own");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = onSnapshots([{ name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } }]);

runScenarioIfMain(import.meta.url, () => ({ name: "fuabits", wad: buildFuaBitsPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
