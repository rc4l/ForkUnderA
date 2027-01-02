// [MGOOOOOO] A map reset, which every survival round starts with, on every machine: two doors that close 30 seconds in close on each client as on the server, one that joined after the reset included, and the 3D midtextures that rode a lift
// and an instant floor stand where the map put them, for someone who joined with the floors up too; exit 0 when each client's ceiling and texture offsets are the server's, before the reset and after.
//
// usage:  node scenarios/netresettimeddoor.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, addClient } from "../src/netplay.mjs";

// [MGOOOOOO] The door-closes-in-30 sector special, Sector_Attach3dMidtex and Floor_RaiseInstant, by their numbers in a zdoom map.
const CLOSES_IN_30 = 74, ATTACH_3DMIDTEX = 48, RAISE_INSTANT = 67, LIFT = 7, JUMP = 8, GRATE_LINE = 9;
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALLS = { texturemiddle: "STARTAN2" };
// [MGOOOOOO] world.sectorstate's indices of the doors, made after the room and the floors, and their open ceiling.
const DOORS = [1, 4], OPEN = 128;
// [MGOOOOOO] The door starts to shut 1050 tics after a reset, two units a tic, and is read on each machine every few tics from a little before that.
const STARTS = 1050, HALFWAY = 64, BEHIND = 32;
const RAISE = 2, RAISED = 64;

export function buildResetWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 512, ROOM, () => ({ side: WALLS }));
  m.block(384, 256, 512, 384, { ...ROOM, heightceiling: OPEN, special: CLOSES_IN_30 }, room, () => ({ texturetop: "BIGDOOR2" }), () => ({ texturetop: "BIGDOOR2" }));
  // [MGOOOOOO] Each floor's far edge carries a grate, which its own special fastens to that floor.
  const grate = { texturemiddle: "MIDGRATE", texturebottom: "STARTAN2" };
  for (const [i, tag] of [LIFT, JUMP].entries())
    m.block(640 + i * 192, 256, 768 + i * 192, 384, { ...ROOM, id: tag }, room, () => ({ texturebottom: "STARTAN2", ...grate }), () => grate,
      (edge) => (edge === "north" ? { id: GRATE_LINE + i, midtex3d: true, special: ATTACH_3DMIDTEX, arg0: 0, arg1: tag, arg2: 0 } : {}));
  m.block(128, 256, 256, 384, { ...ROOM, heightceiling: OPEN, special: CLOSES_IN_30 }, room, () => ({ texturetop: "BIGDOOR2" }), () => ({ texturetop: "BIGDOOR2" }));
  addPlayerStarts(m, [[128, 128], [256, 128], [640, 128], [896, 128]]);
  return wad(mapLumps("MAP01", m, { behavior: acsScripts([
    { number: RAISE, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Floor_RaiseByValue, [LIFT, 64, RAISED]), ...callSpecial(RAISE_INSTANT, [JUMP, 0, RAISED / 8]), PCD.TERMINATE] }]) }));
}

// [MGOOOOOO] The offsets fua_snap_planedump prints for the textures fastened to floors, in map units, by sector.
export const grateOffsets = (dump) => [...String(dump).matchAll(/midtex floor: line \d+ yoff (-?\d+)/g)].map((m) => Number(m[1]) / 65536);

const machines = (set) => [set.server, ...set.clients];
async function readings(set) {
  const out = [];
  for (const m of machines(set)) {
    const rows = (await m.c.rpc("world.sectorstate", { first: 0, count: 5 }))?.sectors || [];
    const [grate, jumpGrate] = grateOffsets(await cap.exec(m.c, "fua_snap_planedump", { quietMs: 400 }));
    out.push({ who: who(m), ceiling: rows[DOORS[0]]?.ceiling, ceiling2: rows[DOORS[1]]?.ceiling, lift: rows[2]?.floor, jump: rows[3]?.floor, grate, jumpGrate });
  }
  return out;
}

// [MGOOOOOO] Every machine's ceilings over the doors, a row each few tics for each door, until the server's are shut or the time is up.
async function closing(set) {
  const rows = DOORS.map(() => []);
  for (const until = Date.now() + 15000; Date.now() < until;) {
    const seen = await Promise.all(machines(set).map(async (m) => (await m.c.rpc("world.sectorstate", { first: 0, count: 5 }))?.sectors || []));
    for (const [i, door] of DOORS.entries()) {
      const row = seen.map((s) => s[door]?.ceiling);
      if (row[0] !== rows[i].at(-1)?.[0]) rows[i].push(row);
    }
    if (rows.every((r) => r.at(-1)[0] === 0)) break;
    await cap.waitTics(set.server.c, 3);
  }
  return rows;
}

// [MGOOOOOO] What is wrong with the way down: the server's door never shut, or a client's was more than `behind` units above it with the server's past halfway.
export function closingFaults(rows, names, halfway = HALFWAY, behind = BEHIND) {
  if (rows.at(-1)?.[0] !== 0) return [`the server's door stood at ${rows.at(-1)?.[0]} and never shut`];
  return names.flatMap((name, i) => {
    const late = rows.find((r) => r[0] <= halfway && r[0] > 0 && r[i] - r[0] > behind);
    return late ? [`with the server's door at ${late[0]} the one on ${name} stood at ${late[i]}`] : [];
  });
}

const each = (rows, key, want, what) => rows.filter((r) => !(Math.abs(r[key] - want) < 0.01)).map((r) => `${what} on ${r.who} at ${r[key]}, not ${want}`);

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, 35);
  const start = await readings(set);
  await cap.exec(sc, `puke ${RAISE}`);
  await cap.waitTics(sc, 70);
  await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 35);
  const raised = await readings(set);
  await cap.exec(sc, "resetmap");
  await cap.waitTics(sc, 70);
  const reset = await readings(set);
  const FLOORS = [["lift", "the raised floor"], ["jump", "the instant floor"]], GRATES = [["grate", "the grate"], ["jumpGrate", "the instant floor's grate"]];
  const faults = [["ceiling", "the door"], ["ceiling2", "the second door"]].flatMap(([key, what]) => [...each(start, key, OPEN, `before the reset ${what}`), ...each(reset, key, OPEN, `after the reset ${what}`)]);
  faults.push(
    ...FLOORS.flatMap(([key, what]) => [...each(raised, key, RAISED, `before the reset ${what}`), ...each(reset, key, 0, `after the reset ${what}`)]),
    ...GRATES.flatMap(([key, what]) => [...each(raised, key, start[0][key] + RAISED, `before the reset ${what}`), ...each(reset, key, start[0][key], `after the reset ${what}`)]));
  await Promise.all([cap.waitTics(sc, STARTS - 105, { timeoutMs: 60000 }), addClient(set, { role: "observer" })]);
  const way = await closing(set);
  faults.push(...way.flatMap((rows, i) => closingFaults(rows, machines(set).map(who)).map((fault) => `door ${i + 1}: ${fault}`)));
  if (process.env.ZX_CHANGES_LOG) console.log(JSON.stringify(way));
  return result(label, faults, "both doors shut on every machine 30 seconds after the reset, and the grates stood where the map put them");
}

// [MGOOOOOO] Survival with a countdown that outlasts the run, so only resetmap resets the map.
const RESETS = { survival: 1, sv_survivalcountdowntime: 600 };
export const CONFIGS = [
  { name: "level2", players: 1, serverCvars: { ...LEVEL2_SNAP_CVARS, ...RESETS } },
  { name: "legacy", players: 1, serverCvars: { ...LEGACY_SERVER_CVARS, ...RESETS } },
  { name: "snap3", players: 1, serverCvars: { ...SNAP_SERVER_CVARS, ...RESETS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netresettimeddoor", wad: buildResetWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
