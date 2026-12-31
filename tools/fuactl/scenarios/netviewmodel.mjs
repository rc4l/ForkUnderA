// [MGOOOOOO] A client whose view a script puts on a drone, a monster-like thing drawn as a hollow box round its eye: exit 0 when the box isn't drawn round their own view, as offline, while a player beside it sees it.
//
// usage:  node scenarios/netviewmodel.mjs [port] [--config level2|legacy|snap3]
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { kvxBox } from "../src/kvx.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who } from "../src/netacs.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, encodePNG, boxStats } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, addOffline } from "../src/netplay.mjs";

const DRONE = { ed: 14360, tid: 5, at: [512, 700] };
const DECORATE = `ACTOR ZxDrone ${DRONE.ed}\n{\n  Radius 20\n  Height 56\n  CameraHeight 28\n  +NOGRAVITY\n  +NOINTERACTION\n  +DONTSPLASH\n  States\n  {\n  Spawn:\n    ELEC A 5\n    Loop\n  }\n}\n`;
const MODELDEF = 'Model ZxDrone\n{\n  Path "models/"\n  Model 0 "box.kvx"\n  Skin 0 "boxskin.png"\n  Scale 4.0 4.0 4.0\n  DONTCULLBACKFACES\n  FrameIndex ELEC A 0 0\n}\n';

export function buildDronePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  // [MGOOOOOO] The first player's view goes to the drone, which looks away from both, and the second stands south of it, facing it.
  m.thing({ x: 200, y: 200, angle: 90, type: 1 });
  m.thing({ x: DRONE.at[0], y: 300, angle: 90, type: 2 });
  for (const type of [3, 4]) m.thing({ x: 900, y: 64 * type, angle: 90, type });
  m.thing({ x: DRONE.at[0], y: DRONE.at[1], height: 40, angle: 90, type: DRONE.ed, id: DRONE.tid });
  const view = (at) => new AcsScript().emit(PCD.PLAYERNUMBER).jump(PCD.IFGOTO, "end").emit(PCD.PUSHNUMBER, 35, PCD.DELAY, ...callSpecial(SPECIAL.ChangeCamera, [DRONE.tid, 0, 0])).label("end").emit(PCD.TERMINATE).words(at);
  const skin = Buffer.alloc(16 * 16 * 3);
  for (let i = 0; i < 16 * 16; i++) { skin[i * 3] = 255; skin[i * 3 + 1] = 220; skin[i * 3 + 2] = 40; }
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([{ number: 1, type: SCRIPT.ENTER, code: view }]) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "modeldef.txt", data: MODELDEF },
    { name: "models/box.kvx", data: kvxBox(24, 24, 24) }, { name: "models/boxskin.png", data: encodePNG(16, 16, skin) },
  ]);
}

// [MGOOOOOO] Whether the box's yellow fills the middle of a picture.
export const boxInView = (img) => { const { r, b } = boxStats(img, [0.47, 0.45, 0.53, 0.52]); return r - b > 90; };

export async function judgeNetplay(set, label) {
  const lines = [], out = tempDir("netviewmodel-");
  const pilot = set.clients.find((m) => m.player === 0), other = set.clients.find((m) => m.player === 1);
  const alone = await addOffline(set, { args: ["+map", "MAP01"] });
  await cap.waitInLevel(alone.c);
  await Promise.all([pilot, other, alone].map((m) => cap.exec(m.c, "screenblocks 12; crosshair 0; r_drawplayersprites 0; con_notifytime 0", { quietMs: 60 })));
  await Promise.all([set.server.c, alone.c].map((c) => cap.waitTics(c, 105)));
  const shots = await Promise.all([[pilot, "pilot"], [other, "other"], [alone, "alone"]].map(([m, name]) => captureVulkan(m.c, path.join(out, `${name}.png`))));
  if (process.env.ZX_CHANGES_LOG) console.log(out);
  const [own, others, offline] = shots.map((f) => (f ? boxInView(decodePNG(f)) : null));
  const said = (saw) => (saw === null ? "no picture" : saw ? "the box in their view" : "no box in their view");
  lines.push(`${offline === false ? "PASS" : "FAIL"} ${label} offline: the player looking from the drone has ${said(offline)}`);
  lines.push(`${own === false ? "PASS" : "FAIL"} ${label} online: ${who(pilot)}, looking from the drone, has ${said(own)}`);
  lines.push(`${others === true ? "PASS" : "FAIL"} ${label} online: ${who(other)}, beside it, has ${said(others)}`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 2, observers: 0, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 2, observers: 0, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 2, observers: 0, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netviewmodel", wad: buildDronePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
