// [Kaori-Chani] Actors that make an effect, rest and end, on clients whose mirrors are dropped and
// made again, or that freeze for longer than a mirror's ring lasts, in between: exit 0 when no
// client makes an effect twice, nor, frozen, misses one of an actor whose earlier one it made.
// [Kaori-Chani] The actors, markers and spots are netlastframes.mjs's. Other effects lost or late
// are only counted, as a client dropped or frozen on their tic can miss them.
//
// usage:  node scenarios/netremakeframes.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who } from "../src/netacs.mjs";
import { CONFIGS as LAST_CONFIGS, GAP, LETTERS, MARK, SPOTS, STAY, TIMED, buildFramesPk3, endText,
  judgeFrames, mark, marksAt, said } from "./netlastframes.mjs";

// [Kaori-Chani] The rest between the effects and the end, which a remake or a freeze falls in.
export const REST = 12;
const jumping = (jump) => ["A", jump, "B", "Rest", "Stop", "Go:", "C", "Rest", "Stop"];
export const SHAPES = [
  { shape: "plain", end: ["A", "B", "Rest", "Stop"], ways: ["AB"] },
  { shape: "jump", end: jumping("A_Jump(128, \"Go\")"), ways: ["AB", "AC"] },
  { shape: "if", end: jumping("A_JumpIf(random(0, 1) == 0, \"Go\")"), ways: ["AB", "AC"],
    blind: true },
];
export const KINDS = ["monster", "barrel", "shot", "trail"];
export const CASES = KINDS.flatMap((kind) => SHAPES.map(({ shape, ...c }) => ({ ...c, kind,
  name: `${kind} ${shape}` })));
export const framesText = (c) => `${said(TIMED)}    BAL1 C ${STAY} ${mark(TIMED)}
    BAL1 D ${STAY}
${c.end.map((w) => (w === "Rest" ? `    TNT1 A ${REST}\n` : endText([w]))).join("")}`;

// [Kaori-Chani] Till the last column's actors ended: each client's mirrors dropped again and again,
// or each client held for a frame longer than the 16 tics a ring lasts, a few times over.
export const FREEZE_MS = 700, EVERY = { remake: 5, freeze: 30 };
// [Kaori-Chani] The tics to the next one, 5 to 11 for a remake, as an even beat fell on the same
// moment of every column's actors and lost none or most of them by the run's luck.
export const gapTo = (what, n) => EVERY[what] + ((what === "remake") ? (n * 3) % 7 : 0);
const TICS = SPOTS * GAP + 2 * STAY + REST + 26;
const whatHappens = { remake: async (m) => (/mirrors dropped/.test(String(await cap.exec(m.c,
  "fua_csnap_remake", { quietMs: 60 }))) ? 1 : 0), freeze: async (m) => {
  await cap.exec(m.c, `fua_debug_framestall_us ${FREEZE_MS * 1000}`, { quietMs: 60 });
  await cap.exec(m.c, "fua_debug_framestall_us 0", { quietMs: 60 });
  return 1;
} };
export const meanwhile = (what) => async (set) => {
  const done = set.clients.map(() => 0), sc = set.server.c;
  const tic = async () => Number((await sc.rpc("sim.tic")).leveltime), from = await tic();
  for (let n = 0; (await tic()) - from < TICS; ++n) {
    await Promise.all(set.clients.map(async (m, i) => { done[i] += await whatHappens[what](m); }));
    await cap.waitTics(sc, gapTo(what, n));
  }
  return set.clients.flatMap((m, i) => (done[i] ? [] : [`${who(m)}: no ${what} took hold`]));
};

// [Kaori-Chani] A client's effects made twice, by case and letter, and in `lost` how many of the
// server's it made none of.
export function twiceFaults(rows, server, cases = CASES, lost = { n: 0 }) {
  const { at } = marksAt(rows, MARK, cases);
  return cases.flatMap(({ name }, c) => [TIMED, ...LETTERS].flatMap((letter) => {
    const made = at[c].map((s) => s.filter(([l]) => l === letter).length);
    lost.n += made.filter((n, k) => !n && server.at[c][k].some(([l]) => l === letter)).length;
    const on = made.flatMap((n, k) => (n > 1 ? [k] : []));
    return on.length ? [`the ${name} case made ${letter} twice at ${on.length} of ${SPOTS} `
      + `(spot ${on.join(", ")})`] : [];
  }));
}
// [Kaori-Chani] The server's effects a client missed after it made an earlier one of the same
// actor, whose mirror it so had, by case and letter; with `drawn`, of those whose jumps it draws.
export function missedFaults(rows, server, cases = CASES, drawn = false) {
  const { at } = marksAt(rows, MARK, cases), order = [TIMED, ...LETTERS];
  return cases.flatMap(({ name, blind }, c) => ((drawn && blind) ? [] : order).flatMap((letter) => {
    const i = order.indexOf(letter);
    const on = at[c].flatMap((s, k) => (server.at[c][k].some(([l]) => l === letter)
      && !s.some(([l]) => l === letter) && s.some(([l]) => order.indexOf(l) < i) ? [k] : []));
    return on.length ? [`the ${name} case missed ${letter} after an earlier effect at ${on.length} `
      + `of ${SPOTS} (spot ${on.join(", ")})`] : [];
  }));
}
export async function judgeNetplay(set, label, { config = {} } = {}) {
  const lost = { n: 0 };
  const r = await judgeFrames(set, label, config, CASES, `no client made an effect of ${SPOTS
    * CASES.length} actors twice${config.keeps ? " or missed one after an earlier" : ""}`,
  (own, server, cases) => [...twiceFaults(own, server, cases, lost),
    ...(config.keeps ? missedFaults(own, server, cases, config.threaded) : [])]);
  return { ...r, line: `${r.line}; ${lost.n} of the server's effects lost in all` };
}

const link = LAST_CONFIGS.find((c) => c.name === "snap3");
export const CONFIGS = [
  // [Kaori-Chani] Lagged, so the server hasn't heard of an effect's tic as the actor ends, and
  // tells of it again.
  { ...link, name: "snap3remake", lag: "200", late: 200, meanwhile: meanwhile("remake") },
  // [Kaori-Chani] A freeze leaves the mirrors standing, so what they were at goes on after it.
  { ...link, name: "snap3freeze", keeps: true, meanwhile: meanwhile("freeze") },
  // [Kaori-Chani] The same on the game thread, whose client may read an A_JumpIf's record and its
  // leave at once and runs neither, so those are only counted there.
  { ...link, name: "snap3freezethreaded", threaded: true, keeps: true,
    meanwhile: meanwhile("freeze") },
];
export const buildRemakeFramesPk3 = () => buildFramesPk3(CASES, framesText);

runScenarioIfMain(import.meta.url, () => ({ name: "netremakeframes", wad: buildRemakeFramesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
