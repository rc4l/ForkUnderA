// [Doruk-Aksoy] eeplanes' yard on a level-3 netgame: exit 0 when every machine's yard planes and copied wall name the server's EE plane (MAP01) or horizon (MAP02) slot with its type and origin, so a client draws the origin's planes there.
//
// usage:  node scenarios/neteeplanes.mjs
import { pk3, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { buildEEPlaneMap, PLANE, HORIZON, TAG } from "./eeplanes.mjs";

// [Doruk-Aksoy] The table's numbers for the two EE types, UZDoom's PORTS_PLANE and PORTS_HORIZON.
export const EE_TYPES = [4, 5];
const map = (type) => { const m = buildEEPlaneMap(type); addPlayerStarts(m, [[384, 96], [640, 96]]); return m; };
const sample = map(PLANE);
export const YARD = sample.sectors.findIndex((s) => s.id === TAG);
// [Doruk-Aksoy] The origin is the sector of the setup line's front side.
export const ORIGIN = sample.sides[sample.lines.find((l) => l.special === 57 && l.arg1 === PLANE).sidefront].sector;
export const WALL_LINE = sample.lines.findIndex((l) => l.special === 57 && l.arg1 === 5);

// [Doruk-Aksoy] One machine's faults against the server's: a plane or the wall naming another slot, or a slot that is not an EE portal from the origin.
export function planeFaults({ floor, ceiling, wall, rows }, server) {
  const faults = [];
  for (const [name, slot, want] of [["floor", floor, server.floor], ["ceiling", ceiling, server.ceiling], ["wall", wall, server.wall]]) {
    if (slot !== want) { faults.push(`its ${name} names slot ${slot}, not the server's ${want}`); continue; }
    const row = rows?.[slot];
    if (!EE_TYPES.includes(row?.type)) faults.push(`its ${name}'s slot ${slot} is type ${row?.type}, not an EE plane or horizon`);
    else if (row.origin !== ORIGIN) faults.push(`its ${name}'s slot ${slot} opens onto sector ${row.origin}, not ${ORIGIN}`);
  }
  return faults;
}

export async function judgeNetplay(set, label) {
  await cap.waitTics(set.server.c, 70);
  const read = async (c) => {
    const planes = (await c.rpc("world.portals", { sector: YARD }))?.planes;
    const wall = (await c.rpc("world.portals", { line: WALL_LINE }))?.lineportal?.transferred;
    const rows = (await c.rpc("world.portals", {}))?.sector;
    return { floor: planes?.floor, ceiling: planes?.ceiling, wall, rows };
  };
  const server = await read(set.server.c);
  const faults = [];
  for (const m of [set.server, ...set.clients]) faults.push(...planeFaults(await read(m.c), server).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "every machine's yard opens onto the server's EE portal");
}

export const CONFIGS = [{ name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

export function buildNetEEPlanesWad() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", map(PLANE))) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", map(HORIZON))) },
  ]);
}

runScenarioIfMain(import.meta.url, () => ({ name: "neteeplanes", wad: buildNetEEPlanesWad(), maps: ["MAP01", "MAP02"], configs: CONFIGS, judgeNetplay }), compareNetplay);
