// [MGOOOOOO] The light under a 3D floor whose control sector is moved at once: exit 0 when a client sees the wall between the floor's old height and its new one as dark as the wall below both.
//
// usage:  node scenarios/netplatelight.mjs [port] [--config snap3|level2|legacy]
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxStats } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

const FLOOR_RAISEINSTANT = 67, CEILING_RAISEINSTANT = 194, ROOM = 10, PLATE = 20, RAISE = 2, UP = 64;
const FLAT = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 240 };
// [MGOOOOOO] On the wall 256 units away: what the plate uncovers as it rises, and what was below it from the start; then how alike their light is.
const UNCOVERED = [0.3, 0.2, 0.7, 0.265], BELOW = [0.3, 0.385, 0.7, 0.42], ALIKE = 25;

export function buildPlatePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 640, 512, { ...FLAT, id: ROOM }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.room(3000, 0, 3064, 64, { ...FLAT, heightfloor: 96, heightceiling: 112, lightlevel: 80, id: PLATE }, (edge) => ({
    side: { texturemiddle: "REDWALL" }, line: edge === "south" ? { special: SPECIAL.Sector_Set3DFloor, arg0: ROOM, arg1: 1, arg3: 255 } : {} }));
  m.thing({ x: 384, y: 256, angle: 0, type: 1 });
  const behavior = acsScripts([{ number: RAISE, type: SCRIPT.CLOSED, code: [...[CEILING_RAISEINSTANT, FLOOR_RAISEINSTANT].flatMap((s) => callSpecial(s, [PLATE, 0, UP / 8])), PCD.TERMINATE] }]);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, me = set.clients[0].c, out = tempDir("netplatelight-");
  await cap.exec(me, "screenblocks 12; crosshair 0; con_notifytime 0", { quietMs: 60 });
  await cap.waitTics(sc, 70);
  await cap.exec(sc, `puke ${RAISE}`, { quietMs: 60 });
  await cap.waitTics(sc, 35);
  const file = await captureVulkan(me, path.join(out, "after.png")), img = file ? decodePNG(file) : null;
  if (!img) return { lines: [`FAIL ${label}: a picture is missing`], failed: 1 };
  const [uncovered, below] = [UNCOVERED, BELOW].map((box) => boxStats(img, box).mean), ok = Math.abs(uncovered - below) < ALIKE;
  return { lines: [`${ok ? "PASS" : "FAIL"} ${label} the wall a rising plate uncovers: ${uncovered.toFixed(1)} bright, ${below.toFixed(1)} below it`], failed: ok ? 0 : 1 };
}

const seat = { players: 1, observers: 0 };
export const CONFIGS = [
  { name: "snap3", ...seat, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "level2", ...seat, serverCvars: LEVEL2_SNAP_CVARS },
  { name: "legacy", ...seat, serverCvars: LEGACY_SERVER_CVARS },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netplatelight", wad: buildPlatePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
