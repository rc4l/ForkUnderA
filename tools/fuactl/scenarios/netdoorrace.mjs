// [Kaori-Chani] An animated door opening as its sector's closing door ends, the snapshot stream
// held back: exit 0 when every client's ceiling stands at the server's open height.
//
// usage:  node scenarios/netdoorrace.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { ANIMDEFS } from "./linespecials.mjs";

// [Kaori-Chani] PCD_TAGWAITDIRECT and Door_Animated, which acs.mjs and doomnums.mjs do not name.
export const TAGWAITDIRECT = 62, DOOR_ANIMATED = 14;
// [Kaori-Chani] The tag, the open ceiling, the close's speed (64 tics, past its held start record),
// the animation's tics a frame, and a delay of 0, which leaves no closing write to mend it.
export const TAG = 7, OPEN = 128, CLOSE_SPEED = 16, ANIM_SPEED = 4, ANIM_DELAY = 0;
// [Kaori-Chani] Every snapshot datagram held back 12 others, about as many tics, past the close's
// GONE, while the reliable stream carries the animated door's open at once.
export const HOLDBACK = 100, HOLDBACK_GAP = 12;
// [Kaori-Chani] Tics from the script to the holdback's end, then to the read.
export const RACE_TICS = 140, SETTLE_TICS = 70;
// [Kaori-Chani] The door sector, made after the room, so world.sectorstate's index 1.
export const DOOR = [448, 640, 576, 704], DOOR_INDEX = 1;
// [Kaori-Chani] Ten seconds for a busy client's report.
const MORE = 350;

// [Kaori-Chani] Puked on the server: the door closes, and the tic its mover ends the animated door
// opens on the same sector.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Door_Close, [TAG, CLOSE_SPEED]), TAGWAITDIRECT, TAG,
      ...callSpecial(DOOR_ANIMATED, [TAG, ANIM_SPEED, ANIM_DELAY]), PCD.TERMINATE] },
];

export function buildDoorRaceMap() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256,
    texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
  () => ({ side: { texturemiddle: "STARTAN2" } }));
  const door = m.sector({ heightfloor: 0, heightceiling: OPEN, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192, id: TAG });
  // [Kaori-Chani] Each line faces the door, its top the animated door's picture, as linespecials'.
  const edge = { texturetop: "STARTAN2", texturebottom: "STARTAN2" };
  const inner = { ...edge, texturetop: "SPCDOOR1" };
  const [x0, y0, x1, y1] = DOOR;
  m.opening(x0, y0, x0, y1, door, room, inner, edge);
  m.opening(x0, y1, x1, y1, door, room, inner, edge);
  m.opening(x1, y1, x1, y0, door, room, inner, edge);
  m.opening(x1, y0, x0, y0, door, room, inner, edge);
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128], [768, 128]]);
  return m;
}

export function buildDoorRacePk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDoorRaceMap(), { behavior })) },
    { name: "animdefs.txt", data: ANIMDEFS },
  ]);
}

// [Kaori-Chani] Each GONE that met a write its mover's ownership held back, summed over a log's
// [snap] movers lines, or null with none.
export function goneMetOf(text) {
  const all = [...String(text ?? "").matchAll(/\((\d+) met by the owner's gone\)/g)];
  return all.length ? all.reduce((n, x) => n + Number(x[1]), 0) : null;
}

// [Kaori-Chani] The server's faults: a door that never opened, so the race went untested.
export function judgeServerDoor(ceiling) {
  if (ceiling === null || ceiling === undefined) return ["read no door sector"];
  if (ceiling <= 0) return [`its door's ceiling is ${ceiling}, so the animated door never opened`];
  return [];
}

// [Kaori-Chani] A client's faults: its ceiling off the server's, and at the snapshot's levels no
// GONE that met a held write, so the race went untested there.
export function judgeClientDoor(ceiling, want, met, snap) {
  const faults = [];
  if (ceiling !== want)
    faults.push(`its door's ceiling is ${ceiling ?? "unread"}, not the server's ${want}`);
  if (snap && !(met > 0))
    faults.push(`no GONE met a held write (${met ?? "no movers line"}), so the race went untested`);
  return faults;
}

// [Kaori-Chani] `command` on every client, then until each has written a report past it.
async function reportNow(set, command) {
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of set.clients) await cap.exec(m.c, command, { quietMs: 120 });
  const unreported = () => set.clients.some((m) =>
    !/\[snap\] movers/.test(readEngineLog(m.inst).slice(from.get(m))));
  for (let t = 0; t < MORE && unreported(); t += 5) await cap.waitTics(set.server.c, 5);
}

const ceilingOf = async (c) => (await c.rpc("world.sectorstate", { first: DOOR_INDEX, count: 1 })
  .catch(() => null))?.sectors?.find((r) => r.i === DOOR_INDEX)?.ceiling;

export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c;
  const snap = Number(config?.serverCvars?.fua_snap ?? 0) !== 0;
  await cap.waitTics(sc, 35);
  if (snap) {
    await reportNow(set, "fua_snap_stats 1");
    for (const m of set.clients) await cap.exec(m.c, "fua_snap_stats 60", { quietMs: 120 });
  }
  const before = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  await cap.exec(sc, `fua_snap_debug_holdbackgap ${HOLDBACK_GAP}`, { quietMs: 100 });
  await cap.exec(sc, `fua_snap_debug_holdback ${HOLDBACK}`, { quietMs: 100 });
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, RACE_TICS);
  await cap.exec(sc, "fua_snap_debug_holdback 0", { quietMs: 100 });
  await cap.waitTics(sc, SETTLE_TICS);
  const want = await ceilingOf(sc);
  const faults = judgeServerDoor(want).map((f) => `${who(set.server)}: ${f}`);
  const got = new Map();
  for (const m of set.clients) got.set(m, await ceilingOf(m.c));
  if (snap) await reportNow(set, "fua_snap_stats 1");
  const met = new Map(set.clients.map((m) =>
    [m, goneMetOf(readEngineLog(m.inst).slice(before.get(m)))]));
  if (!faults.length)
    for (const m of set.clients)
      faults.push(...judgeClientDoor(got.get(m), want, met.get(m), snap)
        .map((f) => `${who(m)}: ${f}`));
  const metText = snap ? `; GONEs that met a held write: ${set.clients.map((m) =>
    `${who(m)} ${met.get(m)}`).join(", ")}` : "";
  return result(label, faults, `every client's door stands open at the server's ${want}`
    + metText);
}

// [Kaori-Chani] Legacy as the control, whose clients take every write, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdoorrace", wad: buildDoorRacePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
