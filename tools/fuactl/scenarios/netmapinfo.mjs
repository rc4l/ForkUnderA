// [Doruk-Aksoy] The lumps that define maps are protected (features/mapinfo-auth): a client whose ZMAPINFO, UMAPINFO or included lump is not the server's is refused, by its own copy of the map's file or by a file the server lacks, while an IWAD's own UMAPINFO keeps no one out.
//
// usage:  node scenarios/netmapinfo.mjs
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay, writeTemplateFile } from "../src/template.mjs";
import { addClient, clientPlaying, connectRefused } from "../src/netplay.mjs";
import { tempDir } from "../src/tempdir.mjs";

export const REFUSAL = "Protected lump authentication failed";
const SERVERS = 800, OTHER = 400;

const gravity = (value) => `map MAP01 "Join check"\n{\n\tgravity = ${value}\n}\n`;
const parTime = (value) => `MAP MAP01\n{\n\tpartime = ${value}\n}\n`;

// [Doruk-Aksoy] Each case's compared lump, its text for a value, and the lumps that stand beside it unchanged; iwad also joins with that lump in the IWAD.
export const CASES = {
  zmapinfo: { lump: "ZMAPINFO", text: gravity, beside: [] },
  umapinfo: { lump: "UMAPINFO", text: parTime, beside: [], iwad: true },
  include: { lump: "FUAMINC", text: gravity, beside: [{ name: "ZMAPINFO", data: 'include "FUAMINC"\n' }] },
};

// [Doruk-Aksoy] The same map each time, so the case's lump is all that two of these differ by.
export function buildMapInfoWad({ lump, text, beside }, value) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 64], [2, 192], [3, 320], [4, 448]]) m.thing({ x, y: 128, angle: 0, type });
  return wad([...beside, { name: lump, data: text(value) }, ...mapLumps("MAP01", m)]);
}

// [Doruk-Aksoy] A wad file's bytes with one lump more, at the end of its directory.
export function withLump(file, name, data) {
  const count = file.readInt32LE(4), at = file.readInt32LE(8), added = Buffer.from(data, "latin1");
  const entry = Buffer.alloc(16);
  entry.writeInt32LE(file.length, 0);
  entry.writeInt32LE(added.length, 4);
  entry.write(name, 8, "latin1");
  const head = Buffer.from(file.subarray(0, 12));
  head.writeInt32LE(count + 1, 4);
  head.writeInt32LE(file.length + added.length, 8);
  return Buffer.concat([head, file.subarray(12), added, file.subarray(at, at + 16 * count), entry]);
}

function writeIwad(iwad, name, data) {
  const file = path.join(tempDir("netmapinfo-iwad-"), path.basename(iwad));
  fs.writeFileSync(file, withLump(fs.readFileSync(iwad), name, data));
  return file;
}

// [Doruk-Aksoy] One client's outcome against the wanted one, as a line and a fail count.
export function judgeOutcome(label, who, got, want) {
  const ok = got === want;
  return { line: `${ok ? "PASS" : "FAIL"} ${label}: ${who} ${got}${ok ? "" : `, wanted ${want}`}`, failed: ok ? 0 : 1 };
}

export async function judgeNetplay(set, label, { wadPath, iwad, config }, deps = {}) {
  const { refuse = connectRefused, join = addClient, write = writeTemplateFile, editIwad = writeIwad } = deps;
  const { lump, text } = config.case;
  const file = (kind, data) => write(`netmapinfo-${config.name}-${kind}`, data);
  const edited = file("edited", buildMapInfoWad(config.case, OTHER));
  const extra = file("extra", wad([{ name: lump, data: text(OTHER) }]));
  const harmless = file("harmless", wad([{ name: "FUAPROBE", data: "not a protected lump\n" }]));
  const refusal = async (files) => (await refuse(set, REFUSAL, { files })) === 1 ? "was refused" : "was not refused";
  const joining = (from, spec) => join(from, spec).then(() => "joined", (e) => `did not join (${e.message})`);
  const [byEdited, byExtra] = await Promise.all([refusal([edited]), refusal([wadPath, extra])]);
  const results = [
    judgeOutcome(label, `a client with another ${lump} in the map's file`, byEdited, "was refused"),
    judgeOutcome(label, `a client with a ${lump} in a file of its own`, byExtra, "was refused"),
    // [Doruk-Aksoy] A file more than the server has is no reason alone, so the refusals above are the lump's.
    judgeOutcome(label, "a client with an unprotected lump in a file of its own", await joining(set, { role: "harmless", files: [wadPath, harmless] }), "joined"),
  ];
  if (config.case.iwad) results.push(judgeOutcome(label, `a client whose IWAD has a ${lump}`, await joining({ ...set, iwad: editIwad(iwad, lump, text(OTHER)) }, { role: "iwad" }), "joined"));
  const first = clientPlaying(await set.server.c.rpc("net.state", {}), set.clients[0].player) ? "is playing" : "is gone";
  results.push(judgeOutcome(label, `a client with the server's ${lump}`, first, "is playing"));
  return { lines: results.map((r) => r.line), failed: results.reduce((n, r) => n + r.failed, 0) };
}

export const CONFIGS = Object.entries(CASES).map(([name, c]) => ({ name, players: 1, case: c, wad: buildMapInfoWad(c, SERVERS) }));

runScenarioIfMain(import.meta.url, () => ({ name: "netmapinfo", wad: CONFIGS[0].wad, maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
