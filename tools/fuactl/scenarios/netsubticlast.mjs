// [Doruk-Aksoy] Last frames that a speed or their fractions fit in one tic (features/subtic), which the server runs with the Stop as it does instant ones: exit 0 when each client makes their effects once, where and when the server's ran, and none for an actor a script removed.
// [Doruk-Aksoy] Judged as netlastframes.mjs is, whose actors, markers and timing these are.
//
// usage:  node scenarios/netsubticlast.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { CONFIGS as LAST_CONFIGS, CUT_AT, LETTERS, SPOTS, STAY, TIMED, buildFramesPk3, judgeFrames,
  mark, said } from "./netlastframes.mjs";

// [Doruk-Aksoy] The first frame's tics and the others' as written, 0.05 and 0.25 of a tic either way: all four run in the tic the first one takes.
export const SPEED = 20;
// [Doruk-Aksoy] Only the phase it ends in is sped, as a sped flight leaves part of a tic over, which moves the Stop a tic past the first frame.
const spedProps = (kind) => `\n  fua_AnimSpeed "${kind === "trail" ? "Spawn" : "Death"}", ${SPEED}`;
export const SPED = { first: 1, stay: 5, propsOf: spedProps };
export const FRACTION = { first: 0.05, stay: 0.25 };
// [Doruk-Aksoy] "Hold" is a frame that makes nothing, so whole tics put the Stop past the 12 a leave may come early.
const PLAIN = ["A", "B", "C", "Hold", "Stop"];
const JUMP = ["A", "A_Jump(128, \"Go\")", "B", "Hold", "Stop", "Go:", "C", "Hold", "Stop"];
const KINDS = ["monster", "barrel", "shot", "trail"];
const casesOf = ({ propsOf, ...times }, word) => KINDS.flatMap((kind) => {
  const timing = { ...times, props: propsOf?.(kind) ?? "" };
  return [
    { ...timing, kind, name: `${kind} ${word}`, end: PLAIN, ways: ["ABC"] },
    { ...timing, kind, name: `${kind} ${word} jump`, end: JUMP, ways: ["AB", "AC"] },
    { ...timing, kind, name: `${kind} ${word} removed`, end: PLAIN, ways: [""], removed: true },
  ];
});
export const CASES = [...casesOf(SPED, "sped"), ...casesOf(FRACTION, "fraction")];

const wordText = ({ first, stay }) => (w) => {
  if (LETTERS.includes(w)) return `${said(w)}    TNT1 A ${w === "A" ? first : stay} ${mark(w)}\n`;
  if (w.endsWith(":")) return `  ${w}\n`;
  return w === "Stop" ? "    Stop\n" : `    TNT1 A ${stay}${w === "Hold" ? "" : ` ${w}`}\n`;
};
// [Doruk-Aksoy] The two timed frames before keep their tics at any speed.
export const framesText = (c) => `${said(TIMED)}    BAL1 C ${STAY} fua_NoScale ${mark(TIMED)}
    BAL1 D ${STAY} fua_NoScale${c.removed ? " ACS_ExecuteAlways(2, 0)" : ""}
${c.end.map(wordText(c)).join("")}`;

export const judgeNetplay = (set, label, { config = {} } = {}) => judgeFrames(set, label, config,
  CASES, `each client made the last effects of ${CASES.length * SPOTS} actors once, and none of one `
    + `removed after ${CUT_AT} tics`);

// [Doruk-Aksoy] No freeze or map reset, which netlastframes.mjs has.
const LINKS = ["snap3", "snap3ping100", "snap3ping100loss"];
export const CONFIGS = LAST_CONFIGS.filter((c) => LINKS.includes(c.name));

export const buildSubTicLastPk3 = () => buildFramesPk3(CASES, framesText);

runScenarioIfMain(import.meta.url, () => ({ name: "netsubticlast", wad: buildSubTicLastPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
