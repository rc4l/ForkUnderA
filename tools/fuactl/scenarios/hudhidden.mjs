// [Doruk-Aksoy] fua_SetHudHidden (features/hud-hidden) in a co-op netgame: exit 0 when a client's clientside script hides the co-op info and then the name of the player
// it faces on its own screen alone, both come back when it shows them, each call returns the parts hidden before, and a map change shows them again, read from each client's 2D draws.
//
// usage:  node scenarios/hudhidden.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { arriveOn, joinGame } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { scaled } from "../src/timeouts.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";

export const SET_HUD_HIDDEN = 24080;
export const PART = { coopinfo: 1, targetname: 2 };
export const HIDE_SCRIPT = 1;
export const PREV = "zx_hud_prev";

// [Doruk-Aksoy] Closed and clientside, its argument the parts: hides them and keeps what was hidden before in the client's own user cvar.
export function hideScript() {
  return [...callFunc(ACSF.ConsolePlayerNumber, []), PCD.PUSHNUMBER, 0, PCD.PUSHSCRIPTVAR, 0, PCD.CALLFUNC, 1, SET_HUD_HIDDEN,
    PCD.CALLFUNC, 3, ACSF.SetUserCVar, PCD.DROP, PCD.TERMINATE];
}

// [Doruk-Aksoy] One room on two maps, the first player facing the second's back, so its crosshair names the second player.
export function buildHudHiddenPk3() {
  const map = (name) => {
    const m = new UdmfMap();
    m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
    for (const [type, y] of [[1, 64], [2, 320]]) m.thing({ x: 512, y, angle: 90, type });
    const scripts = [{ code: hideScript(), number: HIDE_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.NET | SCRIPTF.CLIENTSIDE, args: 1 }];
    return { name: `maps/${name}.wad`, data: wad(mapLumps(name, m, { behavior: acsScripts(scripts, [PREV], { enhanced: true }) })) };
  };
  return pk3([map("MAP01"), map("MAP02"), { name: "cvarinfo.txt", data: `user int ${PREV} = -1;\n` }]);
}

// [Doruk-Aksoy] The number of 2D draws in fua_2d_list's frame, or null.
export function totalDraws(text) {
  const m = /(\d+) 2D draws/.exec(String(text ?? ""));
  return m ? Number(m[1]) : null;
}

// [Doruk-Aksoy] What is wrong with the readings: each `total` is the viewer's draws (and `other` the other client's) after a call, `prev` what that call returned.
export function judgeHidden(r) {
  const faults = [];
  const want = (ok, fault) => { if (!ok) faults.push(fault); };
  if ([r.base, r.otherBase, r.coop, r.otherCoop, r.both, r.shown, r.mapShown, r.mapBoth].some((v) => v === null)) return ["a client's frame listed no 2D draws"];
  want(r.coop < r.base, `hiding the co-op info left ${r.coop} draws of ${r.base}`);
  want(r.otherCoop === r.otherBase, `the other client's draws went from ${r.otherBase} to ${r.otherCoop}, where only the caller's HUD should change`);
  want(r.both < r.coop, `hiding the target's name too left ${r.both} draws of ${r.coop}`);
  want(r.shown === r.base, `showing both again drew ${r.shown}, not ${r.base}`);
  want(r.mapBoth < r.mapShown, `after the map change the co-op info and the name were not shown (${r.mapShown} draws, ${r.mapBoth} hidden)`);
  const prev = [["the first call", r.prev[0], 0], ["hiding both", r.prev[1], PART.coopinfo], ["showing both", r.prev[2], PART.coopinfo | PART.targetname], ["the call after the map change", r.prev[3], 0]];
  for (const [what, got, expected] of prev) want(got === expected, `${what} returned ${got}, not ${expected}`);
  return faults;
}

const drawsOf = async (c, run) => totalDraws(await run(c, "fua_2d_list"));
const prevOf = async (c, run) => Number(/is "(-?\d+)"/.exec(String(await run(c, PREV)))?.[1]);

// [Doruk-Aksoy] Every client back on `map` and playing after the server sent it there.
async function changeMap(set, map) {
  await cap.exec(set.server.c, `map ${map}`, cap.SLOW_COMMAND);
  await Promise.all(set.clients.map((c) => arriveOn(c.c, map, scaled(60000))));
  for (const c of set.clients) await joinGame(c, set.server.c);
  await cap.waitInLevel(set.server.c, scaled(30000));
}

export async function judgeNetplay(set, label, _ctx, deps = {}) {
  const { run = cap.exec, wait = cap.waitTics, mapChange = changeMap } = deps;
  const sc = set.server.c;
  const [viewer, other] = set.clients.map((c) => c.c);
  const hide = async (parts) => { await run(viewer, `puke ${HIDE_SCRIPT} ${parts}`); await wait(sc, 10); return prevOf(viewer, run); };
  await wait(sc, 35);
  const r = { prev: [] };
  r.base = await drawsOf(viewer, run);
  r.otherBase = await drawsOf(other, run);
  r.prev.push(await hide(PART.coopinfo));
  r.coop = await drawsOf(viewer, run);
  r.otherCoop = await drawsOf(other, run);
  r.prev.push(await hide(PART.coopinfo | PART.targetname));
  r.both = await drawsOf(viewer, run);
  r.prev.push(await hide(0));
  r.shown = await drawsOf(viewer, run);
  // [Doruk-Aksoy] Hidden going into the map change, which must show both again.
  await hide(PART.coopinfo | PART.targetname);
  await mapChange(set, "MAP02");
  await wait(sc, 35);
  r.mapShown = await drawsOf(viewer, run);
  r.prev.push(await hide(PART.coopinfo | PART.targetname));
  r.mapBoth = await drawsOf(viewer, run);
  await hide(0);
  return result(label, judgeHidden(r), "the co-op info and the target's name hide on the caller's screen alone, come back when shown and after a map change, and each call returns what was hidden");
}

// [Doruk-Aksoy] No notify lines, which a join or the list's own output would add between two readings.
export const CONFIGS = onSnapshots([{ name: "lan", players: 2, observers: 0, clientCvars: { con_notifytime: 0 } }]);

runScenarioIfMain(import.meta.url, () => ({ name: "hudhidden", wad: buildHudHiddenPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
