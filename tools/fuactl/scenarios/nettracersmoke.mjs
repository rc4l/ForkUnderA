// [Kaori-Chani] Eight RevenantTracers fired east from their own lanes on consecutive tics: exit 0
// when each client's own smoke lies on the same tracers as the server's, about as much and on the
// same tics, since A_Tracer smokes, and on the server steers, one tic in four (B.44).
//
// usage:  node scenarios/nettracersmoke.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const TRACER = "RevenantTracer";
// [Kaori-Chani] RevenantTracerSmoke's replacement, standing on its machine's clock well past
// the last read, a client's running half again a dilating server's, so every read holds all.
export const SMOKE = "ZxTracerSmoke", SMOKE_LIFE = 3500;
export const MAP_SPOT = 9001, SPOT_TID = 101, SPOT_X = 64, SPOT_HEIGHT = 32;
export const LANES = 8, LANE_Y = 96, LANE_GAP = 64, WALL_X = 2048, ROOM_Y = 768;
// [Kaori-Chani] RevenantTracer's speed, which ACS's SpawnProjectile takes in eighths.
export const SPEED = 10;
// [Kaori-Chani] How far off a lane's line, or past its ends, a puff may stand.
export const PATH_SLACK = 16;
// [Kaori-Chani] The fewest lanes of each phase, smoked and plain, the server's volley must give,
// as +RANDOMIZE shortens a tracer's first state by a random tic, whatever tic it was fired on.
export const MIN_PHASE = 1;
// [Kaori-Chani] How far a client's puffs' median may sit from the server's, half a call's travel.
export const POS_SLACK = 15;
// [Kaori-Chani] Tics from the puke to the server's read of its tracers, then to the smoke's read,
// once the last tracer has crossed the room and burst.
export const ID_TICS = 60, READ_TICS = 260;
// [Kaori-Chani] The puke's longest wait, as a draw log's lines keep the console from going quiet.
export const PUKE_MS = 300;
// [Kaori-Chani] A server stall each second past the catch-up cap, whose drop dilates game time by
// about a quarter, as the runner's server's did, which a mirror must keep the rate of.
export const STALL_MS = 500;

export const laneY = (i) => LANE_Y + (i * LANE_GAP);

export const DECORATE = `
Actor ${SMOKE} replaces RevenantTracerSmoke
{
  +NOBLOCKMAP
  +NOGRAVITY
  +NOTELEPORT
  RenderStyle Translucent
  Alpha 0.5
  States
  {
  Spawn:
    PUFF A 1
    PUFF A ${SMOKE_LIFE} A_Stop
    Stop
  }
}
`;

export const STRINGS = [TRACER];

const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
const fire = (i) => [...push(SPOT_TID + i, STRINGS.indexOf(TRACER), 0, SPEED * 8, 0, 0, 0),
  PCD.SPAWNPROJECTILE];

// [Kaori-Chani] Puked on the server: a tracer from each lane's spot, a tic apart, so their phases
// against the tic in four differ.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...Array.from({ length: LANES }, (_, i) => [...fire(i), PCD.DELAYDIRECT, 1]).flat(),
      PCD.TERMINATE] },
];

export function buildTracerMap() {
  const m = new UdmfMap();
  m.room(0, 0, WALL_X, ROOM_Y, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 704, angle: 0, type: 1 });
  addPlayerStarts(m, [[512, 704], [768, 704], [1024, 704]]);
  for (let i = 0; i < LANES; ++i)
    m.thing({ x: SPOT_X, y: laneY(i), height: SPOT_HEIGHT, angle: 0, type: MAP_SPOT,
      id: SPOT_TID + i });
  return m;
}

export function buildTracerPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildTracerMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The lane whose line a row stands on, its spot to the wall with the slack, else -1.
export function laneOf(r) {
  if ((r.x < SPOT_X - PATH_SLACK) || (r.x > WALL_X + PATH_SLACK)) return -1;
  const i = Math.round((r.y - LANE_Y) / LANE_GAP);
  return ((i >= 0) && (i < LANES) && (Math.abs(r.y - laneY(i)) <= PATH_SLACK)) ? i : -1;
}

// [Kaori-Chani] The server's tracers' net ids by lane, 0 where none flew.
export function tracerIds(rows) {
  const ids = Array(LANES).fill(0);
  for (const r of rows || []) {
    const i = (r.c === TRACER) && r.netid ? laneOf(r) : -1;
    if (i >= 0) ids[i] = r.netid;
  }
  return ids;
}

// [Kaori-Chani] One machine's own smoke: each lane's puffs' x, those off every lane and where they
// stand, and the smoke mirrors, which a client's count leaves out.
export function laneSmoke(rows) {
  const smoke = { xs: Array.from({ length: LANES }, () => []), off: 0, offAt: [], mirrors: 0 };
  for (const r of rows || []) {
    if (r.c !== SMOKE) continue;
    if (r.mirror) {
      smoke.mirrors += 1;
      continue;
    }
    const i = laneOf(r);
    if (i >= 0) smoke.xs[i].push(r.x);
    else {
      smoke.off += 1;
      smoke.offAt.push(`${Math.round(r.x)},${Math.round(r.y)}`);
    }
  }
  return smoke;
}

const median = (v) => {
  const s = [...v].sort((a, b) => a - b), h = Math.floor(s.length / 2);
  if (!s.length) return 0;
  return (s.length % 2) ? s[h] : (s[h - 1] + s[h]) / 2;
};

// [Kaori-Chani] The median distance from each of a client's puffs to the server's nearest in the
// lane, a phase of two tics off showing as half a call's travel.
export function puffOffset(clientXs, serverXs) {
  if (!clientXs.length || !serverXs.length) return 0;
  return median(clientXs.map((x) => Math.min(...serverXs.map((s) => Math.abs(s - x)))));
}

const lane = (i, ids) => `lane ${i} (${TRACER} ${ids[i]})`;

// [Kaori-Chani] Where a machine's smoke off every lane stands, x,y, the first OFF_SHOWN of them.
export const OFF_SHOWN = 4;
export function offText(smoke) {
  const at = smoke.offAt || [];
  if (!at.length) return "";
  return ` (at ${at.slice(0, OFF_SHOWN).join("; ")}${(at.length > OFF_SHOWN) ? "; ..." : ""})`;
}

// [Kaori-Chani] The tracer rows of the server's read, for a short count: how many, how many with a
// net id and how many on a lane, and the read's server tic and tics after the puke where given.
export function tracerRowsText(rows, read = null) {
  const t = (rows || []).filter((r) => r.c === TRACER);
  return `${t.length} ${TRACER} rows read, ${t.filter((r) => r.netid).length} with a net id, `
    + `${t.filter((r) => laneOf(r) >= 0).length} on a lane`
    + (read ? `, read at tic ${read.tic}, ${read.tic - read.puke} after the puke` : "");
}

// [Kaori-Chani] The server's faults: smoke off every lane, or a volley whose flown lanes, those
// with a tracer at the read, gave fewer than MIN_PHASE of either phase to tell a client's apart.
export function serverFaults(ids, smoke, rows = [], read = null) {
  const faults = [];
  if (smoke.off) faults.push(`${smoke.off} ${SMOKE} stand off every lane${offText(smoke)}`);
  const flown = ids.filter((id) => id).length;
  const smoked = smoke.xs.filter((xs, i) => ids[i] && xs.length).length;
  if ((smoked < MIN_PHASE) || (flown - smoked < MIN_PHASE))
    faults.push(`its volley flew ${flown} and smoked ${smoked} of ${LANES} lanes, short of `
      + `${MIN_PHASE} of each phase (${tracerRowsText(rows, read)})`);
  return faults;
}

// [Kaori-Chani] A client's faults in the lanes the server flew: a lane smoked on one side alone,
// puffs not the server's count or a phase off them, or smoke off every lane.
export function clientFaults(client, server, ids) {
  const faults = [];
  if (client.off) faults.push(`${client.off} of its own ${SMOKE} stand off every lane`
    + offText(client));
  for (let i = 0; i < LANES; ++i) {
    if (!ids[i]) continue;
    const s = server.xs[i].length, c = client.xs[i].length;
    if ((s > 0) !== (c > 0)) {
      faults.push(`${lane(i, ids)} smoked ${s} on the server and ${c} here`);
      continue;
    }
    if (c !== s) faults.push(`${lane(i, ids)} smoked ${c} here to the server's ${s}`);
    const off = puffOffset(client.xs[i], server.xs[i]);
    if (off > POS_SLACK)
      faults.push(`${lane(i, ids)}'s puffs sit ${off} from the server's, past ${POS_SLACK}`);
  }
  return faults;
}

// [Kaori-Chani] One machine's lanes for the line: each lane's puff count, the median offset from
// the server's where both smoked, and its smoke mirrors.
export function lanesText(smoke, server = null) {
  return smoke.xs.map((xs, i) => (server && xs.length && server.xs[i].length)
    ? `${xs.length}~${puffOffset(xs, server.xs[i])}` : `${xs.length}`).join("/")
    + (smoke.mirrors ? `, ${smoke.mirrors} ${SMOKE} mirror(s)` : "");
}

// [Kaori-Chani] Each client's name for the lines, a role's clients numbered when it has several.
export function clientNames(clients) {
  return clients.map((m) => {
    const same = clients.filter((o) => o.role === m.role);
    return (same.length > 1) ? `${who(m)} ${same.indexOf(m) + 1}` : who(m);
  });
}

// [Kaori-Chani] Whether a config's clients are judged: at level 3 with the snapshot on, which
// --matrix's level over the legacy config is not; legacy keeps the bug, so it is recorded.
export const isJudged = (config) => Number(config?.serverCvars?.fua_snap_nolegacy ?? 0) >= 3
  && Number(config?.serverCvars?.fua_snap ?? 1) !== 0;

// [Kaori-Chani] FUA_JUMPLOG=1 turns on every machine's draw log (fua_snap_debug_jumplog), whose
// tracer lines give each A_Tracer gate, and saves its [jumpdraw] lines, a file a machine.
export const JUMPLOG = process.env.FUA_JUMPLOG === "1";

// [Kaori-Chani] A log's draw lines alone.
export const jumpLines = (text) => String(text || "").split(/\r?\n/)
  .filter((l) => l.includes("[jumpdraw]"));

// [Kaori-Chani] A log's tracer gates on one clock, "server", "mirror" or "level", each its id,
// tic, whether it smoked and the gametic it ran on.
export function tracerGates(text, side) {
  const line = new RegExp(String.raw`\[jumpdraw\] tracer ${side} id (\d+) tic (-?\d+) `
    + String.raw`smoke (\d) gametic (-?\d+)`, "g");
  return [...String(text || "").matchAll(line)].map((m) => ({ id: Number(m[1]),
    tic: Number(m[2]), smoke: Number(m[3]), gametic: Number(m[4]) }));
}

// [Kaori-Chani] The most common step between one tracer's consecutive gate tics, 0 for none.
export function usualStep(gates) {
  const n = new Map();
  for (let k = 1; k < gates.length; ++k) {
    const d = gates[k].tic - gates[k - 1].tic;
    n.set(d, (n.get(d) || 0) + 1);
  }
  return [...n].sort((a, b) => b[1] - a[1] || a[0] - b[0])[0]?.[0] ?? 0;
}

// [Kaori-Chani] Each server tracer's gates on a client against the server's: its smokes and
// gates on each end, and the first step its clock took unlike the server's usual one.
export function tracerClockText(mirror, server, level = []) {
  const ids = [...new Set(server.map((g) => g.id))];
  const per = ids.map((id) => {
    const s = server.filter((g) => g.id === id), c = mirror.filter((g) => g.id === id);
    const step = usualStep(s);
    const k = c.findIndex((g, j) => j > 0 && g.tic - c[j - 1].tic !== step);
    const smokes = (v) => v.filter((g) => g.smoke).length;
    return `${id} ${smokes(c)}/${c.length} vs ${smokes(s)}/${s.length}` + (k > 0
      ? `, stepped ${c[k].tic - c[k - 1].tic} not ${step} to tic ${c[k].tic} `
        + `(gametic ${c[k].gametic})` : "");
  });
  return per.join("; ") + (level.length ? `; ${level.length} on level.time` : "");
}

// [Kaori-Chani] The tracer's two flight states, alternating every 2 tics, and its death's head, as
// a mirror's verdict names them, and how far past the server's last gate a death may be dated.
export const FLIGHT_STATES = [0, 1], FLIGHT_PERIOD = 4, DEATH_HEAD = 2, DEATH_SLACK = 2;

// [Kaori-Chani] A log's record verdicts, each its id, verdict, state, age and newest server tic.
export function recordVerdicts(text) {
  const line = new RegExp(String.raw`\[jumpdraw\] mirror id (\d+) gametic -?\d+ verdict (\w+) `
    + String.raw`state (\d+) age (\d+) newest (-?\d+)`, "g");
  return [...String(text || "").matchAll(line)].map((m) => ({ id: Number(m[1]), verdict: m[2],
    state: Number(m[3]), age: Number(m[4]), newest: Number(m[5]) }));
}

// [Kaori-Chani] A log's mirror steps that ran their state's actions, each its id, state and clock.
export function onceRuns(text) {
  const line = new RegExp(String.raw`\[jumpdraw\] mirror id (\d+) gametic -?\d+ once `
    + String.raw`state (\d+) clock (-?\d+) runs 1`, "g");
  return [...String(text || "").matchAll(line)].map((m) => ({ id: Number(m[1]),
    state: Number(m[2]), clock: Number(m[3]) }));
}

const mod = (a, n) => ((a % n) + n) % n;

// [Kaori-Chani] Each record whose dated entry (newest less age less 1) isn't the server's: a flight
// state's gate at or before its capture by the phase its runs on server gates give, or past the
// server's last gate by up to DEATH_SLACK for a death's head; ids the server never gated pass.
export function stampFaults(verdicts, runs, gates) {
  const tics = new Map();
  for (const g of gates) tics.set(g.id, (tics.get(g.id) || new Set()).add(g.tic));
  const phase = new Map();
  for (const [id, at] of tics) {
    const votes = new Map();
    for (const r of runs.filter((x) => x.id === id && FLIGHT_STATES.includes(x.state)
      && at.has(x.clock))) {
      const k = `${mod(r.clock, FLIGHT_PERIOD)} ${r.state}`;
      votes.set(k, (votes.get(k) || 0) + 1);
    }
    const best = [...votes].sort((a, b) => b[1] - a[1])[0];
    if (best) phase.set(id, best[0].split(" ").map(Number));
  }
  const faults = [];
  for (const v of verdicts.filter((x) => tics.has(x.id))) {
    const at = tics.get(v.id), dated = v.newest - v.age - 1;
    const said = `id ${v.id} ${v.verdict} state ${v.state} age ${v.age} newest ${v.newest} dates `;
    if (FLIGHT_STATES.includes(v.state) && phase.has(v.id)) {
      const [m4, s0] = phase.get(v.id);
      const want = [...at].filter((t) => t <= v.newest - 1
        && (mod(t - m4, FLIGHT_PERIOD) === 0 ? s0 : 1 - s0) === v.state).sort((a, b) => b - a)[0];
      if (want !== undefined && dated !== want)
        faults.push(`${said}${dated}, the server's gate ${want}`);
    } else if (v.state === DEATH_HEAD) {
      const last = Math.max(...at);
      if (!(dated > last && dated <= last + DEATH_SLACK))
        faults.push(`${said}its death ${dated}, the server's last gate ${last}`);
    }
  }
  return faults;
}

// [Kaori-Chani] A log's mirror draw steps in order, each a gate, verdict or run, with its id and
// the gametic its frame ran on.
export function drawSteps(text) {
  const pre = String.raw`\[jumpdraw\] `;
  const gate = new RegExp(pre + String.raw`tracer mirror id (\d+) tic (-?\d+) smoke \d `
    + String.raw`gametic (-?\d+)`);
  const verdict = new RegExp(pre + String.raw`mirror id (\d+) gametic (-?\d+) verdict (\w+) `
    + String.raw`state (\d+) age (\d+) newest (-?\d+)`);
  const once = new RegExp(pre + String.raw`mirror id (\d+) gametic (-?\d+) once state (\d+) `
    + String.raw`clock (-?\d+) runs \d`);
  const replay = new RegExp(pre + String.raw`mirror id (\d+) gametic (-?\d+) spawn replay (\d+)`);
  const steps = [];
  for (const l of String(text || "").split(/\r?\n/)) {
    let m;
    if ((m = gate.exec(l))) steps.push({ kind: "gate", id: +m[1], tic: +m[2], gametic: +m[3] });
    else if ((m = verdict.exec(l))) steps.push({ kind: "verdict", id: +m[1], gametic: +m[2],
      verdict: m[3], state: +m[4], age: +m[5], newest: +m[6] });
    else if ((m = once.exec(l))) steps.push({ kind: "once", id: +m[1], gametic: +m[2],
      state: +m[3], clock: +m[4] });
    else if ((m = replay.exec(l))) steps.push({ kind: "replay", id: +m[1], gametic: +m[2],
      tics: +m[3] });
  }
  return steps;
}

// [Kaori-Chani] Each verdict setting a mirror's death's head, its index in the steps and the run
// that set the head, before the id's next verdict and in the same frame (c44d13b).
export function deathSets(steps) {
  const sets = [];
  steps.forEach((s, k) => {
    if (s.kind !== "verdict" || s.state < DEATH_HEAD) return;
    const next = steps.findIndex((x, j) => j > k && x.kind === "verdict" && x.id === s.id);
    const set = steps.slice(k + 1, next < 0 ? steps.length : next).find((x) => x.kind === "once"
      && x.id === s.id && x.gametic === s.gametic && x.state === DEATH_HEAD);
    if (set) sets.push({ k, s, set });
  });
  return sets;
}

// [Kaori-Chani] Each flight gate a mirror ran, since its last verdict, in the frame of a verdict
// setting its death's head, at or past the tic it sets the head on, which the server had left
// flight by: a death record's walk run on past its head (c44d13).
export function walkFaults(steps) {
  const faults = [];
  for (const { k, s, set } of deathSets(steps)) {
    const from = steps.findLastIndex((x, j) => j < k && x.kind === "verdict" && x.id === s.id);
    for (const g of steps.slice(from + 1, k))
      if (g.kind === "gate" && g.id === s.id && g.gametic === s.gametic && g.tic >= set.clock)
        faults.push(`id ${s.id} gate ${g.tic} past its head at ${set.clock}`
          + ` (gametic ${s.gametic})`);
  }
  return faults;
}

// [Kaori-Chani] Each death's head a mirror set before its newest flight record's tic, the floor
// c44d11 sets it no earlier than, as that record showed the actor still in flight (c44d13b).
export function floorFaults(steps) {
  const faults = [];
  for (const { k, s, set } of deathSets(steps)) {
    const flight = steps.findLast((x, j) => j < k && x.kind === "verdict" && x.id === s.id
      && FLIGHT_STATES.includes(x.state));
    if (flight && set.clock < flight.newest)
      faults.push(`id ${s.id} head at ${set.clock} under its flight record at ${flight.newest}`);
  }
  return faults;
}

// [Kaori-Chani] Each spawn replay whose run of a flight state, in its frame before the id's next
// verdict, is off the server's gates, which take state 1 then 0 in turn from the first (c44d14).
export function replayFaults(steps, gates) {
  const faults = [];
  steps.forEach((r, k) => {
    if (r.kind !== "replay") return;
    const at = gates.filter((g) => g.id === r.id).map((g) => g.tic).sort((a, b) => a - b);
    if (!at.length) return;
    const next = steps.findIndex((x, j) => j > k && x.kind === "verdict" && x.id === r.id);
    const off = steps.slice(k + 1, next < 0 ? steps.length : next).find((x) => x.kind === "once"
      && x.id === r.id && x.gametic === r.gametic && FLIGHT_STATES.includes(x.state)
      && (at.indexOf(x.clock) < 0 || 1 - (at.indexOf(x.clock) % 2) !== x.state));
    if (off) faults.push(`id ${r.id} replayed state ${off.state} at ${off.clock}, the server's `
      + `first gate ${at[0]}`);
  });
  return faults;
}

// [Kaori-Chani] Each death's head a mirror set off the server's, past its last flight gate by up
// to DEATH_SLACK as stampFaults dates a death record's entry; ids never gated pass (c44d15).
export function headFaults(steps, gates) {
  const last = new Map();
  for (const g of gates) last.set(g.id, Math.max(last.get(g.id) ?? -Infinity, g.tic));
  const faults = [];
  for (const { s, set } of deathSets(steps)) {
    const l = last.get(s.id);
    if (l !== undefined && !(set.clock > l && set.clock <= l + DEATH_SLACK))
      faults.push(`id ${s.id} head at ${set.clock}, the server's last gate ${l}`);
  }
  return faults;
}

// [Kaori-Chani] A client's faults of one kind as one fault line, the count and the first three.
export const faultsText = (faults, what) => (faults.length ? [`${faults.length} ${what}: `
  + `${faults.slice(0, 3).join("; ")}${faults.length > 3 ? "; ..." : ""}`] : []);

// [Kaori-Chani] A client's stamp faults as one fault line, the count and the first three.
export const stampText = (faults) => (faults.length ? [`${faults.length} records dated off the `
  + `server's entries: ${faults.slice(0, 3).join("; ")}${faults.length > 3 ? "; ..." : ""}`] : []);

// [Kaori-Chani] Each machine's log length as its draw log is turned on.
async function jumpLogOn(machines) {
  const from = new Map(machines.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of machines) await cap.exec(m.c, "fua_snap_debug_jumplog 1", { quietMs: 120 });
  return from;
}

// [Kaori-Chani] Each machine's draw lines since jumpLogOn, as "name file" for the result line.
function saveJumpLogs(machines, names, label, from) {
  return machines.map((m, i) => {
    const file = path.join(os.tmpdir(),
      `fua-nettracersmoke-${label.replace(/\W+/g, "-")}-${i}.log`).replace(/\\/g, "/");
    fs.writeFileSync(file, `${jumpLines(readEngineLog(m.inst).slice(from.get(m))).join("\n")}\n`);
    return `${names[i]} ${file}`;
  });
}

export async function judgeNetplay(set, label, ctx) {
  const sc = set.server.c;
  const machines = [set.server, ...set.clients];
  const judged = isJudged(ctx?.config);
  // [Kaori-Chani] A judged config's draw log is always on, as its records' stamps are judged.
  const logFrom = (JUMPLOG || judged) ? await jumpLogOn(machines) : null;
  const puke = cap.ticOf(await sc.rpc("sim.tic", {}));
  await cap.exec(sc, "puke 1", { quietMs: 100, maxMs: PUKE_MS });
  await cap.waitTics(sc, ID_TICS);
  const read = { puke, tic: cap.ticOf(await sc.rpc("sim.tic", {})) };
  const idRows = await actorRows(sc, { all: true });
  const ids = tracerIds(idRows);
  await cap.waitTics(sc, READ_TICS - ID_TICS);
  const smoke = new Map();
  for (const m of set.clients) smoke.set(m, laneSmoke(await actorRows(m.c, { all: true })));
  const server = laneSmoke(await actorRows(sc, { all: true }));
  const names = clientNames(set.clients);
  const faults = serverFaults(ids, server, idRows, read)
    .map((f) => `${who(set.server)}: ${f}`);
  if (judged)
    set.clients.forEach((m, i) => faults.push(...clientFaults(smoke.get(m), server, ids)
      .map((f) => `${names[i]}: ${f}`)));
  const logOf = (m) => readEngineLog(m.inst).slice(logFrom.get(m));
  if (judged) {
    const gates = tracerGates(logOf(set.server), "server");
    set.clients.forEach((m, i) => faults.push(...stampText(stampFaults(recordVerdicts(logOf(m)),
      onceRuns(logOf(m)), gates)).map((f) => `${names[i]}: ${f}`)));
    set.clients.forEach((m, i) => faults.push(...faultsText(walkFaults(drawSteps(logOf(m))),
      "flight gates run past a death's head").map((f) => `${names[i]}: ${f}`)));
    set.clients.forEach((m, i) => faults.push(...faultsText(floorFaults(drawSteps(logOf(m))),
      "deaths' heads set under a flight record").map((f) => `${names[i]}: ${f}`)));
    set.clients.forEach((m, i) => faults.push(...faultsText(replayFaults(drawSteps(logOf(m)),
      gates), "spawn replays off the server's gates").map((f) => `${names[i]}: ${f}`)));
    set.clients.forEach((m, i) => faults.push(...faultsText(headFaults(drawSteps(logOf(m)),
      gates), "deaths' heads set off the server's").map((f) => `${names[i]}: ${f}`)));
  }
  const named = set.clients.map((m, i) => `${names[i]} ${lanesText(smoke.get(m), server)}`);
  let logs = "";
  if (JUMPLOG) {
    const gates = tracerGates(logOf(set.server), "server");
    const clocks = set.clients.map((m, i) => `${names[i]} ${tracerClockText(
      tracerGates(logOf(m), "mirror"), gates, tracerGates(logOf(m), "level"))}`);
    const files = saveJumpLogs(machines, [who(set.server), ...names], label, logFrom);
    logs = `; tracer gates (id smokes/gates here vs the server's): ${clocks.join(" | ")}`
      + `; draw logs: ${files.join(", ")}`;
  }
  const r = result(label, faults, `the server flew ${ids.filter((id) => id).length} and smoked `
    + `${server.xs.filter((xs, i) => ids[i] && xs.length).length} of ${LANES} lanes`
    + (judged ? ", and each client smoked the same, on the same tics, its records dated where "
      + "the server's entries were" : ""));
  return { ...r, line: `${r.line}; puffs by lane (count~offset): the server ${lanesText(server)}; `
    + `${named.join("; ")}${judged ? "" : " (recorded)"}${logs}` };
}

// [Kaori-Chani] Legacy as the control, recorded, then level 3 and level 3 under a dilating server,
// judged, each with two observers, so the old clock's even-or-odd offset falls odd on some client.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 2, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 2,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3stall", players: 1, observers: 2,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3,
      fua_debug_server_stall_ms: STALL_MS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "nettracersmoke", wad: buildTracerPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
