// [Kaori-Chani] Trails whose A_Jump a client draws itself, on clients that make their mirrors again
// when the first record is long told: exit 0 when each client's trails go by the server's branches,
// on its tics and once.
// [Kaori-Chani] That record is the first state's, and the server tells none of the rest, as a
// client can derive it, so a walk that began late would draw on another tic to the end.
// [Kaori-Chani] The markers are netlastframes.mjs's, the mirrors dropped as netremakeframes.mjs
// drops them. Effects lost are only counted, as one dropped just before its end has none.
//
// usage:  node scenarios/netfirstrecordframes.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { CONFIGS as LAST_CONFIGS, LETTERS, MARK, SPOTS, TIMED, WHEN, buildFramesPk3, endText,
  judgeFrames, lateness, mark, marksAt, said } from "./netlastframes.mjs";
import { meanwhile } from "./netremakeframes.mjs";

// [Kaori-Chani] The tics of a trail's first state and of its timed one, together fewer than the 16
// a new mirror walks, and how many rows of trails.
export const FIRST = 4, SECOND = 8, ROWS = 12;
const REST = "    TNT1 A 1\n";
const END = ["A", "A_Jump(128, \"Go\")", "B", "Rest", "Stop", "Go:", "C", "Rest", "Stop"];
export const CASES = Array.from({ length: ROWS }, (_, n) => ({ kind: "trail", name: `trail ${n}`,
  start: `    BAL1 A ${FIRST}\n`, end: END, ways: ["AB", "AC"] }));
export const framesText = (c) => `${said(TIMED)}    BAL1 C ${SECOND} ${mark(TIMED)}
${c.end.map((w) => (w === "Rest" ? REST : endText([w]))).join("")}`;

// [Kaori-Chani] A client's effects that aren't the server's, were made twice or on another tic, by
// row, and in `lost` how many of the server's it made none of.
export function offFaults(rows, server, cases = CASES, lost = { n: 0 }) {
  const { at } = marksAt(rows, MARK, cases);
  return cases.flatMap(({ name }, c) => {
    const wrong = new Map(), add = (key, k) => wrong.set(key, [...(wrong.get(key) ?? []), k]);
    for (const [k, saids] of server.at[c].entries()) {
      for (const letter of [TIMED, ...LETTERS]) {
        const n = at[c][k].filter(([l]) => l === letter).length;
        const ran = saids.some(([l]) => l === letter);
        lost.n += (ran && !n) ? 1 : 0;
        if (n && !ran) add(`${letter}, which the server's didn't,`, k);
        if (n > 1) add(`${letter} twice`, k);
      }
      if (lateness(at[c][k], saids).some((t) => Math.abs(t) > WHEN))
        add(`one over ${WHEN} tics early or late`, k);
    }
    return [...wrong].map(([key, on]) => `${name} made ${key} at ${on.length} of ${SPOTS} `
      + `(spot ${on.join(", ")})`);
  });
}
export async function judgeNetplay(set, label, { config = {} } = {}) {
  const lost = { n: 0 };
  const r = await judgeFrames(set, label, config, CASES, `each client's ${SPOTS * CASES.length}`
    + " trails went by the server's branches", (own, server, cases) => offFaults(own, server,
    cases, lost));
  return { ...r, line: `${r.line}; ${lost.n} of the server's effects lost in all` };
}
export const CONFIGS = LAST_CONFIGS.filter((c) => c.name === "snap3")
  .map((c) => ({ ...c, name: "snap3remake", meanwhile: meanwhile("remake") }));
export const buildFirstRecordPk3 = () => buildFramesPk3(CASES, framesText);

runScenarioIfMain(import.meta.url, () => ({ name: "netfirstrecordframes",
  wad: buildFirstRecordPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
