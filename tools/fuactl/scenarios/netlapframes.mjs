// [Kaori-Chani] Actors whose Death or trail goes round a loop an A_Jump(256) closes, each lap with
// an effect as it begins and one as it ends, until a count only the server keeps ends it: exit 0
// when each client makes every lap's effects once and on their tics.
// [Kaori-Chani] Judged by netlastframes.mjs' markers, a letter's paired with the server's in order.
//
// usage:  node scenarios/netlapframes.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { CONFIGS as LAST_CONFIGS, LETTERS, MARK, SPOTS, STAY, TIMED, buildFramesPk3, endText,
  judgeFrames, mark, marksAt, said } from "./netlastframes.mjs";

// [Kaori-Chani] The laps each goes, the tics of a lap, and how far off its tic an effect may be.
export const LAPS = 5, STAYS = [1, 3], WHEN = 1;
const BEFORE = "A", FIRST = "B", LAST = "C", COUNT = "ZxLapCount";
export const CASES = ["trail", "barrel", "monster"].flatMap((kind) => STAYS.map((stay) => ({
  name: `${kind} ${stay}`, kind, stay, ways: [BEFORE + FIRST.repeat(LAPS) + LAST.repeat(LAPS)] })));
export const framesText = (c) => `${said(TIMED)}    BAL1 C ${STAY} ${mark(TIMED)}
    BAL1 D ${STAY}
${endText([BEFORE, "Lap:", FIRST])}    BAL1 E ${c.stay}
${endText([LAST, `A_GiveInventory("${COUNT}", 1)`,
    `A_JumpIfInventory("${COUNT}", ${LAPS}, "Out")`, "A_Jump(256, \"Lap\")", "Stop", "Out:"])}    BAL1 F ${STAY}
    Stop
`;

// [Kaori-Chani] A client's faults: each case's spots with a letter made more or fewer times than
// the server ran it, and those whose worst one is over WHEN tics off its own.
export function lapFaults(rows, server, cases = CASES) {
  const { at, off } = marksAt(rows, MARK, cases), faults = [];
  const heights = (marks, l) => marks.filter(([m]) => m === l).map(([, z]) => z)
    .sort((a, b) => a - b);
  for (const [c, { name }] of cases.entries()) {
    const wrong = new Map();
    for (const [k, saids] of server.at[c].entries()) {
      const add = (key) => wrong.set(key, [...(wrong.get(key) ?? []), k]);
      const [t] = heights(at[c][k], TIMED), [ts] = heights(saids, TIMED);
      if (t === undefined) add("no timed frame");
      for (const l of LETTERS) {
        const made = heights(at[c][k], l), ran = heights(saids, l);
        if (made.length !== ran.length) add(`${made.length} of ${ran.length} "${l}"`);
        else if (made.some((z, i) => Math.abs((t - z) - (ts - ran[i])) > WHEN))
          add(`a "${l}" over ${WHEN} tic early or late`);
      }
    }
    for (const [key, on] of wrong)
      faults.push(`the ${name} case left ${key} at ${on.length} of ${SPOTS} (spot ${on.join(", ")})`);
  }
  if (off) faults.push(`${off} markers stand off the spots`);
  return faults;
}

export const judgeNetplay = (set, label, { config = {} } = {}) => judgeFrames(set, label, config,
  CASES, `each client made the effects of ${LAPS} laps of ${CASES.length * SPOTS} actors once, `
    + "on their tics", lapFaults);
export const CONFIGS = LAST_CONFIGS.filter((c) => ["snap3", "snap3threaded"].includes(c.name));
export const buildLapFramesPk3 = () => buildFramesPk3(CASES, framesText, [],
  `Actor ${COUNT} : Inventory\n{\n  Inventory.MaxAmount ${LAPS}\n}\n`);

runScenarioIfMain(import.meta.url, () => ({ name: "netlapframes", wad: buildLapFramesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
