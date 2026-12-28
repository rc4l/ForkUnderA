// [Doruk-Aksoy] The level edits (features/level-edit) asked for in a netgame, which has none yet: exit 0 when the server, both clients and a late joiner refuse every one and keep their map as it was.
//
// usage:  node scenarios/netleveledit.mjs [port]
import { acsScripts, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { NET_CONFIGS, START, addPlayerStarts, startWords, netJudge } from "../src/netacs.mjs";
import { buildMap, library, judge } from "./leveledit.mjs";

export function buildNetPk3() {
  const m = buildMap((map) => addPlayerStarts(map, [[448, 128], [576, 128], [640, 128]]));
  const behavior = acsScripts([{ code: startWords(), number: START, type: SCRIPT.CLOSED, flags: SCRIPTF.NET, args: 1 }], []);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, ...library()]);
}

const STEP = { script: 923, tags: ["net"] };
export const judgeLogs = (logs) => judge(923, logs.net);
const judgeNetplay = netJudge({ steps: [{ ...STEP }], late: [{ ...STEP }], judge: judgeLogs, passed: "the server, both clients and a late joiner refuse every edit and keep their map" });

runScenarioIfMain(import.meta.url, () => ({ name: "netleveledit", wad: buildNetPk3(), maps: ["MAP01"], configs: NET_CONFIGS, judgeNetplay }), compareNetplay);
