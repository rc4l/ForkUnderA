// [rc4l] A cooperative game with friendly fire where one player fires a pistol at another strafing across its aim while an observer watches beside it: exit 0 when, shot for shot, the server's unlagged put the target within OFFSET_BAR units of where the shooter's client held it, and the observer holds the target's health as the server does, on loopback and at 100 ms of ping.
// [Kaori-Chani] On the legacy commands and at level 3, inline and on the game thread, with a
// jittered link whose move commands land two to a tic, and with another player who stops and starts
// away from the shots, held to the same bar: one shot rewinds every player by one value.
//
// usage:  node scenarios/unlaggedhit.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";
import { LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [rc4l] Map units a shot's target may sit apart between the server's rewind and the shooter's client; set from the measured baseline.
export const OFFSET_BAR = 2;
// [rc4l] Shots each side may count apart and still be matched one by one.
export const COUNT_SLACK = 2;

// [Kaori-Chani] The room's depth, and the second mover's start, whose strafes never near the shots.
export const ROOM_DEPTH = 1920, STROLLER_Y = 1408;

// [rc4l] A long room: the shooter's start facing east at the target's, which faces back, and the observer's beside the shooter out of the line of fire.
export function buildUnlaggedHitWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, ROOM_DEPTH, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 192, y: 512, angle: 0, type: 1 });
  m.thing({ x: 576, y: 512, angle: 180, type: 2 });
  m.thing({ x: 576, y: STROLLER_Y, angle: 180, type: 3 });
  m.thing({ x: 192, y: 256, angle: 0, type: 4 });
  return wad(mapLumps("MAP01", m));
}

const median = (xs) => { const s = [...xs].sort((a, b) => a - b); return s.length ? s[Math.floor(s.length / 2)] : NaN; };
const quantile = (xs, q) => { const s = [...xs].sort((a, b) => a - b); return s.length ? s[Math.min(s.length - 1, Math.floor(q * s.length))] : NaN; };

// [rc4l] Each shot matched by number: the target's distance between the server's rewound place and the shooter's client's, and between its present place and the client's.
export function shotOffsets(serverReport, clientReport, target) {
  const byN = new Map((clientReport?.shots || []).map((s) => [s.n, s]));
  const out = [];
  for (const s of serverReport?.shots || []) {
    const c = byN.get(s.n);
    const a = (s.players || []).find((p) => p.p === target), b = (c?.players || []).find((p) => p.p === target);
    if (!a || !b) continue;
    out.push({ n: s.n, rewound: Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z), present: Math.hypot(a.px - b.x, a.py - b.y, a.pz - b.z), back: s.tic - (s.drawn ?? s.rewind), hit: s.hit === target });
  }
  return out;
}

// [rc4l] The verdict from the matched shots, each side's shot count and whether the observer agrees with the server on the target's health.
// [Kaori-Chani] And the second mover's shots, held to the same bar, as is each player's p90, except
// by the control, legacy, which has one value for every player;
// `extra` is what the machines themselves got wrong, and `drawn` the
// shooter's fua_csnap_drawn line.
export function judgeUnlagged(label, { offsets, serverShots, clientShots, observerHealth,
  serverHealth, stroller = null, level3 = true, extra = [], drawn = "" }) {
  const faults = [...extra];
  if (offsets.length < 4) faults.push(`only ${offsets.length} shots matched (server ${serverShots}, client ${clientShots})`);
  if (Math.abs(serverShots - clientShots) > COUNT_SLACK) faults.push(`the server counted ${serverShots} shots and the shooter ${clientShots}`);
  const rewound = offsets.map((o) => o.rewound), present = offsets.map((o) => o.present);
  const p50 = median(rewound), p90 = quantile(rewound, 0.9);
  if (!(p50 <= OFFSET_BAR)) faults.push(`the target sat ${p50.toFixed(1)} units (median) from where the shooter held it, past ${OFFSET_BAR}`);
  if (level3 && (p90 > OFFSET_BAR)) {
    faults.push(`the target sat ${p90.toFixed(1)} units (p90) from where the shooter held it, `
      + `past ${OFFSET_BAR}`);
  }
  if (observerHealth !== serverHealth) faults.push(`the observer holds the target at ${observerHealth} health, the server at ${serverHealth}`);
  const strolled = (stroller || []).map((o) => o.rewound), s50 = median(strolled);
  const s90 = quantile(strolled, 0.9);
  if (stroller && level3 && !(s50 <= OFFSET_BAR)) {
    faults.push(`the second player sat ${s50.toFixed(1)} units (median) from where the shooter `
      + `held them, past ${OFFSET_BAR}`);
  }
  if (stroller && level3 && (s90 > OFFSET_BAR)) {
    faults.push(`the second player sat ${s90.toFixed(1)} units (p90) from where the shooter held `
      + `them, past ${OFFSET_BAR}`);
  }
  const second = stroller ? `, the second player's p50 ${s50.toFixed(2)} p90 `
    + `${s90.toFixed(2)} max ${Math.max(...strolled, 0).toFixed(2)}` : "";
  const back = Number(median(offsets.map((o) => o.back)).toFixed(2));
  const said = `${offsets.length} shots, ${offsets.filter((o) => o.hit).length} hits, rewound `
    + `offset p50 ${p50.toFixed(2)} p90 ${p90.toFixed(2)} max `
    + `${Math.max(...rewound, 0).toFixed(2)}, unrewound p50 ${median(present).toFixed(2)}, `
    + `rewind ${back} tics${second}${drawn ? `, ${drawn}` : ""}`;
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${said})`, failed: 1 } : { line: `PASS ${label}: ${said}`, failed: 0 };
}

// [rc4l] A side's shots from fua_unlagged_report's JSON, or none.
const report = async (c) => {
  const j = parseConsoleJson(await cap.exec(c, "fua_unlagged_report", cap.SLOW_COMMAND));
  return j && Array.isArray(j.shots) ? j : { shots: [] };
};

// [Kaori-Chani] What each mover does in a quarter second, by its number: the target never rests, a
// second each way, and the second mover rests a quarter in four, so one starts as the other runs.
export function strafeAt(quarter, rests) {
  if (rests && (quarter % 4 === 0)) return null;
  return Math.floor(quarter / 4) % 2 ? "moveright" : "moveleft";
}

// [rc4l] The target strafes one way then the other while the shooter fires, a second each way, for seconds.
async function strafeAndFire(shooter, target, stroller, seconds) {
  await cap.exec(shooter, "+attack", { quietMs: 40 });
  const movers = [{ c: target, rests: false, now: null }, { c: stroller, rests: true, now: null }];
  const turn = async (m, want) => {
    if (m.now === want) return;
    const texts = [...(m.now ? [`-${m.now}`] : []), ...(want ? [`+${want}`] : [])];
    m.now = want;
    for (const text of texts) await cap.exec(m.c, text, { quietMs: 10 });
  };
  try {
    for (let q = 0; q < seconds * 4; q++) {
      const until = Date.now() + 250;
      await Promise.all(movers.map((m) => turn(m, strafeAt(q, m.rests))));
      await cap.sleep(Math.max(0, until - Date.now()));
    }
    await Promise.all(movers.map((m) => turn(m, null)));
  } finally {
    await cap.exec(shooter, "-attack", { quietMs: 40 });
  }
}

// [Kaori-Chani] The tics fua_gamethread_report has a machine running on its game thread, or null.
export function threadedTics(text) {
  const m = /game thread: (\d+) tics/.exec(String(text ?? ""));
  return m ? Number(m[1]) : null;
}

// [Kaori-Chani] What a config asks of the machines that they didn't do: tics on the shooter's game
// thread, or none, and two moves in one of the server's tics.
export function machineFaults({ threaded = false, secondMoves = false }, tics, moves) {
  const faults = [];
  if (threaded && !(tics > 0)) faults.push("the shooter's client ran no tic on its game thread");
  if (!threaded && (tics > 0)) {
    faults.push(`the shooter's client ran ${tics} tics on its game thread, for an inline config`);
  }
  if (secondMoves && !(moves > 0)) faults.push("no two move commands landed in one tic");
  return faults;
}

// [Kaori-Chani] The line fua_csnap_drawn prints, on how the shooter's fills drew the players.
export function drawnLine(text) {
  return /drawn players: .*/.exec(String(text ?? ""))?.[0].trim() ?? "";
}

export const threadedOf = async (c) =>
  threadedTics(await cap.exec(c, "fua_gamethread_report", { maxMs: 6000 }));

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c;
  const [shooter, target, stroller, observer] = set.clients;
  const threadedWas = await threadedOf(shooter.c);
  // [Kaori-Chani] After the join, as a client takes a dev-mode setting only from a cheats server.
  if (config.threaded) {
    await cap.exec(shooter.c, "fua_client_gamethread 1", { quietMs: 100 });
    await cap.waitTics(sc, 35);
  }
  for (const c of [sc, shooter.c]) await cap.exec(c, "fua_unlagged_report reset", { quietMs: 120 });
  const level3 = config.serverCvars?.fua_snap_nolegacy === 3;
  if (level3) await cap.exec(shooter.c, "fua_csnap_drawn reset", { quietMs: 120 });
  await strafeAndFire(shooter.c, target.c, stroller.c, 4);
  await cap.waitTics(sc, 35);
  const serverReport = await report(sc), clientReport = await report(shooter.c);
  const offsets = shotOffsets(serverReport, clientReport, target.player);
  const threadedNow = await threadedOf(shooter.c);
  const ran = (threadedNow === null) ? null : threadedNow - (threadedWas ?? 0);
  const extra = machineFaults(config, ran, serverReport.secondMoves);
  const drawn = level3
    ? drawnLine(await cap.exec(shooter.c, "fua_csnap_drawn", { maxMs: 6000 })) : "";
  if (config.threaded) await cap.exec(shooter.c, "fua_client_gamethread 0", { quietMs: 100 });
  const healthOf = async (c) => ((await c.rpc("world.actors", { players: 1 }))?.actors || []).find((a) => a.player === target.player)?.health;
  return judgeUnlagged(label, { offsets, serverShots: serverReport.shots.length, clientShots: clientReport.shots.length,
    observerHealth: await healthOf(observer.c), serverHealth: await healthOf(sc),
    stroller: shotOffsets(serverReport, clientReport, stroller.player), level3, extra, drawn });
}

// [rc4l] Cooperative with friendly fire, so each player keeps its own start and a shot still hurts (deathmatch starts are dealt at random and three players on two telefragged one), on loopback and at 100 ms of ping; --side NAME --cvar fua_debug_unlagged_ticoffset=3 shows a screen three tics behind failing it.
const FRIENDLY_FIRE = { teamdamage: 1 };
// [Kaori-Chani] The most each player's packet is held, in ms, so two commands land in one tic.
export const JITTER_MS = 60;
const seats = { players: 3, observers: 1 };
const legacy = { ...LEGACY_SERVER_CVARS, ...FRIENDLY_FIRE };
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, ...FRIENDLY_FIRE };
const LINKS = [["lan", {}], ["ping100", { lag: "100" }],
  ["jitter", { jitter: `${JITTER_MS},${JITTER_MS},${JITTER_MS},0`, secondMoves: true }]];
export const CONFIGS = [
  ...LINKS.slice(0, 2).map(([name, link]) => ({ name: `legacy${name}`, ...seats, ...link,
    serverCvars: legacy })),
  ...[false, true].flatMap((threaded) => LINKS.map(([name, link]) => ({
    name: `snap3${name}${threaded ? "threaded" : ""}`, ...seats, ...link, threaded,
    serverCvars: level3 }))),
];

runScenarioIfMain(import.meta.url, () => ({ name: "unlaggedhit", wad: buildUnlaggedHitWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
