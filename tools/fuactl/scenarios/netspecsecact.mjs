// [MGOOOOOO] A spectator, who moves on their own machine alone, is taken by a teleport made of a sector action thing as by one made of a line; exit 0 when each takes them to its place.
//
// usage:  node scenarios/netspecsecact.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

const SECACT_ENTER = 9998, TELEPORT = 70, HOME = 128, PAD_AT = 384, FAR = 4096, TID = 77;

export function buildTeleportPk3() {
  const m = new UdmfMap(), flats = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, wall = () => ({ side: { texturemiddle: "STARTAN2" } });
  const room = m.room(0, 0, 1024, 512, flats, wall);
  m.room(FAR, 0, FAR + 1024, 512, flats, wall);
  m.block(PAD_AT, 64, PAD_AT + 256, 448, { ...flats, texturefloor: "FLAT23" }, room, () => ({}), () => ({}));
  m.thing({ x: PAD_AT + 128, y: 256, angle: 0, type: SECACT_ENTER, special: TELEPORT, arg0: TID });
  m.thing({ x: FAR + 128, y: 256, angle: 0, type: THING.TeleportDest, id: TID });
  for (const [type, y] of [[1, 160], [2, 256]]) m.thing({ x: HOME, y, angle: 0, type });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, eye = set.clients.find((c) => c.role === "observer");
  await cap.waitTics(sc, 35);
  await cap.exec(eye.c, "spectate", { quietMs: 60 });
  await cap.waitTics(sc, 35);
  const xs = [(await eye.c.rpc("player.camera")).x];
  await cap.exec(eye.c, "+forward", { quietMs: 60 });
  for (let i = 0; i < 12; i++) { await cap.waitTics(sc, 5); xs.push((await eye.c.rpc("player.camera")).x); }
  await cap.exec(eye.c, "-forward", { quietMs: 60 });
  const ok = xs.some((x) => x >= FAR);
  return { lines: [`${ok ? "PASS" : "FAIL"} ${label} a spectator who walks into it: from x ${Math.round(xs[0])} to ${Math.round(Math.max(...xs))}, its place past ${FAR}`], failed: ok ? 0 : 1 };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, clientCvars: { cl_run: 1 }, serverCvars: LEVEL2_SNAP_CVARS },
  { name: "legacy", players: 1, observers: 1, clientCvars: { cl_run: 1 }, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, clientCvars: { cl_run: 1 }, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netspecsecact", wad: buildTeleportPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
