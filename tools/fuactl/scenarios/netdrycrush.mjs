// [MGOOOOOO] A monster whose class bleeds nothing (BloodType "None") under a crusher on a server, which used to stop the game with "Tried to spawn a class-less actor"; exit 0 when the server goes on, the monster takes the crusher's damage and no client is told of blood.
//
// usage:  node scenarios/netdrycrush.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { solidPNG } from "../src/pngcore.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { actorRows } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";

const CRUSHER = 5, CRUSH_SCRIPT = 22, HEALTH = 1000000;
const DECORATE = `ACTOR ZxDry 30610\n{\n  Monster\n  Radius 20\n  Height 56\n  Health ${HEALTH}\n  Mass 100000\n  BloodType "None"\n  States\n  {\n  Spawn:\n    ZXST A -1\n    Stop\n  }\n}\n`;

export function buildDryPk3() {
  const m = new UdmfMap();
  const flats = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const room = m.room(0, 0, 1024, 1024, flats, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(96, 768, 224, 896, { ...flats, id: CRUSHER }, room, () => ({}), () => ({}));
  m.thing({ x: 160, y: 832, angle: 0, type: 30610 });
  m.thing({ x: 128, y: 512, angle: 90, type: 1 });
  const scripts = [{ number: CRUSH_SCRIPT, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Ceiling_CrushAndRaise, [CRUSHER, 32, 1]), PCD.TERMINATE] }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "sprites/ZXSTA0.png", data: solidPNG([0, 200, 255]) }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [];
  await cap.waitTics(sc, 70);
  await cap.exec(sc, `puke ${CRUSH_SCRIPT}`, { quietMs: 60 });
  let stopped = "";
  try {
    await cap.waitTics(sc, 140);
  } catch (e) {
    stopped = e.message;
  }
  // [MGOOOOOO] A game that stopped goes back to its console, which answers with no actors.
  const died = readEngineLog(set.server.inst).split("\n").find((l) => l.includes("class-less actor"));
  const rows = died ? [] : await actorRows(sc, { all: true }), dry = rows.find((r) => r.c === "ZxDry");
  const ok = !died && !stopped && dry?.health < HEALTH && !rows.some((r) => r.c === "Blood");
  lines.push(`${ok ? "PASS" : "FAIL"} ${label} a bloodless monster under a crusher: ${died ? `the server stopped with "${died.trim()}"` : stopped || `it took ${HEALTH - (dry?.health ?? HEALTH)} damage and the server went on`}`);
  return { lines, failed: ok ? 0 : 1 };
}

const link = { players: 1, observers: 0 };
export const CONFIGS = [
  { name: "level2", ...link, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...link, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...link, serverCvars: { ...SNAP_SERVER_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdrycrush", wad: buildDryPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
