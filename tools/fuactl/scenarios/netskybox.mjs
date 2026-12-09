// [Kaori-Chani] Two maps' sky viewpoints against the server's: exit 0 when every machine's default
// skybox and sky sector's skyboxes are the server's and each lists one row for each viewpoint and
// the map light, where a level-3 client's mirror took an empty default in its BeginPlay at tid 0,
// SetDefaultSkybox by net id found no legacy copy, and no client ran the SkyPicker.
//
// usage:  node scenarios/netskybox.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const VIEWPOINT = "SkyViewpoint", LIGHT = "PointLight";
// [Kaori-Chani] A box room east of the starts, which face it, well inside fua_snap_cull_dist, and
// one past it, whose mirror must stay once it has entered.
export const NEAR_SPOT = [1408, 128], FAR_SPOT = [6128, 128], LIGHT_SPOT = [256, 256];
// [Kaori-Chani] The SkyPicker in the sky room, sector 0, the first room built.
export const PICKER_SPOT = [512, 256], SKY_SECTOR = 0;
// [Kaori-Chani] MAP01's viewpoints all carry a tid, so the server has no default, and its picker
// gives the sky sector the near one; MAP02's far one carries none and is the server's default, and
// its picker names no viewpoint, so the sky sector ignores the default.
export const MAPS = {
  MAP01: { viewpoints: [{ spot: NEAR_SPOT, tid: 5 }, { spot: FAR_SPOT, tid: 6 }], light: true,
    defaultTid: null, picker: 5 },
  MAP02: { viewpoints: [{ spot: NEAR_SPOT, tid: 7 }, { spot: FAR_SPOT, tid: 0 }], light: false,
    defaultTid: 0, picker: 0 },
};

export function buildSkyboxMap(name) {
  const plan = MAPS[name];
  const m = new UdmfMap();
  const wall = () => ({ side: { texturemiddle: "STARTAN2" } });
  const box = (x) => m.room(x, 0, x + 256, 256, { heightfloor: 0, heightceiling: 256,
    texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, wall);
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "F_SKY1", lightlevel: 192 }, wall);
  box(NEAR_SPOT[0] - 128);
  box(FAR_SPOT[0] - 128);
  m.thing({ x: 128, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 64], [128, 448], [192, 256]]);
  for (const v of plan.viewpoints)
    m.thing({ x: v.spot[0], y: v.spot[1], height: 64, angle: 0, type: THING.SkyViewpoint,
      ...(v.tid ? { id: v.tid } : {}) });
  if (plan.light)
    m.thing({ x: LIGHT_SPOT[0], y: LIGHT_SPOT[1], height: 64, angle: 0, type: THING.PointLight,
      arg0: 255, arg1: 255, arg2: 255, arg3: 64 });
  m.thing({ x: PICKER_SPOT[0], y: PICKER_SPOT[1], angle: 0, type: THING.SkyPicker,
    ...(plan.picker ? { arg0: plan.picker } : {}) });
  return m;
}

export const buildSkyboxPk3 = () => pk3(Object.keys(MAPS).map((name) =>
  ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, buildSkyboxMap(name))) })));

// [Kaori-Chani] How many rows of a class one machine lists at a spot, its own copy and any mirror.
export const rowsAt = (rows, cls, spot) => (rows || []).filter((r) => (r.c === cls)
  && (Math.abs(r.x - spot[0]) < 1) && (Math.abs(r.y - spot[1]) < 1)).length;

// [Kaori-Chani] A default skybox as the judge compares it: its class and tid, a mirror or not.
export const skyboxKey = (box) => (box && typeof box === "object")
  ? JSON.stringify({ class: box.class, tid: box.tid })
  : JSON.stringify(box === undefined ? "unread" : box);

// [Kaori-Chani] A sector's skyboxes as the judge compares them: each plane's key and both bits.
export const sectorKey = (sec) => (sec && typeof sec === "object")
  ? JSON.stringify({ ceiling: JSON.parse(skyboxKey(sec.ceiling)),
    floor: JSON.parse(skyboxKey(sec.floor)), noceiling: sec.noceiling, nofloor: sec.nofloor })
  : JSON.stringify("unread");

// [Kaori-Chani] One machine's faults on a map: a default or sky sector other than the server's, or
// other than one row for a viewpoint or the light.
export function skyboxFaults(name, { skybox, serverSkybox, sector, serverSector, rows }) {
  const plan = MAPS[name];
  const faults = [];
  if (skyboxKey(skybox) !== skyboxKey(serverSkybox))
    faults.push(`its default skybox is ${skyboxKey(skybox)}, not ${skyboxKey(serverSkybox)}`);
  if (sectorKey(sector) !== sectorKey(serverSector))
    faults.push(`its sector ${SKY_SECTOR} skyboxes are ${sectorKey(sector)}, not `
      + sectorKey(serverSector));
  for (const v of plan.viewpoints) {
    const n = rowsAt(rows, VIEWPOINT, v.spot);
    if (n !== 1) faults.push(`it lists ${n} ${VIEWPOINT} rows for tid ${v.tid}, not 1`);
  }
  if (plan.light) {
    const n = rowsAt(rows, LIGHT, LIGHT_SPOT);
    if (n !== 1) faults.push(`it lists ${n} ${LIGHT} rows, not 1`);
  }
  return faults;
}

// [Kaori-Chani] The server's own faults: the default the map gives it, by tid, or none, and the sky
// sector its picker set, both planes on the picked viewpoint or both bits.
export function serverFaults(name, skybox, sector) {
  const plan = MAPS[name];
  const faults = [];
  const want = plan.defaultTid;
  if (want === null) {
    if (skybox !== null) faults.push(`its default skybox is ${skyboxKey(skybox)}`);
  } else if (!(skybox && skybox.class === VIEWPOINT && skybox.tid === want)) {
    faults.push(`its default skybox is ${skyboxKey(skybox)}, not the ${VIEWPOINT} of tid ${want}`);
  }
  const picked = plan.picker ? JSON.parse(skyboxKey({ class: VIEWPOINT, tid: plan.picker })) : null;
  const wantSector = JSON.stringify({ ceiling: picked, floor: picked,
    noceiling: plan.picker ? 0 : 1, nofloor: plan.picker ? 0 : 1 });
  if (sectorKey(sector) !== wantSector)
    faults.push(`its sector ${SKY_SECTOR} skyboxes are ${sectorKey(sector)}, not ${wantSector}`);
  return faults;
}

export async function judgeNetplay(set, label, { map }) {
  const sc = set.server.c;
  const faults = [];
  // [Kaori-Chani] Read twice, the second time five seconds on, so a far mirror that left in
  // between, and took the default with it, shows.
  for (const [k, wait] of [[1, 70], [2, 175]]) {
    await cap.waitTics(sc, wait);
    const server = await sc.rpc("world.skybox", { sector: SKY_SECTOR });
    const serverSkybox = server?.default, serverSector = server?.sector;
    faults.push(...serverFaults(map, serverSkybox, serverSector)
      .map((f) => `read ${k} ${who(set.server)}: ${f}`));
    for (const m of [set.server, ...set.clients]) {
      const reply = await m.c.rpc("world.skybox", { sector: SKY_SECTOR });
      const rows = await actorRows(m.c, { all: true, mirrors: true });
      faults.push(...skyboxFaults(map, { skybox: reply?.default, serverSkybox,
        sector: reply?.sector, serverSector, rows }).map((f) => `read ${k} ${who(m)}: ${f}`));
    }
  }
  return result(label, faults,
    "every machine holds the server's default skybox and sky sector, and one row each");
}

// [Kaori-Chani] Legacy as the control, where each client's own copies stand, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netskybox", wad: buildSkyboxPk3(),
  maps: Object.keys(MAPS), configs: CONFIGS, judgeNetplay }), compareNetplay);
