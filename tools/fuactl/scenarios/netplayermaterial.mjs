// [Doruk-Aksoy] A client's CLIENTSIDE fua_SetActorMaterial and uniform on another player, on the snapshot netcode: exit 0 when that client draws the other player's mirror under the material and its own values, and as before once the script gives "none".
//
// usage:  node scenarios/netplayermaterial.mjs [port]
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, pk3, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF, callFunc } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay, boxWithin } from "../src/template.mjs";
import { decodePNG, boxDiff, boxStats } from "../src/pngcore.mjs";
import { captureVulkan } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";
import { onSnapshots } from "../src/netacs.mjs";
import { SHADERS } from "./hwactormaterials.mjs";

const GLDEFS = `fua_Material "zxglow" { Shader "shaders/glow.fp" fua_Uniform vec3 tint = 1.0 0.0 0.0 fua_Uniform int swap = 0 }
fua_Material "zxred" { Shader "shaders/red.fp" }
`;

// [Doruk-Aksoy] Every player's tid, given by the server as each enters, so a client's script reaches the other's hidden pawn.
export const PLAYER_TID = 100;
const F = { material: 24006, uniform3f: 24009 };
export const STRINGS = ["zxred", "zxglow", "tint", "none"];
const s = (name) => STRINGS.indexOf(name);
const drop = (words) => [...words, PCD.DROP];
const material = (name) => drop(callFunc(F.material, [PLAYER_TID, s(name)]));

// [Doruk-Aksoy] The ENTER script, then the CLIENTSIDE ones a client pukes: red, the glow material tinted green by a uniform, and none.
export const SCRIPTS = [
  { type: SCRIPT.ENTER, number: 1, code: [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, PLAYER_TID, PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID, PCD.TERMINATE] },
  { type: SCRIPT.CLOSED, number: 2, flags: SCRIPTF.NET | SCRIPTF.CLIENTSIDE, code: [...material("zxred"), PCD.TERMINATE] },
  { type: SCRIPT.CLOSED, number: 3, flags: SCRIPTF.NET | SCRIPTF.CLIENTSIDE,
    code: [...material("zxglow"), ...drop(callFunc(F.uniform3f, [PLAYER_TID, s("tint"), 0, 65536, 0])), PCD.TERMINATE] },
  { type: SCRIPT.CLOSED, number: 4, flags: SCRIPTF.NET | SCRIPTF.CLIENTSIDE, code: [...material("none"), PCD.TERMINATE] },
];

// [Doruk-Aksoy] A fully lit room, the two players' starts facing each other, so each sees the other ahead.
export function buildNetPlayerMaterialPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 },
    () => ({ side: { texturemiddle: "BROWN1" } }));
  m.thing({ x: 256, y: 96, angle: 90, type: 1 });
  m.thing({ x: 256, y: 352, angle: 270, type: 2 });
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "gldefs.txt", data: GLDEFS },
    { name: "shaders/glow.fp", data: SHADERS.glow },
    { name: "shaders/red.fp", data: SHADERS.red },
  ]);
}

// [Doruk-Aksoy] Each step the client pukes (none for the first), as the judge runs them.
export const NET_STEPS = [{ name: "plain", puke: null }, { name: "red", puke: 2 }, { name: "green", puke: 3 }, { name: "none", puke: 4 }];

// [Doruk-Aksoy] The other player's middle in the client's view.
export const BODY_BOX = [0.485, 0.5, 0.515, 0.6];

// [Doruk-Aksoy] How far a channel must stand over the other two for the body to read as that colour.
export const LEAD = 80;
const leads = (st, c) => ["r", "g", "b"].every((o) => o === c || st[c] - st[o] >= LEAD);

// [Doruk-Aksoy] The checks over the client's pictures: plain is no colour of the materials, red and green are, and none is plain again.
export function judgePlayerMaterial(label, frames, box = BODY_BOX) {
  const lines = [];
  let failed = 0;
  const note = (ok, text) => { if (!ok) failed++; lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${text}`); };
  for (const step of NET_STEPS) if (!frames[step.name]) note(false, `${step.name}: no capture`);
  if (failed) return { lines, failed };
  const st = Object.fromEntries(NET_STEPS.map((step) => [step.name, boxStats(frames[step.name], box)]));
  const rgb = (x) => `${x.r.toFixed(0)},${x.g.toFixed(0)},${x.b.toFixed(0)}`;
  note(!leads(st.plain, "r") && !leads(st.plain, "g"), `plain body ${rgb(st.plain)} is neither material's colour`);
  note(leads(st.red, "r"), `red: body ${rgb(st.red)} under the client's material`);
  note(leads(st.green, "g"), `green: body ${rgb(st.green)} under the client's material and its uniform`);
  const d = boxDiff(frames.plain, frames.none, box);
  note(boxWithin(d, { ceiling: 3 }), `none: body as plain, mean|d| ${d.toFixed(2)} ceiling 3`);
  return { lines, failed };
}

async function judgeNetplay(set, label) {
  const [a] = set.clients.filter((c) => c.role === "player");
  await cap.exec(a.c, "crosshair 0; r_drawplayersprites 0; show_messages 0", { quietMs: 200 });
  await cap.waitTics(set.server.c, 70);
  const dir = path.join(os.tmpdir(), `netplayermaterial-${label.replace(/\W+/g, "-")}`);
  const frames = {};
  for (const step of NET_STEPS) {
    if (step.puke !== null) await cap.exec(a.c, `puke ${step.puke}`);
    await cap.waitTics(set.server.c, 35);
    const file = await captureVulkan(a.c, `${dir}-${step.name}.png`);
    frames[step.name] = file ? decodePNG(file) : null;
  }
  return judgePlayerMaterial(label, frames);
}

// [Doruk-Aksoy] Two players, on the snapshot netcode at its default level and with the legacy commands off (level 3) at 100 ms.
export const CONFIGS = onSnapshots([
  { name: "lan", players: 2 },
  { name: "nolegacy3-ping100", players: 2, lag: "100", serverCvars: { fua_snap_nolegacy: 3 } },
]);

runScenarioIfMain(import.meta.url, () => ({ name: "netplayermaterial", wad: buildNetPlayerMaterialPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
