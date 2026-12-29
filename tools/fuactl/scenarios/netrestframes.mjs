// [Doruk-Aksoy] Instant last frames that end in a one-tic frame and the Stop, with a jump among them and without: exit 0 when each client makes their effects once, where and when the server's ran.
// [Doruk-Aksoy] It failed from phase 6 step 6d (#879): about one jumping actor in twenty lost all its last effects with fua_client_gamethread on, but none without a jump.
// [Doruk-Aksoy] Judged as netlastframes.mjs is, whose actors, markers and timing these are.
//
// usage:  node scenarios/netrestframes.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { CONFIGS as LAST_CONFIGS, SPOTS, STAY, TIMED, buildFramesPk3, endText, judgeFrames, mark,
  said } from "./netlastframes.mjs";

// [Doruk-Aksoy] "Rest" is the one-tic frame, which makes nothing.
const JUMP = ["A", "A_Jump(128, \"Go\")", "B", "Rest", "Stop", "Go:", "C", "Rest", "Stop"];
const PLAIN = ["A", "B", "Rest", "Stop"];
export const KINDS = ["monster", "barrel", "shot", "trail"];
// [Doruk-Aksoy] Three lanes a kind jump, as the fault takes a few actors in a hundred, and one does not.
export const JUMPS = 3;
export const CASES = KINDS.flatMap((kind) => [
  ...Array.from({ length: JUMPS }, (_, n) => ({ kind, name: `${kind} jump ${n + 1}`, end: JUMP,
    ways: ["AB", "AC"] })),
  { kind, name: `${kind} plain`, end: PLAIN, ways: ["AB"] }]);

export const framesText = (c) => `${said(TIMED)}    BAL1 C ${STAY} ${mark(TIMED)}
    BAL1 D ${STAY}
${c.end.map((w) => (w === "Rest" ? "    TNT1 A 1\n" : endText([w]))).join("")}`;

export const judgeNetplay = (set, label, { config = {} } = {}) => judgeFrames(set, label, config,
  CASES, `each client made the last effects of ${CASES.length * SPOTS} actors once`);

const link = (name) => LAST_CONFIGS.find((c) => c.name === name);
export const CONFIGS = [link("snap3"), { ...link("snap3"), name: "snap3threaded", threaded: true },
  // [Kaori-Chani] Clients slow enough to often read an actor's last record and its leave at once.
  { ...link("snap3"), name: "snap3slow", stallUs: 50000 }, link("snap3ping100loss")];

export const buildRestFramesPk3 = () => buildFramesPk3(CASES, framesText);

runScenarioIfMain(import.meta.url, () => ({ name: "netrestframes", wad: buildRestFramesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
