// [Kaori-Chani] Deaths that make effects and jump in their first tic, then last: exit 0 when each
// client makes those effects once, as the server's Death went, though its first record of the
// Death already shows the frame past the jump.
// [Kaori-Chani] A monster killed after standing, one killed on its spawn tic, and a missile, with
// the jump taken, not taken, to one of two, straight to a timed frame, and two ways that meet
// again. Judged as netlastframes.mjs is, whose markers and timing these are.
//
// usage:  node scenarios/netfirstframes.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { CONFIGS as LAST_CONFIGS, SAID, SPOTS, TIMED, buildFramesPk3, endText,
  judgeFrames, mark, said, spawns } from "./netlastframes.mjs";

// [Kaori-Chani] A Death's words: a letter, a jump or a label as netlastframes.mjs has them, "Rest"
// a timed frame with that letter, "Only" one with no instant frame before it, and "Goto" the state
// a way goes on at.
export const DEATHS = [
  { name: "taken", death: ["A", "A_Jump(256, \"Go\")", "B", "Rest C", "Stop", "Go:", "C", "Rest D",
    "Stop"], ways: ["AC"] },
  { name: "chance", death: ["A", "A_Jump(128, \"Go\")", "B", "Rest C", "Stop", "Go:", "C",
    "Rest D", "Stop"], ways: ["AB", "AC"] },
  // [Kaori-Chani] The record's state is the jump's own target, so no head is told.
  { name: "straight", death: ["A", "A_Jump(256, \"Go\")", "B", "Rest C", "Stop", "Go:", "Only D",
    "Stop"], ways: ["A"] },
  // [Kaori-Chani] A jump only the server makes.
  { name: "if", death: ["A", "A_JumpIf(args[0] == 0, \"Go\")", "B", "Rest C", "Stop", "Go:", "C",
    "Rest D", "Stop"], ways: ["AC"] },
  { name: "one of two", death: ["A", "A_Jump(256, \"Go\", \"Far\")", "Rest C", "Stop", "Go:", "B",
    "Rest D", "Stop", "Far:", "C", "Rest E", "Stop"], ways: ["AB", "AC"] },
  // [Kaori-Chani] Two ways to one frame, which the head a record tells still parts.
  { name: "meeting", death: ["A", "A_Jump(128, \"Go\")", "B", "Goto Big", "Go:", "C", "Goto Big",
    "Big:", "Rest D", "Stop"], ways: ["AB", "AC"] },
  // [Kaori-Chani] Two ways only A_Jump's draw tells apart, which a client draws too.
  { name: "drawn", death: ["A", "A_Jump(128, \"Go\")", "B", "A_Jump(256, \"Big\")", "Stop", "Go:",
    "C", "A_Jump(256, \"Big\")", "Stop", "Big:", "Rest D", "Stop"], ways: ["AB", "AC"] },
  // [Kaori-Chani] Two ways only the turns a record tells part.
  { name: "alike", death: ["A", "A_JumpIf(random(0, 1) == 0, \"Go\")", "B", "A_Jump(256, \"Big\")",
    "Stop", "Go:", "C", "A_Jump(256, \"Big\")", "Stop", "Big:", "Rest D", "Stop"],
    ways: ["AB", "AC"] },
];
// [Kaori-Chani] A second, so a client slow to draw still sees each dying.
export const REST = 35;
export const KINDS = ["monster", "fresh", "shot"];
export const CASES = KINDS.flatMap((kind) => DEATHS.map((d) => ({ ...d, kind,
  name: `${kind} ${d.name}` })));

export const deathText = ({ death }) => death.map((w) => {
  if (w.startsWith("Rest ")) return `${said(TIMED)}    BAL1 ${w.at(-1)} ${REST} ${mark(TIMED)}\n`;
  if (w.startsWith("Only ")) {
    const both = [spawns(SAID + TIMED, "SXF_NOCHECKPOSITION"), mark(TIMED)];
    return `    BAL1 ${w.at(-1)} ${REST} { ${both.join("; ")}; }\n`;
  }
  return w.startsWith("Goto ") ? `    ${w}\n` : endText([w]);
}).join("");

export const judgeNetplay = (set, label, { config = {} } = {}) => judgeFrames(set, label, config,
  CASES, `each client made the first effects of ${CASES.length * SPOTS} Deaths once, as each went`);

// [Kaori-Chani] No freeze or map reset, which only the last frames have to do with, and each
// client's packets held up to JITTER_MS more, so they come in bursts.
export const JITTER_MS = 200;
const level3 = LAST_CONFIGS[0].serverCvars;
const bursts = { players: 1, observers: 1, jitter: `${JITTER_MS},${JITTER_MS}`,
  lateJitter: JITTER_MS, serverCvars: level3 };
export const CONFIGS = [
  ...LAST_CONFIGS.filter((c) => !["snap3freeze", "snap3reset"].includes(c.name)),
  { name: "snap3jitter", ...bursts },
  { name: "snap3jitterthreaded", ...bursts, threaded: true },
  // [Kaori-Chani] Acks so late that a shot's enter goes again after its hit, dated later than it.
  { name: "snap3lateacks", players: 1, observers: 1,
    serverCvars: { ...level3, fua_snap_debug_ackdelay: 24 } },
];

export const buildFirstFramesPk3 = () => buildFramesPk3(CASES, deathText);

runScenarioIfMain(import.meta.url, () => ({ name: "netfirstframes", wad: buildFirstFramesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
