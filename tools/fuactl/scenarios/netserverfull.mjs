// [Kaori-Chani] A client that connects to a full server: exit 0 when it is told the server is full each time, the server says nothing odd of it and the client already playing stays in.
//
// usage:  node scenarios/netserverfull.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { clientPlaying, connectRefused, readEngineLog } from "../src/netplay.mjs";

export const TRIES = 2;

export function buildServerFullWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 64], [2, 192]]) m.thing({ x, y: 128, angle: 0, type });
  return wad(mapLumps("MAP01", m));
}

// [Kaori-Chani] The lines of a server's log that say a packet was not what it expected.
export function oddLines(logText) {
  return String(logText ?? "").split(/\r?\n/).filter((l) => /unknown challenge|illegal|malformed|out of range|read past|overflow/i.test(l));
}

export function judgeFull({ refused, odd, playing }) {
  const faults = [];
  if (refused < TRIES) faults.push(`${refused} of ${TRIES} connects were told the server is full`);
  if (odd.length) faults.push(`the server logged "${odd[0]}"`);
  if (!playing) faults.push("the client already playing is gone");
  return faults;
}

export async function judgeNetplay(set, label) {
  const [player] = set.clients;
  const before = readEngineLog(set.server.inst).length;
  const refused = await connectRefused(set, "Server is full.", { tries: TRIES });
  const faults = judgeFull({ refused, odd: oddLines(readEngineLog(set.server.inst).slice(before)), playing: clientPlaying(await set.server.c.rpc("net.state", {}), player.player) });
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: told the server is full ${TRIES} times, nothing odd logged`], failed: faults.length ? 1 : 0 };
}

export const CONFIGS = [{ name: "full", players: 1, serverCvars: { sv_maxclients: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netserverfull", wad: buildServerFullWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
