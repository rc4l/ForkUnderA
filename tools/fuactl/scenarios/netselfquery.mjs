// [Doruk-Aksoy] A host's browser asking after its own server, as its Continue probe does for a last server at the host's own address: exit 0 when the server takes no notice of its own socket and a client joins at once after.
//
// usage:  node scenarios/netselfquery.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [Doruk-Aksoy] A join with the client's boot took 3 to 6.3 s on a loaded machine, and the old build's took 11.3 s, loopback ignored 10 s after the server answered itself.
export const JOIN_WITHIN_MS = 8000;

export function buildNetSelfQueryPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384]]) m.thing({ x, y: 64, angle: 90, type });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }]);
}

// [Doruk-Aksoy] What is wrong with a server that was asked about itself: the browser row it never made, its own socket ignored, and a joiner held out.
export function judgeSelfQuery({ listed, serverLog, gamePort, joinMs, joinError }) {
  const faults = [];
  if (!listed) faults.push("the server's browser made no row for its own address, so nothing was asked");
  const own = new RegExp(`Unknown challenge \\(\\d+\\) from 127\\.0\\.0\\.1:${gamePort}\\b`);
  if (own.test(String(serverLog ?? ""))) faults.push("the server took its own answer for an unknown challenge and ignored loopback");
  if (joinError) faults.push(`the late joiner never got in: ${joinError}`);
  else if (!(joinMs <= JOIN_WITHIN_MS)) faults.push(`the late joiner took ${(joinMs / 1000).toFixed(1)} s to get in, over ${JOIN_WITHIN_MS / 1000} s`);
  return faults;
}

export async function judgeNetplay(set, label) {
  // [Doruk-Aksoy] A row with a slot was queried there and then.
  const listed = (await set.server.c.rpc("browser.add", { address: `127.0.0.1:${set.gamePort}` }))?.slot >= 0;
  // [Doruk-Aksoy] Time for the query and any answer to reach the server's socket.
  await cap.waitTics(set.server.c, 70);
  const t0 = Date.now();
  let joinError = null;
  try { await addClient(set, { role: "latejoin" }); } catch (e) { joinError = e.message; }
  const joinMs = Date.now() - t0;
  const faults = judgeSelfQuery({ listed, serverLog: readEngineLog(set.server.inst), gamePort: set.gamePort, joinMs, joinError });
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: asked about itself, the server ignored nobody and a client joined in ${(joinMs / 1000).toFixed(1)} s`], failed: faults.length ? 1 : 0 };
}

export const CONFIGS = [{ name: "lan", players: 1 }];

runScenarioIfMain(import.meta.url, () => ({ name: "netselfquery", wad: buildNetSelfQueryPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
