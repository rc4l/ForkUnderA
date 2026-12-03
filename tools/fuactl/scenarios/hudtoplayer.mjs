// [Doruk-Aksoy] HudMessage's top layer (features/hudmsg-layers) in a co-op netgame: exit 0 when a box drawn on HUDMSG_LAYER_FUA_TOP, by a client's own clientside script or
// sent by the server, comes after the co-op info among the client's 2D draws, and a box on the default layer comes before it, which proves the co-op info was drawn.
//
// usage:  node scenarios/hudtoplayer.mjs [port]
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { acsScripts, hudMessage, setHudSize, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";

export const HUDMSG_LAYER_FUA_TOP = 0x00003000;
export const BOX = "ZXTOPBOX";
const STRINGS = [BOX, "A", ""];
const CR_UNTRANSLATED = 11;

// [Doruk-Aksoy] Each box script: its layer, and whether the client runs it itself or the server sends it as HudMessageBold; CLEAR takes the client's box down.
export const BOXES = [
  { number: 1, layer: "top", by: "client" }, { number: 2, layer: "default", by: "client" },
  { number: 3, layer: "top", by: "server" }, { number: 4, layer: "default", by: "server" },
];
export const CLEAR = 5;

// [Doruk-Aksoy] A box wider than any screen's 320x200 HUD, so it covers the co-op info at either edge.
export function boxScript({ layer, by }) {
  return [...setHudSize(320, 200), PCD.PUSHNUMBER, STRINGS.indexOf(BOX), PCD.SETFONT,
    ...hudMessage(STRINGS.indexOf("A"), { type: layer === "top" ? HUDMSG_LAYER_FUA_TOP : 0, id: by === "client" ? 1 : 2, color: CR_UNTRANSLATED, x: 160, y: 100, hold: 0, bold: by === "server" }), PCD.TERMINATE];
}

const clearScript = () => [...hudMessage(STRINGS.indexOf(""), { id: 1, hold: 0.1 }), PCD.TERMINATE];

// [Doruk-Aksoy] One room, the two players side by side facing its north wall, so neither has the other's name under the crosshair.
export function buildTopLayerPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 384], [2, 640]]) m.thing({ x, y: 64, angle: 90, type });
  const scripts = [...BOXES.map((b) => ({ code: boxScript(b), number: b.number, type: SCRIPT.CLOSED, flags: b.by === "client" ? SCRIPTF.NET | SCRIPTF.CLIENTSIDE : SCRIPTF.NET })),
    { code: clearScript(), number: CLEAR, type: SCRIPT.CLOSED, flags: SCRIPTF.NET | SCRIPTF.CLIENTSIDE }];
  const px = Buffer.alloc(480 * 300 * 3, 40);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS, { enhanced: true }) })) },
    { name: `graphics/${BOX}.png`, data: encodePNG(480, 300, px) },
  ]);
}

// [Doruk-Aksoy] From fua_2d_list's output, how many of the frame's 2D draws came after the box, or null when the box is not drawn exactly once.
export function drawsAfterBox(text) {
  const total = Number(/(\d+) 2D draws/.exec(String(text ?? ""))?.[1]);
  const at = [...String(text ?? "").matchAll(/^\s*(\d+): \S+ \S+ (\S+) alpha/gm)].filter((m) => m[2] === BOX).map((m) => Number(m[1]));
  return Number.isFinite(total) && at.length === 1 ? total - 1 - at[0] : null;
}

// [Doruk-Aksoy] What is wrong with a box's place, given the draws after it with the co-op info on and off.
export function judgeBox({ layer, by }, on, off) {
  const what = `the ${by}'s box on the ${layer} layer`;
  if (on === null || off === null) return [`${what} was not drawn once in the client's frame`];
  if (layer === "top") return on === off ? [] : [`${what} was drawn under the co-op info (${on - off} more draws after it)`];
  return on > off ? [] : [`${what} had nothing of the co-op info after it, so the co-op info was not drawn`];
}

// [Doruk-Aksoy] The draws after the box in the viewer's next frames with the co-op info on or off.
async function afterBox(viewer, server, coop) {
  await cap.exec(viewer, `cl_drawcoopinfo ${coop}`);
  await cap.waitTics(server, 5);
  return drawsAfterBox(await cap.exec(viewer, "fua_2d_list"));
}

export async function judgeNetplay(set, label, _ctx, deps = {}) {
  const { after = afterBox, wait = cap.waitTics, run = cap.exec } = deps;
  const sc = set.server.c;
  const viewer = set.clients[0].c;
  await wait(sc, 35);
  const faults = [];
  for (const box of BOXES) {
    // [Doruk-Aksoy] The server's boxes come after the client's is taken down, so one box is up at a time.
    if (box === BOXES.find((b) => b.by === "server")) await run(viewer, `puke ${CLEAR}`);
    await run(box.by === "client" ? viewer : sc, `puke ${box.number}`);
    await wait(sc, 20);
    faults.push(...judgeBox(box, await after(viewer, sc, 1, box), await after(viewer, sc, 0, box)));
  }
  await run(viewer, "cl_drawcoopinfo 1");
  return result(label, faults, "a top-layer box from the client and from the server covers the co-op info, and a default-layer one does not");
}

// [Doruk-Aksoy] No notify lines, which the server's puke and the list's own output would add between two readings.
export const CONFIGS = onSnapshots([{ name: "lan", players: 2, observers: 0, clientCvars: { con_notifytime: 0 } }]);

runScenarioIfMain(import.meta.url, () => ({ name: "hudtoplayer", wad: buildTopLayerPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
