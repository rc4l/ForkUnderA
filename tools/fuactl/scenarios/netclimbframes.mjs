// [Kaori-Chani] Actors that make an effect every few tics as they go straight up, a missile and one
// that isn't, one whose first effect comes a tic into its climb, and a missile that goes sideways
// as well: exit 0 when each client makes every
// effect once, at the height the server's actor was at on that tic.
// [Kaori-Chani] Judged as netlastframes.mjs is, whose markers these are: they rise a unit a tic, so
// one made at the wrong height reads as early or late.
//
// usage:  node scenarios/netclimbframes.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { CONFIGS as LAST_CONFIGS, SPOTS, TIMED, buildFramesPk3, endText, judgeFrames, mark, said }
  from "./netlastframes.mjs";

// [Kaori-Chani] The units a tic it climbs, well over what a marker may be off, and the tics between
// its effects.
export const CLIMBS = 6, STEP = 5;
const BODY = "\n  Radius 4\n  Height 4";
export const CASES = [
  { name: "missile up", props: `${BODY}\n  +MISSILE`, x: 0 },
  { name: "floater up", props: BODY, x: 0 },
  { name: "floater at once", props: BODY, x: 0, atOnce: true },
  { name: "missile aslant", props: `${BODY}\n  +MISSILE`, x: 1 },
].map((c) => ({ ...c, kind: "trail", ways: ["ABC"], end: ["A", "Step", "B", "Step", "C", "Step",
  "Stop"] }));
export const framesText = (c) => `    BAL1 B 1 A_ChangeVelocity(${c.x / 16}, 0, ${CLIMBS})
${c.atOnce ? "" : `    BAL1 B ${STEP}\n`}${said(TIMED)}    BAL1 C ${STEP} ${mark(TIMED)}
${c.end.map((w) => (w === "Step" ? `    BAL1 D ${STEP}\n` : endText([w]))).join("")}`;

export const judgeNetplay = (set, label, { config = {} } = {}) => judgeFrames(set, label, config,
  CASES, `each client made the effects of ${SPOTS * CASES.length} climbing actors in their place`);
export const CONFIGS = LAST_CONFIGS.filter((c) => ["snap3", "snap3threaded"].includes(c.name));
export const buildClimbFramesPk3 = () => buildFramesPk3(CASES, framesText);

runScenarioIfMain(import.meta.url, () => ({ name: "netclimbframes", wad: buildClimbFramesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
