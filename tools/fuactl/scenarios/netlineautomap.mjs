// [Doruk-Aksoy] Action specials 281 to 283 in a netgame (features/line-specials): the server's script 2 kills the barrels whose death runs each
// special; exit 0 when the server's test lines take their automap flags and style, every client takes them and the mapped changes too, a late
// joiner takes the flags and style (mapped is each machine's own), and no client still hears the polyobject the server silenced.
//
// usage:  node scenarios/netlineautomap.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import { buildAutomapMap, buildScripts, SNDINFO, SNDSEQ, humming, readLines, judgeLines } from "./lineautomap.mjs";
import { wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts } from "../src/acs.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Where players 2 to 4 start, in the polyobject's room.
export const STARTS = [[96, 96], [672, 96], [96, 448]];

export function buildNetAutomapWad() {
  const { map } = buildAutomapMap();
  addPlayerStarts(map, STARTS);
  return wad([{ name: "SNDINFO", data: Buffer.from(SNDINFO, "latin1") }, { name: "SNDSEQ", data: Buffer.from(SNDSEQ, "latin1") },
    ...mapLumps("MAP01", map, { behavior: acsScripts(buildScripts()) })]);
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient, lines = readLines } = deps;
  const sc = set.server.c;
  await waitTics(sc, 35);
  await exec(sc, "puke 1", { quietMs: 100 });
  await waitTics(sc, 35);
  const faults = [];
  for (const m of set.clients)
    if (!humming(await exec(m.c, "listsoundchannels", { quietMs: 300 }))) faults.push(`${who(m)}: the turning polyobject never hummed`);
  await exec(sc, "puke 2", { quietMs: 100 });
  await waitTics(sc, 35);
  faults.push(...judgeLines(await lines(sc)).map((f) => `the server: ${f}`));
  for (const m of set.clients) {
    if (humming(await exec(m.c, "listsoundchannels", { quietMs: 300 }))) faults.push(`${who(m)}: Polyobj_StopSound (283) left the polyobject humming`);
    faults.push(...judgeLines(await lines(m.c)).map((f) => `${who(m)}: ${f}`));
  }
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  faults.push(...judgeLines(await lines(joiner.c), { mapped: false }).map((f) => `${who(joiner)}: ${f}`));
  return result(label, faults, "every machine holds the automap flags and style the server set, every client its mapped changes, and none hears the silenced polyobject");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netlineautomap", wad: buildNetAutomapWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
