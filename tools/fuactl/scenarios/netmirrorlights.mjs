// [Kaori-Chani] A GLDEFS-lit actor cycling two states, turned off and on with r_lights on each
// client: exit 0 when no client crashes and each drops the light with r_lights 0 and holds it
// again with r_lights 1, where a mirror kept the lights r_lights 0 freed and its next state change
// read one.
//
// usage:  node scenarios/netmirrorlights.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const CYCLER = "ZxLitCycler", CYCLER_SPOT = [512, 512], LIGHT_NEAR = 16;
// [Kaori-Chani] Tics with r_lights 0, over which the cycler changes state about 6 times, and with
// it on again.
export const OFF_TICS = 20, ON_TICS = 10;

export const DECORATE = [
  `actor ${CYCLER} 20393`, "{", "\tRadius 16", "\tHeight 32", "\t+NOGRAVITY", "\tStates", "\t{",
  "\tSpawn:", "\t\tBAL1 AB 3", "\t\tLoop", "\t}", "}", ""].join("\n");

export const GLDEFS = `pointlight ZXCYCLERLIGHT\n{\n  color 1.0 0.5 0.1\n  size 48\n}\n\n` +
  `object ${CYCLER}\n{\n  frame BAL1 { light ZXCYCLERLIGHT }\n}\n`;

export function buildMirrorLightsMap() {
  const m = new UdmfMap();
  const room = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 128 };
  m.room(0, 0, 1024, 1024, room, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128], [768, 128]]);
  m.thing({ x: CYCLER_SPOT[0], y: CYCLER_SPOT[1], angle: 0, type: 20393 });
  return m;
}

export function buildMirrorLightsPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMirrorLightsMap())) },
    { name: "decorate.txt", data: DECORATE },
    { name: "gldefs.txt", data: GLDEFS },
  ]);
}

// [Kaori-Chani] How many dynamic lights sit on the cycler's spot in one machine's rows.
export const lightsAt = (rows) => (rows || []).filter((r) => r.c === "DynamicLight"
  && Math.hypot(r.x - CYCLER_SPOT[0], r.y - CYCLER_SPOT[1]) <= LIGHT_NEAR).length;

// [Kaori-Chani] A client's faults from its light counts before the toggle, with r_lights 0, and
// with it on again.
export function judgeToggle({ before, off, on }) {
  if (before === 0) return [`the ${CYCLER} held no light before the toggle, so nothing was tested`];
  const faults = [];
  if (off > 0) faults.push(`r_lights 0 left ${off} light${off > 1 ? "s" : ""} on the ${CYCLER}`);
  if (on === 0) faults.push(`r_lights 1 gave the ${CYCLER} no light back`);
  return faults;
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows,
    exec = (c, text) => cap.exec(c, text, { quietMs: 200 }) } = deps;
  const sc = set.server.c;
  await waitTics(sc, 35);
  const count = async (m) => lightsAt(await rows(m.c, { mirrors: 1 }));
  const faults = [];
  for (const m of set.clients) {
    const before = await count(m);
    await exec(m.c, "r_lights 0");
    await waitTics(sc, OFF_TICS);
    const off = await count(m);
    await exec(m.c, "r_lights 1");
    await waitTics(sc, ON_TICS);
    const on = await count(m);
    faults.push(...judgeToggle({ before, off, on }).map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults,
    `each client dropped the ${CYCLER}'s light with r_lights 0 and held it again with r_lights 1`);
}

// [Kaori-Chani] Legacy as the control, where a client holds the cycler itself, then levels 2 and
// 3, where it holds a mirror.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrorlights", wad: buildMirrorLightsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
