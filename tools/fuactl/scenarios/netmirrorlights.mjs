// [Kaori-Chani] Two GLDEFS-lit actors, one cycling two states and one settled in a lit state for
// good, with r_lights turned off and on again on each client: exit 0 when each actor holds exactly
// one drawn light before and after, where a level-2 hidden copy drew a second beside its mirror's
// and a settled mirror had none back until a state change that never comes.
//
// usage:  node scenarios/netmirrorlights.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const CYCLER = "ZxLitCycler", CYCLER_SPOT = [512, 512], LIGHT_NEAR = 16;
export const SETTLER = "ZxLitSettler", SETTLER_SPOT = [512, 768];
// [Kaori-Chani] Tics with r_lights 0, over which the cycler changes state about 6 times, and with
// it on again.
export const OFF_TICS = 20, ON_TICS = 10;

// [Kaori-Chani] The settler leaves its spawn state after 10 tics, so a mirror, which never runs
// PostBeginPlay, takes its light from the state change into the frame it then keeps.
export const DECORATE = [
  `actor ${CYCLER} 20393`, "{", "\tRadius 16", "\tHeight 32", "\t+NOGRAVITY", "\tStates", "\t{",
  "\tSpawn:", "\t\tBAL1 AB 3", "\t\tLoop", "\t}", "}",
  `actor ${SETTLER} 20394`, "{", "\tRadius 16", "\tHeight 32", "\t+NOGRAVITY", "\tStates", "\t{",
  "\tSpawn:", "\t\tBAL1 A 10", "\t\tBAL1 B -1", "\t\tStop", "\t}", "}", ""].join("\n");

export const GLDEFS = `pointlight ZXCYCLERLIGHT\n{\n  color 1.0 0.5 0.1\n  size 48\n}\n\n` +
  `object ${CYCLER}\n{\n  frame BAL1 { light ZXCYCLERLIGHT }\n}\n\n` +
  `object ${SETTLER}\n{\n  frame BAL1 { light ZXCYCLERLIGHT }\n}\n`;

export function buildMirrorLightsMap() {
  const m = new UdmfMap();
  const room = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 128 };
  m.room(0, 0, 1024, 1024, room, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128], [768, 128]]);
  m.thing({ x: CYCLER_SPOT[0], y: CYCLER_SPOT[1], angle: 0, type: 20393 });
  m.thing({ x: SETTLER_SPOT[0], y: SETTLER_SPOT[1], angle: 0, type: 20394 });
  return m;
}

export function buildMirrorLightsPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMirrorLightsMap())) },
    { name: "decorate.txt", data: DECORATE },
    { name: "gldefs.txt", data: GLDEFS },
  ]);
}

// [Kaori-Chani] How many drawn dynamic lights, not dormant, sit on a spot in one machine's rows.
export const lightsAt = (rows, spot) => (rows || []).filter((r) => r.c === "DynamicLight"
  && !r.dormant && Math.hypot(r.x - spot[0], r.y - spot[1]) <= LIGHT_NEAR).length;

// [Kaori-Chani] An actor's faults from its drawn lights before the toggle and after it.
export function judgeToggle(name, { before, after }) {
  const faults = [];
  if (before !== 1) faults.push(`the ${name} held ${before} drawn lights before the toggle, not 1`);
  if (after !== 1) faults.push(`the ${name} held ${after} drawn lights after it, not 1`);
  return faults;
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows,
    exec = (c, text) => cap.exec(c, text, { quietMs: 200 }) } = deps;
  const sc = set.server.c;
  await waitTics(sc, 35);
  // [Kaori-Chani] Every row, as a light has no net id and world.actors lists one only with all.
  const count = async (m) => {
    const all = await rows(m.c, { all: 1 });
    return { cycler: lightsAt(all, CYCLER_SPOT), settler: lightsAt(all, SETTLER_SPOT) };
  };
  const faults = [];
  for (const m of set.clients) {
    const before = await count(m);
    await exec(m.c, "r_lights 0");
    await waitTics(sc, OFF_TICS);
    await exec(m.c, "r_lights 1");
    await waitTics(sc, ON_TICS);
    const after = await count(m);
    for (const [name, key] of [[CYCLER, "cycler"], [SETTLER, "settler"]])
      faults.push(...judgeToggle(name, { before: before[key], after: after[key] })
        .map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, `each client drew one light on the ${CYCLER} and one on the `
    + `${SETTLER}, before r_lights 0 and after r_lights 1`);
}

// [Kaori-Chani] Legacy as the control, where a client holds the actors themselves, then levels 2
// and 3, where it holds mirrors, at level 2 beside the hidden legacy copies.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrorlights", wad: buildMirrorLightsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
