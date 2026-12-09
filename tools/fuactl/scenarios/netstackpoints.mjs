// [Kaori-Chani] A stacked sector's two stack points: exit 0 when every machine lists one row for
// each, where from step 2a a level-3 client's mirror stood beside the copy it spawned itself.
//
// usage:  node scenarios/netstackpoints.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const STACK_POINTS = ["LowerStackLookOnly", "UpperStackLookOnly"];
// [Kaori-Chani] The upper room close enough that both points lie well inside fua_snap_cull_dist.
export const STACK_DX = 1024;

export function buildStackMap() {
  const m = new UdmfMap();
  m.stackedRooms({ dx: STACK_DX });
  m.thing({ x: 256, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 128], [128, 384], [384, 384]]);
  return m;
}

export const buildStackPk3 = () =>
  pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildStackMap())) }]);

// [Kaori-Chani] One machine's faults: other than one row, its own copy or a mirror, for a point.
export const stackFaults = (rows) => STACK_POINTS
  .map((cls) => [cls, (rows || []).filter((r) => r.c === cls).length])
  .filter(([, n]) => n !== 1).map(([cls, n]) => `it lists ${n} ${cls} rows, not 1`);

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const faults = [];
  await cap.waitTics(sc, 70);
  for (const m of [set.server, ...set.clients]) {
    const rows = await actorRows(m.c, { all: true, mirrors: true });
    faults.push(...stackFaults(rows).map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, "every machine lists one row for each stack point");
}

// [Kaori-Chani] Legacy as the control, where stock's full update skips the points, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netstackpoints", wad: buildStackPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
