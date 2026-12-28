// [Doruk-Aksoy] fua_HoldActor (features/actor-hold) on a snapshot server at level 3: exit 0 when each client, with lag and loss too, draws every held actor as the server does through its hold and after it, poses, deaths and attacks
// [Doruk-Aksoy] included, a held walker rests where the server has it, a player who joins during a hold sees it held and then let go, and a client's own call on a server's actor changes nothing.
//
// usage:  node scenarios/netactorhold.mjs [port]
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient } from "../src/netplay.mjs";
import { onSnapshots, repliesEachTic, result, who } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import { ANSWERS, CELLS, HOLD, buildPk3, readSaid } from "./actorhold.mjs";

const TIC_MS = 1000 / 35;
// [Doruk-Aksoy] The most a client's picture may lead the server's, as its mirrors' clock runs up to 4 tics past the newest snapshot, the most it may trail, under half of the clocks' 20 tic round so no other round fits, and how finely that is searched.
const MAX_LEAD_MS = 200, MAX_LAG_MS = 250, LAG_STEP_MS = 5;
// [Doruk-Aksoy] The samples at the end of a phase that are right even where loss brought a change late.
const SETTLED = 35;
export const STARTS = [[256, 256], [128, 128], [384, 128], [128, 384]];
export const DRAWN = ["ruler", "long", "shorter", "forever", "walker", "shooter", "posed", "pain", "killed", "caco", "demon", "latepain", "nopain", "keeps", "state", "soul", "sleeper", "wound", "reheld"];
export const LATE = ["long", "demon", "walker"];
const classOf = (name) => { const c = CELLS.find((x) => x.name === name); return name === "demon" ? "Demon" : c.cls; };
const BALL = "ZxHoldBall";

// [Doruk-Aksoy] A machine's samples as { ms, sprites by class, spots by class, balls }.
export function samplesOf(replies) {
  return replies.map(({ ms, replies: [world] }) => {
    const rows = world?.actors || [];
    return { ms, sprite: Object.fromEntries(rows.map((r) => [r.c, r.sprite])), at: Object.fromEntries(rows.map((r) => [r.c, [r.x, r.y]])), balls: rows.filter((r) => r.c === BALL).length };
  });
}

// [Doruk-Aksoy] The server's sample a client's stands for, the last one read `lag` ms or more before it.
function shownAt(server, ms) {
  let lo = 0, hi = server.length - 1;
  if (!server.length || server[0].ms > ms) return null;
  while (lo < hi) { const mid = (lo + hi + 1) >> 1; if (server[mid].ms <= ms) lo = mid; else hi = mid - 1; }
  return server[lo];
}

// [Doruk-Aksoy] Whether a client's sample of a class is what the server showed `lag` ms before, give or take the `jitter` tics by which any mirror's clock may be off its server's.
const agrees = (server, s, cls, lag, jitter) => Array.from({ length: 2 * jitter + 1 }, (_, i) => (i - jitter) * TIC_MS).some((by) => shownAt(server, s.ms - lag + by)?.sprite[cls] === s.sprite[cls]);

// [Doruk-Aksoy] How many of a client's samples draw each class otherwise than the server did `lag` ms before, within `jitter` tics.
export function offAt(server, client, classes, lag, jitter = 0) {
  const off = Object.fromEntries(classes.map((c) => [c, 0]));
  for (const s of client) {
    if (shownAt(server, s.ms - lag)) for (const c of classes) if (!agrees(server, s, c, lag, jitter)) off[c]++;
  }
  return off;
}

// [Doruk-Aksoy] The one lag that fits a client's whole picture best to the tic, so no tolerance hides an actor a little off the others, and what is off at it.
export function bestLag(server, client, classes) {
  let best = null;
  for (let lag = -MAX_LEAD_MS; lag <= MAX_LAG_MS; lag += LAG_STEP_MS) {
    const off = offAt(server, client, classes, lag), total = Object.values(off).reduce((a, b) => a + b, 0);
    if (!best || total < best.total) best = { lag, off, total };
  }
  return best;
}

// [Doruk-Aksoy] A client's first few samples that draw a class otherwise, for a fault to name.
export function firstOff(server, client, cls, lag, jitter, most = 6) {
  return client.map((s, i) => [i, s.sprite[cls], agrees(server, s, cls, lag, jitter) ? null : shownAt(server, s.ms - lag)?.sprite]).filter(([, , was]) => was)
    .slice(0, most).map(([i, got, was]) => `${i}: ${got} for ${was[cls]}`).join(", ");
}

// [Doruk-Aksoy] A client's faults over a phase: an actor drawn otherwise than the server's for more than `slack` samples, for more than `late` where loss may bring a change late but never at the phase's end, or not at all.
export function drawnFaults(server, client, names, { slack, late = slack, jitter = 1 }) {
  const classes = names.map(classOf);
  const missing = names.filter((n) => !client.some((s) => s.sprite[classOf(n)]));
  if (missing.length) return { lag: null, faults: [`it never drew the ${missing.join(", ")}`] };
  const { lag } = bestLag(server, client, classes), off = offAt(server, client, classes, lag, jitter), end = offAt(server, client.slice(-SETTLED), classes, lag, jitter);
  return { lag, faults: names.filter((n) => off[classOf(n)] > late || end[classOf(n)] > slack).map((n) => `it drew the ${n} actor otherwise than the server did for ${off[classOf(n)]} of ${client.length} tics (${firstOff(server, client, classOf(n), lag, jitter)})`) };
}

// [Doruk-Aksoy] A machine's samples from the tic the server's holds began on, that on which the script spawned the faller, all of them if it never did.
export function sinceHeld(server, samples) {
  const began = server.find((s) => s.sprite.ZxHoldFaller);
  return began ? samples.filter((s) => s.ms >= began.ms) : samples;
}

// [Doruk-Aksoy] The longest run of samples a class kept one sprite and one spot for.
export function longestRest(samples, cls) {
  let best = 0, run = 0, was = null;
  for (const s of samples) {
    const now = `${s.sprite[cls]} ${s.at[cls]}`;
    run = now === was ? run + 1 : 1;
    was = now;
    best = Math.max(best, run);
  }
  return best;
}

const record = async (machines, tics) => Promise.all(machines.map(async (m) => samplesOf(await repliesEachTic(m.c, tics, [["world.actors", { limit: 100000, all: true }]]))));

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c, { slack, late = slack, jitter } = config, faults = [], lags = [];
  await cap.waitTics(sc, 35);
  const judge = (machines, all, names) => {
    machines.slice(1).forEach((m, i) => {
      const { lag, faults: off } = drawnFaults(all[0], sinceHeld(all[0], all[i + 1]), names, { slack, late, jitter });
      lags.push(`${who(m)} ${lag} ms behind`);
      faults.push(...off.map((f) => `${who(m)}: ${f}`));
    });
  };

  // [Doruk-Aksoy] Script 1's holds, watched from before them to a second past their end.
  const machines = [set.server, ...set.clients], heard = cap.listen(sc);
  // [Doruk-Aksoy] The player's client runs it, so the pawn it names is a player's.
  const watched = record(machines, 25 + HOLD + 70 + 40);
  await cap.exec(set.clients[0].c, "puke 1", { quietMs: 60 });
  const all = await watched;
  heard.off();
  const { said } = readSaid(heard.text());
  for (const [what, want] of Object.entries(ANSWERS)) if (said[what]?.[0] !== want) faults.push(`the server: ${what} read ${said[what]?.[0]}, not ${want}`);
  judge(machines, all, DRAWN);
  machines.forEach((m, i) => {
    const rest = longestRest(all[i], classOf("walker"));
    if (rest < HOLD - late || rest > HOLD + 2 * late) faults.push(`${who(m)}: the walker rested ${rest} tics, not ${HOLD}`);
    const balls = all[i].at(-1).balls;
    if (balls !== 4) faults.push(`${who(m)}: it holds ${balls} shots, not one of each attack held and two of the actor sent on`);
  });

  // [Doruk-Aksoy] A player who joins during holds without end, then their release.
  await cap.exec(sc, "puke 7", { quietMs: 100 });
  await cap.waitTics(sc, 10);
  const joiner = await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 35);
  const everyone = [set.server, ...set.clients];
  const asked = everyone.slice(1).map((m) => [m, cap.listen(m.c)]);
  await cap.exec(sc, "puke 10", { quietMs: 60 });
  await cap.waitTics(sc, 20);
  for (const [m, h] of asked) {
    h.off();
    const { said: got, faces } = readSaid(h.text());
    for (const [what, want] of Object.entries({ clientleft: -1, clientfree: 0, clienthold: 0, clientrelease: 0, clientstill: -1 })) if (got[what]?.[0] !== want) faults.push(`${who(m)}: ${what} read ${got[what]?.[0]}, not ${want}`);
    if (faces.clientface !== "SARG H") faults.push(`${who(m)}: the demon's pain picture is ${faces.clientface}, not SARG H`);
  }
  const releasing = record(everyone, 110);
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 8", { quietMs: 60 });
  const after = await releasing;
  judge(everyone, after, ["ruler", ...LATE]);
  const joined = after[everyone.indexOf(joiner)] || after.at(-1);
  if (joined[0].sprite.Demon !== "SARGH") faults.push(`${who(joiner)}: the held demon shows ${joined[0].sprite.Demon}, not its pose SARGH`);
  if (joined.at(-1).sprite.Demon === "SARGH") faults.push(`${who(joiner)}: the released demon still shows SARGH`);
  const r = result(label, faults, "every client drew each held actor as the server did, through its hold and after, and a player who joined during one saw it held and then let go");
  return { ...r, line: `${r.line} (${lags.join(", ")})` };
}

const NET = { fua_snap_nolegacy: 3, sv_nomonsters: 0 };
export const CONFIGS = onSnapshots([
  { name: "snap3", players: 1, observers: 1, serverCvars: NET, slack: 4, jitter: 1 },
  { name: "snap3ping100", players: 1, observers: 1, lag: "100,100", serverCvars: NET, slack: 5, jitter: 2 },
  { name: "snap3loss5", players: 1, observers: 1, lag: "100,100", loss: "5,5", serverCvars: NET, slack: 5, late: 28, jitter: 2 },
]);

runScenarioIfMain(import.meta.url, () => ({ name: "netactorhold", wad: buildPk3(STARTS), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
