// [Kaori-Chani] A map whose one SkyViewpoint carries a tid, over a room with a sky ceiling: exit 0
// when no machine has a default skybox and each holds one SkyViewpoint, where a client's mirror of
// the server's viewpoint stood beside its own copy and its BeginPlay, at tid 0, took the default.
//
// usage:  node scenarios/netskybox.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const VIEWPOINT = "SkyViewpoint", VIEWPOINT_TID = 5;
// [Kaori-Chani] The box room east of the starts, which face it, well inside the snapshot's cull.
export const VIEWPOINT_SPOT = [1408, 128];

export function buildSkyboxMap() {
  const m = new UdmfMap();
  const wall = () => ({ side: { texturemiddle: "STARTAN2" } });
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "F_SKY1", lightlevel: 192 }, wall);
  m.room(1280, 0, 1536, 256, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, wall);
  m.thing({ x: 128, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 64], [128, 448], [192, 256]]);
  m.thing({ x: VIEWPOINT_SPOT[0], y: VIEWPOINT_SPOT[1], height: 64, angle: 0,
    type: THING.SkyViewpoint, id: VIEWPOINT_TID });
  return m;
}

export const buildSkyboxPk3 = () =>
  pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildSkyboxMap())) }]);

// [Kaori-Chani] How many SkyViewpoint rows one machine lists, its own copy and any mirror.
export const viewpointsIn = (rows) => (rows || []).filter((r) => r.c === VIEWPOINT).length;

// [Kaori-Chani] One machine's faults: a default skybox where the tidded map has none, and other
// than one SkyViewpoint.
export function skyboxFaults({ skybox, viewpoints }) {
  const faults = [];
  if (skybox !== null) faults.push(`its default skybox is ${JSON.stringify(skybox)}, not none`);
  if (viewpoints !== 1) faults.push(`it lists ${viewpoints} ${VIEWPOINT} rows, not 1`);
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, 35);
  const faults = [];
  for (const m of [set.server, ...set.clients]) {
    const skybox = (await m.c.rpc("world.skybox"))?.default;
    const viewpoints = viewpointsIn(await actorRows(m.c, { all: true, mirrors: true }));
    faults.push(...skyboxFaults({ skybox: skybox === undefined ? "unread" : skybox, viewpoints })
      .map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, `no machine has a default skybox and each lists one ${VIEWPOINT}`);
}

// [Kaori-Chani] Legacy as the control, where no client mirrors anything, then levels 2 and 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netskybox", wad: buildSkyboxPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
