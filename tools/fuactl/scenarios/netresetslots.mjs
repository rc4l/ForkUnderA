// [Kaori-Chani] A survival map reset with two untouched actors a client holds as mirrors, each with
// an ACS handle on the client and a material uniform from the server: exit 0 when, after the reset,
// the client's handle to the first is its own, not the second's, and each client lists both actors'
// uniforms as the server does, where a mirror kept the handle and material slots the reset let go.
//
// usage:  node scenarios/netresetslots.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { FN, isRef } from "./acshandles.mjs";
import { parseShaderStates } from "./netshaders.mjs";

// [Kaori-Chani] The string table: the uniform, then each step's handle and tid cvar, so a step's
// number is its handle cvar's index and that plus 3 its tid cvar's.
export const STRINGS = ["tint", "zx_h1", "zx_h2", "zx_h3", "zx_t1", "zx_t2", "zx_t3"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const A_TID = 11, B_TID = 12, GLOW = 20395;
const GET_NET_ID = 215, SET_ACTIVATOR_BY_NET_ID = 216, SET_ACTOR_UNIFORM_3F = 24009;
const ACTIVATOR_TID = 248, UNIT = 65536;
export const OPEN_SCRIPT = 1, BEFORE_SCRIPT = 3, AFTER_SCRIPT = 4, CLIENT_SCRIPT = 10;

export const DECORATE = `Actor ZxSlotGlow ${GLOW}\n{\n  +NOGRAVITY\n  fua_Material "zxslot"\n` +
  "  States\n  {\n  Spawn:\n    BON1 A -1\n    Stop\n  }\n}\n";
export const GLDEFS = 'fua_Material "zxslot" { Shader "shaders/acs/slot.fp" ' +
  "fua_Uniform vec3 tint = 1.0 0.0 0.0 }\n";
const SHADER = "vec4 ProcessTexel()\n{\n\treturn vec4(tint, getTexel(vTexCoord.st).a);\n}\n";

const fn = (name, ...args) => callFunc(FN[name], args);
const tint = (tid, rgb) => [...callFunc(SET_ACTOR_UNIFORM_3F, [tid, S.tint, ...rgb]), PCD.DROP];
const userCvar = (cvar, words) => [...callFunc(ACSF.ConsolePlayerNumber, []), ...cvar, ...words,
  PCD.CALLFUNC, 3, ACSF.SetUserCVar, PCD.DROP];
// [Kaori-Chani] Runs the clientside script on every client with an actor's net id and a step.
const send = (tid, step) => [PCD.PUSHNUMBER, CLIENT_SCRIPT, PCD.PUSHNUMBER, 0,
  ...callFunc(GET_NET_ID, [tid, 0]), PCD.PUSHNUMBER, step,
  PCD.LSPEC1 + 3, SPECIAL.ACS_ExecuteAlways];

// [Kaori-Chani] Clientside, its arguments a net id and a step: that actor's handle from the
// client's own table, and the tid the handle then names as the activator, kept in its cvars.
export function clientScript() {
  return [PCD.PUSHSCRIPTVAR, 0, PCD.CALLFUNC, 1, SET_ACTIVATOR_BY_NET_ID, PCD.DROP,
    ...fn("GetActorHandle", 0), PCD.ASSIGNSCRIPTVAR, 2,
    ...userCvar([PCD.PUSHSCRIPTVAR, 1], [PCD.PUSHSCRIPTVAR, 2]),
    ...fn("SetActivatorHandle", [PCD.PUSHSCRIPTVAR, 2]), PCD.DROP,
    ...userCvar([PCD.PUSHSCRIPTVAR, 1, PCD.PUSHNUMBER, 3, PCD.ADD], [ACTIVATOR_TID]),
    PCD.TERMINATE];
}

// [Kaori-Chani] The server's: the first actor green at every start, the reset's included, so its
// props are the same after; the handle to it before the reset; then the second blue and the
// handles to the second and the first again.
export const SCRIPTS = [
  { number: OPEN_SCRIPT, type: SCRIPT.OPEN, code: [...tint(A_TID, [0, UNIT, 0]), PCD.TERMINATE] },
  { number: BEFORE_SCRIPT, type: SCRIPT.CLOSED, code: [...send(A_TID, 1), PCD.TERMINATE] },
  { number: AFTER_SCRIPT, type: SCRIPT.CLOSED, code: [...tint(B_TID, [0, 0, UNIT]),
    ...send(B_TID, 2), PCD.DELAYDIRECT, 2, ...send(A_TID, 3), PCD.TERMINATE] },
  { number: CLIENT_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 2,
    code: clientScript() },
];

export function buildResetSlotsMap() {
  const m = new UdmfMap();
  const room = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 };
  m.room(0, 0, 1024, 512, room, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[256, 64], [384, 64], [512, 64]]);
  m.thing({ x: 384, y: 384, angle: 0, type: GLOW, id: A_TID });
  m.thing({ x: 640, y: 384, angle: 0, type: GLOW, id: B_TID });
  return m;
}

export function buildResetSlotsPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS, { enhanced: true });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildResetSlotsMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "gldefs.txt", data: GLDEFS },
    { name: "shaders/acs/slot.fp", data: SHADER },
    { name: "cvarinfo.txt", data: STRINGS.slice(1).map((c) => `user int ${c} = 0;\n`).join("") },
  ]);
}

// [Kaori-Chani] A client's handle faults: the setup's two steps, then the first actor's handle
// after the reset, which must name it and not be the second's.
export function handleFaults({ t1, h2, t2, h3, t3 }) {
  const faults = [];
  if (t1 !== A_TID) faults.push(`before the reset its handle to tid ${A_TID} named tid ${t1}`);
  if (!isRef(h2) || t2 !== B_TID) faults.push(`its handle ${h2} to tid ${B_TID} named tid ${t2}`);
  if (h3 === h2)
    faults.push(`after the reset its handle to tid ${A_TID} was ${h3}, tid ${B_TID}'s`);
  else if (!isRef(h3) || t3 !== A_TID)
    faults.push(`after the reset its handle ${h3} to tid ${A_TID} named tid ${t3}`);
  return faults;
}

// [Kaori-Chani] A client's material faults: each actor's tint as the server lists it.
export function tintFaults(client, server) {
  const faults = [];
  for (const tid of [A_TID, B_TID]) {
    const want = server[`tid${tid}`]?.uniforms?.tint, got = client[`tid${tid}`]?.uniforms?.tint;
    if (!want) faults.push(`the server lists no tint for tid ${tid}`);
    else if (!got || want.some((v, i) => Math.abs(v - got[i]) > 0.01))
      faults.push(`tid ${tid}'s tint is ${got ? got.join(",") : "unlisted"}, `
        + `not the server's ${want.join(",")}`);
  }
  return faults;
}

const cvarOf = async (c, name) => Number(/is "(-?\d+)"/.exec(String(await cap.exec(c, name)))?.[1]);
const tints = async (c) =>
  parseShaderStates(await cap.exec(c, "fua_actormaterials", { quietMs: 300 })).shaders;

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, 35);
  await cap.exec(sc, `puke ${BEFORE_SCRIPT}`);
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "resetmap");
  await cap.waitTics(sc, 70);
  await cap.exec(sc, `puke ${AFTER_SCRIPT}`);
  await cap.waitTics(sc, 35);
  const server = await tints(sc);
  const faults = [];
  for (const m of set.clients) {
    const read = {};
    for (const k of ["t1", "h2", "t2", "h3", "t3"]) read[k] = await cvarOf(m.c, `zx_${k}`);
    const own = [...handleFaults(read), ...tintFaults(await tints(m.c), server)];
    faults.push(...own.map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, `after the reset each client's handle to tid ${A_TID} was its own `
    + "and both actors' tints matched the server's");
}

// [Kaori-Chani] Survival with ACS globals reset at a map reset, which resets the handle table; at
// level 2 a handle names the hidden legacy copy, so only the materials are tested there.
const SURVIVAL = { survival: 1, sv_survivalcountdowntime: 600,
  compat_resetglobalvarsonmapreset: 1 };
export const CONFIGS = [
  { name: "snap", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, ...SURVIVAL } },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, ...SURVIVAL, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netresetslots", wad: buildResetSlotsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
