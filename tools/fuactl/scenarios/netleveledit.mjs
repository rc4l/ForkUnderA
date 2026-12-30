// [Doruk-Aksoy] The level edits (features/level-edit) asked for in a netgame, which has none yet: exit 0 when the server, both clients and a late joiner refuse every one, keep their map as it was and load it alike, without the spare room single player makes.
//
// usage:  node scenarios/netleveledit.mjs [port]
import { acsScripts, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { NET_CONFIGS, START, addPlayerStarts, startWords, netJudge, result, who } from "../src/netacs.mjs";
import { buildMap, library, judge } from "./leveledit.mjs";

export function buildNetPk3() {
  const m = buildMap((map) => addPlayerStarts(map, [[448, 128], [576, 128], [640, 128]]));
  const behavior = acsScripts([{ code: startWords(), number: START, type: SCRIPT.CLOSED, flags: SCRIPTF.NET, args: 1 }], []);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, ...library()]);
}

const STEP = { script: 923, tags: ["net"] };
export const judgeLogs = (logs) => judge(923, logs.net);
const PASSED = "the server, both clients and a late joiner refuse every edit, keep their map and make no spare room";
const refusals = netJudge({ steps: [{ ...STEP }], late: [{ ...STEP }], judge: judgeLogs, passed: PASSED });

// [Doruk-Aksoy] Spare room on one machine alone would have it make its own blockmap where the others use the map's.
export async function judgeNetplay(set, label, { refused = refusals, exec = cap.exec } = {}) {
  const first = await refused(set, label);
  if (first.failed) return first;
  const faults = [];
  for (const m of [set.server, ...set.clients]) {
    const said = /LEVELEDIT ROOM (\d)/.exec(await exec(m.c, "fua_leveledit_check", { quietMs: 400 }))?.[1];
    if (said !== "0") faults.push(`${who(m)} ${said ? "made spare room" : "didn't say whether it made spare room"}`);
  }
  return result(label, faults, PASSED);
}

runScenarioIfMain(import.meta.url, () => ({ name: "netleveledit", wad: buildNetPk3(), maps: ["MAP01"], configs: NET_CONFIGS, judgeNetplay }), compareNetplay);
