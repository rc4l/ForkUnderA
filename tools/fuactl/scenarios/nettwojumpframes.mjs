// [Kaori-Chani] Actors whose last frames name one label twice, a tic apart, by jumps only the
// server can judge: exit 0 when each client makes the effects of the way each went once, and never
// the ones between the two for an actor that took the first.
// [Kaori-Chani] Judged as netlastframes.mjs is, by the same markers.
//
// usage:  node scenarios/nettwojumpframes.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { CONFIGS as LAST_CONFIGS, SPOTS, STAY, TIMED, buildFramesPk3, endText, judgeFrames, mark,
  said } from "./netlastframes.mjs";

const TEST = "A_JumpIf(random(0, 1) == 0, \"Go\")", REST = "Rest";
const END = ["A", TEST, REST, "B", TEST, REST, "Stop", "Go:", "C", REST, "Stop"];
// [Kaori-Chani] By neither jump, the first or the second.
export const WAYS = ["AB", "AC", "ABC"];
export const CASES = ["trail", "barrel", "monster"].map((kind) => ({ name: `${kind} two jumps`,
  kind, end: END, ways: WAYS }));
export const framesText = (c) => `${said(TIMED)}    BAL1 C ${STAY} ${mark(TIMED)}
    BAL1 D ${STAY}
${c.end.map((w) => (w === REST ? "    TNT1 A 1\n" : endText([w]))).join("")}`;

export const judgeNetplay = (set, label, { config = {} } = {}) => judgeFrames(set, label, config,
  CASES, `each client made the effects of the way ${CASES.length * SPOTS} actors went, once`);
export const CONFIGS = LAST_CONFIGS.filter((c) => ["snap3", "snap3threaded"].includes(c.name));
export const buildTwoJumpFramesPk3 = () => buildFramesPk3(CASES, framesText);

runScenarioIfMain(import.meta.url, () => ({ name: "nettwojumpframes",
  wad: buildTwoJumpFramesPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }),
compareNetplay);
