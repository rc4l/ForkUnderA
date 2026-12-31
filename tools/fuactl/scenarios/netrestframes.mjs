// [Doruk-Aksoy] Instant last frames that end in a one-tic frame and the Stop, with a jump among them and without: exit 0 when each client makes their effects once, where and when the server's ran.
// [Doruk-Aksoy] It failed from phase 6 step 6d (#879): about one jumping actor in twenty lost all its last effects with fua_client_gamethread on, but none without a jump.
// [Doruk-Aksoy] Judged as netlastframes.mjs is, whose actors, markers and timing these are.
//
// usage:  node scenarios/netrestframes.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { CONFIGS as LAST_CONFIGS, SPOTS, STAY, TIMED, buildFramesPk3, endText, judgeFrames,
  mark, said } from "./netlastframes.mjs";

// [Doruk-Aksoy] "Rest" is the one-tic frame, which makes nothing.
const jumping = (jump) => ["A", jump, "B", "Rest", "Stop", "Go:", "C", "Rest", "Stop"];
const JUMP = jumping("A_Jump(128, \"Go\")");
// [Kaori-Chani] By a jump no client can draw, which the server tells of only where it is taken.
const IF = jumping("A_JumpIf(random(0, 1) == 0, \"Go\")");
const PLAIN = ["A", "B", "Rest", "Stop"];
// [Kaori-Chani] "Quick" is one that shows, between instant frames after a jump always taken, so a
// client may read its record and the leave at once. These are not in netlastframes.mjs, whose
// deathloss config drops a tic for each jump told of a Death, with other Deaths' repeats in it.
const QUICK = (jump) => ["A", jump, "Stop", "Go:", "B", "Quick", "C", "Stop"];
// [Kaori-Chani] The jump in a block, which a client draws itself where it got to its frame, and on
// the timed frame itself, whose effects before it no record tells of either.
const BLOCK = jumping("{ return A_Jump(128, \"Go\"); }");
const TIMED_IF = ["A", "Ask", "B", "Stop", "Go:", "C", "Stop"];
export const SHAPES = [["block", BLOCK], ["timed", TIMED_IF]];
export const KINDS = ["monster", "barrel", "shot", "trail"];
// [Doruk-Aksoy] Three lanes a kind jump, as the fault takes a few actors in a hundred, and one does not.
export const JUMPS = 3;
// [Kaori-Chani] Then a quick lane a kind, the barrel's by a jump no client can draw, and SHAPES.
export const CASES = [
  ...KINDS.flatMap((kind) => [
    ...Array.from({ length: JUMPS }, (_, n) => ({ kind, name: `${kind} jump ${n + 1}`, end: JUMP,
      ways: ["AB", "AC"] })),
    { kind, name: `${kind} plain`, end: PLAIN, ways: ["AB"] },
    ...Array.from({ length: JUMPS }, (_, n) => ({ kind, name: `${kind} if ${n + 1}`, end: IF,
      ways: ["AB", "AC"], blind: true }))]),
  ...KINDS.map((kind) => ({ kind, name: `${kind} quick`, ways: ["ABC"],
    end: QUICK(kind === "barrel" ? "A_JumpIf(health <= 0, \"Go\")" : "A_Jump(256, \"Go\")") })),
  ...SHAPES.flatMap(([shape, end]) => ["monster", "barrel"].map((kind) => ({ kind,
    name: `${kind} ${shape}`, end, ways: ["AB", "AC"], blind: true }))),
];

const FRAMES = { Rest: "    TNT1 A 1\n", Quick: "    BAL1 E 1\n",
  Ask: "    TNT1 A 1 A_JumpIf(random(0, 1) == 0, \"Go\")\n" };
export const framesText = (c) => `${said(TIMED)}    BAL1 C ${STAY} ${mark(TIMED)}
    BAL1 D ${STAY}
${c.end.map((w) => FRAMES[w] ?? endText([w])).join("")}`;

export const judgeNetplay = (set, label, { config = {} } = {}) => judgeFrames(set, label, config,
  CASES, `each client made the last effects of ${SPOTS * CASES.length} actors once`);

const link = (name) => LAST_CONFIGS.find((c) => c.name === name);
export const CONFIGS = [link("snap3"), { ...link("snap3"), name: "snap3threaded", threaded: true },
  // [Kaori-Chani] Clients slow enough to often read an actor's last record and its leave at once.
  { ...link("snap3"), name: "snap3slow", stallUs: 50000 },
  { ...link("snap3"), name: "snap3slowthreaded", threaded: true, stallUs: 50000 },
  link("snap3ping100loss")];

export const buildRestFramesPk3 = () => buildFramesPk3(CASES, framesText);

runScenarioIfMain(import.meta.url, () => ({ name: "netrestframes", wad: buildRestFramesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
