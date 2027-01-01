// [MGOOOOOO] A player who does nothing for sv_afk2spec minutes becomes a spectator, whatever their client sends on its own; exit 0 when the server said so and warned them first.
//
// usage:  node scenarios/netidlespec.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";

// [MGOOOOOO] The one minute the server allows, with the few seconds its once-a-second look may take.
const IDLE_MS = 66000;

export function buildIdleWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 0, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [MGOOOOOO] What the logs say of the wait: the server's announcement and the player's warnings before it.
export const idleSays = (serverLog, clientLog) => ({ moved: /AFK for 1 minute/.test(serverLog), warned: (clientLog.match(/you will be forced to spectate due to inactivity/g) || []).length });

export async function judgeNetplay(set, label) {
  const [player] = set.clients;
  for (const end = Date.now() + IDLE_MS; Date.now() < end;) {
    await cap.sleep(1000);
    if (idleSays(readEngineLog(set.server.inst), "").moved) break;
  }
  const said = idleSays(readEngineLog(set.server.inst), readEngineLog(player.inst)), ok = said.moved && said.warned > 0;
  return { lines: [`${ok ? "PASS" : "FAIL"} ${label} a player idle for a minute: ${said.moved ? "made a spectator" : "still playing"} after ${said.warned} warnings`], failed: ok ? 0 : 1 };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 0, serverCvars: { sv_afk2spec: 1, ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 0, serverCvars: { sv_afk2spec: 1, ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 0, serverCvars: { sv_afk2spec: 1, ...SNAP_SERVER_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netidlespec", wad: buildIdleWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
