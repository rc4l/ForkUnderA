// [MGOOOOOO] A crowd that changes its size twice, 320 things grown to 2.0 and a second later shrunk to 0.5, is drawn at its last size on every client, one that joins afterwards included; exit 0 when
// no client draws a single one at another size.
//
// usage:  node scenarios/netmanylooks.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows, addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

const ED = 14101, TID = 77, GROW = 1, SHRINK = 2, ACROSS = 20, DOWN = 16, CROWD = ACROSS * DOWN, SMALL = 0.5;
const num = (v) => [PCD.PUSHNUMBER, v];

export const DECORATE = `ACTOR ZxGrower ${ED}
{
  Radius 8
  Height 16
  States
  {
  Spawn:
    BAR1 A -1
    Stop
  Grow:
    BAR1 A 1 A_SetScale(2.0)
    BAR1 A -1
    Stop
  Shrink:
    BAR1 B 1 A_SetScale(${SMALL.toFixed(1)})
    BAR1 B -1
    Stop
  }
}
`;

export function buildCrowdPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1536, 1152, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 512, angle: 0, type: 1 });
  addPlayerStarts(m, [[64, 384], [64, 640]]);
  for (let i = 0; i < CROWD; i++) m.thing({ x: 192 + 64 * (i % ACROSS), y: 64 + 64 * Math.floor(i / ACROSS), angle: 0, type: ED, id: TID });
  const names = ["Grow", "Shrink"], scripts = names.map((_, i) => ({ number: [GROW, SHRINK][i], type: SCRIPT.CLOSED, code: [...num(TID), ...num(i), ...num(1), PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE] }));
  return pk3([{ name: "DECORATE", data: DECORATE }, { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, names) })) }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [];
  // [MGOOOOOO] The body drawn for each, its mirror where one stands.
  const crowd = async (c) => {
    const by = new Map();
    for (const r of (await actorRows(c, { all: true, mirrors: true })).filter((a) => a.c === "ZxGrower")) if (r.mirror || !by.has(r.netid)) by.set(r.netid, r);
    return [...by.values()];
  };
  const atSize = (rows, size) => rows.filter((r) => Math.abs(Number(r.sx) - size) < 0.02).length;
  await cap.waitTics(sc, 35);
  await cap.exec(sc, `puke ${GROW}`, { quietMs: 30 });
  await cap.waitTics(sc, 35);
  const grown = await Promise.all(set.clients.map(async ({ c }) => atSize(await crowd(c), 2)));
  await cap.exec(sc, `puke ${SHRINK}`, { quietMs: 30 });
  await cap.waitTics(sc, 105);
  const server = atSize(await crowd(sc), SMALL);
  await Promise.all(set.clients.map(async (m, i) => {
    const rows = await crowd(m.c), small = atSize(rows, SMALL);
    lines[i] = `${server === CROWD && rows.length === CROWD && grown[i] === CROWD && small === CROWD ? "PASS" : "FAIL"} ${label} a crowd's last size: ${who(m)} draws ${small} of ${CROWD} at ${SMALL} and ${atSize(rows, 2)} still at 2.0 (it drew ${grown[i]} grown; the server has ${server} at ${SMALL})`;
  }));
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmanylooks", wad: buildCrowdPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
