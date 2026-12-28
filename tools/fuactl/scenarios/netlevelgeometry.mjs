// [Doruk-Aksoy] levelgeometry's scripts in a netgame: exit 0 when the server and CLIENTSIDE copies on the player's client, an observer and a late joiner all give the same right answers, its map's own scripts counted in the play area.
//
// usage:  node scenarios/netlevelgeometry.mjs [port]
import { acsScripts, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient } from "../src/netplay.mjs";
import { NET_CONFIGS, START, addPlayerStarts, startWords, runSteps, who, result } from "../src/netacs.mjs";
import { buildPk3, judge, WANT, WANT_SCRIPTED } from "./levelgeometry.mjs";
import * as cap from "../src/capture.mjs";

const STARTS = [[256, 700], [320, 640], [320, 700]];
export const STEPS = Object.keys(WANT).map((n) => ({ script: Number(n), tags: [n] }));

export function buildNetPk3() {
  return buildPk3({ withMap: (m) => addPlayerStarts(m, STARTS), behavior: acsScripts([{ code: startWords(), number: START, type: SCRIPT.CLOSED, flags: SCRIPTF.NET, args: 1 }], []) });
}

// [Doruk-Aksoy] Each machine's faults, by its name.
export function judgeLogs(logs) {
  return [...logs].flatMap(([m, out]) => judge(out, WANT_SCRIPTED).map((f) => `${who(m)}: ${f}`));
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { waitTics = cap.waitTics, join = addClient, run = runSteps } = deps;
  await waitTics(set.server.c, 35);
  await join(set, { role: "latejoin" });
  await waitTics(set.server.c, 35);
  return result(label, judgeLogs(await run(set, STEPS)), "the server, both clients and a late joiner give the same right answers");
}

runScenarioIfMain(import.meta.url, () => ({ name: "netlevelgeometry", wad: buildNetPk3(), maps: ["MAP01"], configs: NET_CONFIGS, judgeNetplay }), compareNetplay);
