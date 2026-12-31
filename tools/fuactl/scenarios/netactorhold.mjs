// [Doruk-Aksoy] fua_HoldActor (features/actor-hold) on a snapshot server at level 3: exit 0 when each client, with lag and loss too, draws every held actor as the server does through its hold and after it, poses, deaths and attacks
// [Doruk-Aksoy] included, a held walker rests where the server has it, a player who joins during a hold sees it held and then let go, and a client's own call on a server's actor changes nothing.
//
// usage:  node scenarios/netactorhold.mjs [port]
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, readEngineLog } from "../src/netplay.mjs";
import { actorRows, onSnapshots, repliesEachTic, result, who } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import { serverReport } from "./netdeathloss.mjs";
import { ANSWERS, CELLS, HOLD, SHOTS, buildPk3, readSaid } from "./actorhold.mjs";

const TIC_MS = 1000 / 35;
// [Doruk-Aksoy] The most a client's picture may lead the server's, as its mirrors' clock runs up to 4 tics past the newest snapshot, the most it may trail, under half of the clocks' 20 tic round so no other round fits, and how finely that is searched.
const MAX_LEAD_MS = 200, MAX_LAG_MS = 250, LAG_STEP_MS = 5;
// [Doruk-Aksoy] The end of a phase, by the clock as a busy machine skips samples, that is right even where loss brought a change late.
const SETTLED_MS = 1000;
export const STARTS = [[256, 256], [128, 128], [384, 128], [128, 384]];
export const DRAWN = ["ruler", "long", "shorter", "forever", "walker", "shooter", "posed", "pain", "killed", "caco", "demon", "latepain", "nopain", "keeps", "state", "soul", "sleeper", "wound", "reheld", "half", "freehalf"];
export const LATE = ["long", "demon", "walker"];
// [Doruk-Aksoy] The most tics a held shot's Death may differ from its free twin's on a client, whose far mirrors take turns advancing.
const MAX_DEATH_OFF = 3;
// [Kaori-Chani] The tics of the shortest hold, the shorter actor's.
const SHORTEST = 15;
// [Kaori-Chani] The lengths of the link cuts laid over it, in tics.
export const CUT_HOLDS = [32, 36, 40, 44, 48];
const classOf = (name) => { const c = CELLS.find((x) => x.name === name); return name === "demon" ? "Demon" : c.cls; };
const BALL = "ZxHoldBall";

// [Doruk-Aksoy] A machine's samples as { tic, ms, sprites by class, spots by class, balls }.
export function samplesOf(replies) {
  return replies.map(({ tic, ms, replies: [world] }) => {
    const rows = world?.actors || [];
    return { tic, ms, sprite: Object.fromEntries(rows.map((r) => [r.c, r.sprite])), at: Object.fromEntries(rows.map((r) => [r.c, [r.x, r.y]])), balls: rows.filter((r) => r.c === BALL).length };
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
  const { lag } = bestLag(server, client, classes), off = offAt(server, client, classes, lag, jitter), end = offAt(server, client.filter((s) => s.ms > client.at(-1).ms - SETTLED_MS), classes, lag, jitter);
  return { lag, faults: names.filter((n) => off[classOf(n)] > late || end[classOf(n)] > slack).map((n) => `it drew the ${n} actor otherwise than the server did for ${off[classOf(n)]} of ${client.length} tics (${firstOff(server, client, classOf(n), lag, jitter)})`) };
}

// [Doruk-Aksoy] A machine's samples from the tic the server's holds began on, that on which the script spawned the faller, all of them if it never did.
export function sinceHeld(server, samples) {
  const began = server.find((s) => s.sprite.ZxHoldFaller);
  return began ? samples.filter((s) => s.ms >= began.ms) : samples;
}

// [Doruk-Aksoy] The longest a class kept one sprite and one spot for, in its machine's own tics and by the clock, as a machine that hitches skips samples and then runs tics faster.
export function longestRest(samples, cls) {
  const best = { tics: 0, ms: 0 };
  let since = null, was = null;
  for (const s of samples) {
    const now = `${s.sprite[cls]} ${s.at[cls]}`;
    if (now !== was) since = s;
    was = now;
    best.tics = Math.max(best.tics, s.tic - since.tic);
    best.ms = Math.max(best.ms, s.ms - since.ms);
  }
  return best;
}

// [Doruk-Aksoy] Whether the server's held walker rested its hold to `most` tics, and each client's as long by the clock as the server's; one line per machine it isn't so on.
export function restFaults(rests, names, most) {
  const tics = (r) => Math.round(r.ms / TIC_MS), [server, ...clients] = rests, faults = [];
  if (Math.abs(server.tics - HOLD) > 2) faults.push(`${names[0]}: the walker rested ${server.tics} tics, not ${HOLD}`);
  clients.forEach((r, i) => { if (Math.abs(tics(r) - tics(server)) > most) faults.push(`${names[i + 1]}: the walker rested ${tics(r)} tics by the clock, not the server's ${tics(server)}`); });
  return faults;
}

// [Doruk-Aksoy] How many samples a client draws each held shot's Death otherwise than that of the shot never held, which hits on the same tic and whose news is lost with it.
export function deathsOff(samples) {
  const dying = (sprite) => /^BAL1[CDE]$/.test(sprite || "");
  return Object.fromEntries(Object.entries(SHOTS).map(([name, free]) => {
    const pairs = samples.map((s) => [s.sprite[classOf(name)], s.sprite[classOf(free)]]);
    // [Doruk-Aksoy] A free shot not seen dying leaves nothing to judge by, which counts as wholly off.
    if (!pairs.some(([, never]) => dying(never))) return [name, samples.length];
    return [name, pairs.filter(([held, never]) => held !== never && (dying(held) || dying(never))).length];
  }));
}

// [Doruk-Aksoy] Runs script 1 from a client, asking again where a lossy link took the request.
export async function begin(client, server, heard, { exec = cap.exec, waitTics = cap.waitTics, asks = 6, patience = 45 } = {}) {
  for (let ask = 0; ask < asks; ask++) {
    await exec(client, "puke 1", { quietMs: 5 });
    for (let t = 0; t < patience; t += 2) {
      if (/zxbegan/.test(heard.text())) return true;
      await waitTics(server, 2);
    }
  }
  return false;
}

// [Doruk-Aksoy] What script 12's actors leave on a client: none by the one held until it was removed, whose last frames the server never ran, and one by each of the others.
export const CRUMBS = [["held until it was removed", 0], ["held and let go", 1], ["never held", 1]];
export function crumbFaults(rows) {
  return CRUMBS.flatMap(([what, want], i) => {
    const got = (rows || []).filter((r) => r.c === `ZxHoldMark${i}`).length;
    return got === want ? [] : [`the actor ${what} left ${got} of its last frame's effects, not ${want}`];
  });
}

// [Doruk-Aksoy] What a server's log says its reference check found wrong after its acks, where what it takes a client to hold, and since when, isn't what that client was told.
export function referenceFaults(log) {
  const lines = [...String(log ?? "").matchAll(/reference check: (\d+) in flight, (\d+) DIFFER \| (\d+) at rest, (\d+) DIFFER/g)].map((m) => m.slice(1).map(Number));
  const [flying, flyingOff, resting, restingOff] = [0, 1, 2, 3].map((i) => lines.reduce((sum, l) => sum + l[i], 0));
  if (!flying || !resting) return ["its reference check never ran"];
  return flyingOff + restingOff ? [`it took a client to hold otherwise than told for ${flyingOff} of ${flying} records in flight and ${restingOff} of ${resting} at rest`] : [];
}

// [Kaori-Chani] Loses the server's snapshots and acks for `tics`, `after` tics from now, and returns
// the first tic lost on the clock the samples are read by.
async function cutLink(sc, tics, after) {
  const now = await sc.rpc("sim.tic", {});
  await cap.exec(sc, `fua_snap_debug_cutfrom ${Number(now.leveltime) + after}; fua_snap_debug_cut ${tics}`,
    { quietMs: 5 });
  return cap.ticOf(now) + after;
}

// [Kaori-Chani] The picture the server's shorter actor showed on the first tic past a cut.
export function shownPast(server, end) {
  return server.find((s) => s.tic >= end)?.sprite[classOf("shorter")] ?? "nothing";
}

// [Kaori-Chani] The fault of a cut that let some of the shortest hold through, which then tested nothing.
export function cutMissed(server, from, tics) {
  const began = server.find((s) => s.sprite.ZxHoldFaller)?.tic;
  return began >= from && began + SHORTEST < from + tics ? []
    : [`the link cut, tics ${from} to ${from + tics}, missed the hold begun at ${began}: run it again`];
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
  // [Doruk-Aksoy] The player's client runs it, so the pawn it names is a player's, and it holds 25 tics after it began.
  if (!await begin(set.clients[0].c, sc, heard)) return result(label, ["the server never ran the holds a client asked for"], "");
  const recording = record(machines, 25 + HOLD + 70 + 30);
  // [Kaori-Chani] A link cut over the whole of the shortest hold, which begins at the script's 25th tic,
  // so a client hears of neither its beginning nor its end but after both.
  const cutFrom = config.cutHolds ? await cutLink(sc, config.cutHolds, 14) : null;
  const all = await recording;
  if (config.cutHolds) {
    faults.push(...cutMissed(all[0], cutFrom, config.cutHolds));
    lags.push(`the shorter actor showed ${shownPast(all[0], cutFrom + config.cutHolds)} as the cut ended`);
  }
  heard.off();
  const { said } = readSaid(heard.text());
  for (const [what, want] of Object.entries(ANSWERS)) if (said[what]?.[0] !== want) faults.push(`the server: ${what} read ${said[what]?.[0]}, not ${want}`);
  judge(machines, all, DRAWN);
  faults.push(...restFaults(all.map((s) => longestRest(s, classOf("walker"))), machines.map(who), late));
  // [Doruk-Aksoy] Random loss may take one shot's news and leave the other's.
  if (!config.loss && !config.cutHolds) machines.slice(1).forEach((m, i) => {
    const off = deathsOff(all[i + 1]);
    lags.push(`${who(m)}'s held shots died ${Object.values(off).join(", ")} tics off`);
    faults.push(...Object.entries(off).filter(([, n]) => n > MAX_DEATH_OFF).map(([name, n]) => `${who(m)}: it drew the ${name}'s Death otherwise than the shot's never held for ${n} tics`));
  });
  machines.forEach((m, i) => {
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
  // [Doruk-Aksoy] A link cut as the release goes out has it told late, by a record sent again.
  if (config.cut) await cap.exec(sc, `fua_snap_debug_cutfrom ${Number((await sc.rpc("sim.tic", {})).leveltime)}; fua_snap_debug_cut ${config.cut}`, { quietMs: 5 });
  await cap.exec(sc, "puke 8", { quietMs: 60 });
  const after = await releasing;
  judge(everyone, after, ["ruler", ...LATE]);
  const joined = after[everyone.indexOf(joiner)] || after.at(-1);
  if (joined[0].sprite.Demon !== "SARGH") faults.push(`${who(joiner)}: the held demon shows ${joined[0].sprite.Demon}, not its pose SARGH`);
  if (joined.at(-1).sprite.Demon === "SARGH") faults.push(`${who(joiner)}: the released demon still shows SARGH`);

  // [Doruk-Aksoy] The last frames of an actor that leaves, which a client runs by itself.
  const crumbs = cap.listen(sc);
  await cap.exec(sc, "puke 12", { quietMs: 60 });
  await cap.waitTics(sc, 110);
  crumbs.off();
  const { said: crumbSaid } = readSaid(crumbs.text());
  for (const [what, want] of Object.entries({ crumbheld: 1, crumbsleft: 0 })) if (crumbSaid[what]?.[0] !== want) faults.push(`the server: ${what} read ${crumbSaid[what]?.[0]}, not ${want}`);
  for (const m of everyone.slice(1)) faults.push(...crumbFaults(await actorRows(m.c, { all: true })).map((f) => `${who(m)}: ${f}`));
  if (config.serverCvars.fua_snap_debug_refcheck) {
    await serverReport(set);
    // [Doruk-Aksoy] The report's later lines, the check's among them, follow the one waited for.
    await cap.waitTics(sc, 5);
    faults.push(...referenceFaults(readEngineLog(set.server.inst)).map((f) => `the server: ${f}`));
  }
  const r = result(label, faults, "every client drew each held actor as the server did, through its hold and after, and a player who joined during one saw it held and then let go");
  return { ...r, line: `${r.line} (${lags.join(", ")})` };
}

const NET = { fua_snap_nolegacy: 3, sv_nomonsters: 0 };
// [Doruk-Aksoy] Lost records are what the server's reference check is for.
const LOSSY = { ...NET, fua_snap_debug_refcheck: 1 };
export const CONFIGS = onSnapshots([
  { name: "snap3", players: 1, observers: 1, serverCvars: NET, slack: 5, jitter: 1 },
  { name: "snap3ping100", players: 1, observers: 1, lag: "100,100", serverCvars: NET, slack: 5, jitter: 2 },
  { name: "snap3loss5", players: 1, observers: 1, lag: "100,100", loss: "5,5", serverCvars: LOSSY, slack: 5, late: 28, jitter: 2 },
  { name: "snap3cut", players: 1, observers: 1, lag: "100,100", serverCvars: LOSSY, cut: 12, slack: 5, late: 34, jitter: 1 },
  // [Kaori-Chani] A client told of a hold only once it is over, in the state it was last told or another. The
  // cuts end 4 tics apart, so over the clock's 20-tic round one ends in each of its four 5-tic states.
  ...CUT_HOLDS.map((cutHolds) => ({ name: `snap3cutholds${cutHolds}`, players: 1, observers: 1, lag: "100,100",
    serverCvars: LOSSY, cutHolds, slack: 5, late: 60, jitter: 2 })),
  // [Doruk-Aksoy] The datagram a death first goes out in is lost, so its event comes ahead of the record that ends the hold.
  { name: "snap3deathloss", players: 1, observers: 1, lag: "200,200", serverCvars: { ...NET, fua_snap_debug_deathloss: 1 }, slack: 5, late: 9, jitter: 2 },
]);

runScenarioIfMain(import.meta.url, () => ({ name: "netactorhold", wad: buildPk3(STARTS), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
