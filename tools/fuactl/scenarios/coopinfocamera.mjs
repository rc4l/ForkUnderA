// [Doruk-Aksoy] The co-op info under a scripted camera (features/coop-info) in a co-op netgame: exit 0 when a client whose view goes through a map spot or a dormant monster lists its teammate alone, as with no camera,
// spying on the teammate still lists the client, and sv_nocoopinfo and fua_SetHudHidden still hide it under the camera, read from the client's 2D draws with cl_drawcoopinfo on and off.
//
// usage:  node scenarios/coopinfocamera.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";
import { hideScript, totalDraws, PART, PREV } from "./hudhidden.mjs";

export const SPOT_TID = 10, MONSTER_TID = 11;
export const SCRIPTS = { spot: 1, monster: 2, off: 3, hide: 4 };

// [Doruk-Aksoy] One room: the two players, a map spot and a dormant zombieman to look through, each a clientside script's camera.
export function buildCoopInfoCameraPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 384], [2, 640]]) m.thing({ x, y: 128, angle: 90, type });
  m.thing({ x: 512, y: 448, angle: 270, type: THING.MapSpot, id: SPOT_TID });
  m.thing({ x: 128, y: 448, angle: 0, type: THING.Zombieman, id: MONSTER_TID, dormant: true });
  const camera = (number, tid) => ({ code: [...callSpecial(SPECIAL.ChangeCamera, [tid, 0, 0]), PCD.TERMINATE], number, type: SCRIPT.CLOSED, flags: SCRIPTF.NET | SCRIPTF.CLIENTSIDE });
  const scripts = [camera(SCRIPTS.spot, SPOT_TID), camera(SCRIPTS.monster, MONSTER_TID), camera(SCRIPTS.off, 0),
    { code: hideScript(), number: SCRIPTS.hide, type: SCRIPT.CLOSED, flags: SCRIPTF.NET | SCRIPTF.CLIENTSIDE, args: 1 }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, [PREV], { enhanced: true }) })) },
    { name: "cvarinfo.txt", data: `user int ${PREV} = -1;\n` }]);
}

// [Doruk-Aksoy] What is wrong with the readings, each the co-op info's own draws (cl_drawcoopinfo on less off) on the viewer.
export function judgeCoopCamera(r) {
  const faults = [];
  const want = (ok, fault) => { if (!ok) faults.push(fault); };
  if (Object.values(r).some((v) => v === null || Number.isNaN(v))) return ["a client's frame listed no 2D draws"];
  want(r.base > 0, `with no camera the co-op info drew nothing (${r.base})`);
  want(r.spot === r.base, `under a map-spot camera the co-op info drew ${r.spot}, not the teammate's ${r.base}`);
  want(r.monster === r.base, `under a monster camera the co-op info drew ${r.monster}, not the teammate's ${r.base} (the client's own entry is listed when it is more)`);
  want(r.back === r.base, `back on the player the co-op info drew ${r.back}, not ${r.base}`);
  want(r.spy > 0, `spying on the teammate the co-op info drew nothing, where it lists the client`);
  want(r.noCoop === 0, `sv_nocoopinfo left ${r.noCoop} co-op info draws under the camera`);
  want(r.scriptHidden === 0, `fua_SetHudHidden left ${r.scriptHidden} co-op info draws under the camera`);
  return faults;
}

export async function judgeNetplay(set, label, _ctx, deps = {}) {
  const { run = cap.exec, wait = cap.waitTics } = deps;
  const sc = set.server.c;
  const viewer = set.clients[0].c;
  const draws = async () => { await wait(sc, 6); return totalDraws(await run(viewer, "fua_2d_list")); };
  const coopDraws = async () => {
    await run(viewer, "cl_drawcoopinfo 1");
    const on = await draws();
    await run(viewer, "cl_drawcoopinfo 0");
    const off = await draws();
    await run(viewer, "cl_drawcoopinfo 1");
    return on === null || off === null ? null : on - off;
  };
  const puke = (script, ...args) => run(viewer, `puke ${script} ${args.join(" ")}`.trim());
  await wait(sc, 35);
  const r = {};
  r.base = await coopDraws();
  await puke(SCRIPTS.spot);
  r.spot = await coopDraws();
  await puke(SCRIPTS.hide, PART.coopinfo);
  r.scriptHidden = await coopDraws();
  await puke(SCRIPTS.hide, 0);
  await run(sc, "sv_nocoopinfo 1");
  r.noCoop = await coopDraws();
  await run(sc, "sv_nocoopinfo 0");
  await puke(SCRIPTS.monster);
  r.monster = await coopDraws();
  await puke(SCRIPTS.off);
  r.back = await coopDraws();
  await run(viewer, "spynext");
  r.spy = await coopDraws();
  await run(viewer, "spycancel");
  return result(label, judgeCoopCamera(r), "the co-op info lists the teammate alone under a map-spot and a monster camera, spying is unchanged, and sv_nocoopinfo and fua_SetHudHidden still hide it");
}

// [Doruk-Aksoy] No notify lines, which a join or the list's own output would add between two readings.
export const CONFIGS = onSnapshots([{ name: "lan", players: 2, observers: 0, clientCvars: { con_notifytime: 0 } }]);

runScenarioIfMain(import.meta.url, () => ({ name: "coopinfocamera", wad: buildCoopInfoCameraPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
