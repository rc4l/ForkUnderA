// [Doruk-Aksoy] ZMAPINFO is a protected lump as MAPINFO is: a client whose ZMAPINFO is not the server's is refused, by its own copy of the map's file or by a file the server lacks.
//
// usage:  node scenarios/netzmapinfo.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay, writeTemplateFile } from "../src/template.mjs";
import { addClient, clientPlaying, connectRefused } from "../src/netplay.mjs";

export const REFUSAL = "Protected lump authentication failed";

export function zmapinfo(gravity) {
  return `map MAP01 "ZMAPINFO join check"\n{\n\tgravity = ${gravity}\n}\n`;
}

// [Doruk-Aksoy] The same map each time, so the ZMAPINFO beside it is all that two of these differ by.
export function buildZMapInfoWad(gravity) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 64], [2, 192], [3, 320], [4, 448]]) m.thing({ x, y: 128, angle: 0, type });
  return wad([{ name: "ZMAPINFO", data: zmapinfo(gravity) }, ...mapLumps("MAP01", m)]);
}

export function buildLumpWad(name, data) {
  return wad([{ name, data }]);
}

// [Doruk-Aksoy] One client's outcome against the wanted one, as a line and a fail count.
export function judgeOutcome(label, who, got, want) {
  const ok = got === want;
  return { line: `${ok ? "PASS" : "FAIL"} ${label}: ${who} ${got}${ok ? "" : `, wanted ${want}`}`, failed: ok ? 0 : 1 };
}

export async function judgeNetplay(set, label, { wadPath }, deps = {}) {
  const { refuse = connectRefused, join = addClient, write = writeTemplateFile } = deps;
  const edited = write("netzmapinfo-edited", buildZMapInfoWad(400));
  const extra = write("netzmapinfo-extra", buildLumpWad("ZMAPINFO", zmapinfo(400)));
  const harmless = write("netzmapinfo-harmless", buildLumpWad("FUAPROBE", "not a protected lump\n"));
  const refusal = async (files) => (await refuse(set, REFUSAL, { files })) === 1 ? "was refused" : "was not refused";
  const [byEdited, byExtra] = await Promise.all([refusal([edited]), refusal([wadPath, extra])]);
  // [Doruk-Aksoy] A file more than the server has is no reason alone, so the refusals above are the ZMAPINFO's.
  const byHarmless = await join(set, { role: "harmless", files: [wadPath, harmless] }).then(() => "joined", (e) => `did not join (${e.message})`);
  const first = clientPlaying(await set.server.c.rpc("net.state", {}), set.clients[0].player) ? "is playing" : "is gone";
  const results = [
    judgeOutcome(label, "a client with the server's ZMAPINFO", first, "is playing"),
    judgeOutcome(label, "a client with another ZMAPINFO in the map's file", byEdited, "was refused"),
    judgeOutcome(label, "a client with a ZMAPINFO in a file of its own", byExtra, "was refused"),
    judgeOutcome(label, "a client with an unprotected lump in a file of its own", byHarmless, "joined"),
  ];
  return { lines: results.map((r) => r.line), failed: results.reduce((n, r) => n + r.failed, 0) };
}

export const CONFIGS = [{ name: "joins", players: 1 }];

runScenarioIfMain(import.meta.url, () => ({ name: "netzmapinfo", wad: buildZMapInfoWad(800), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
