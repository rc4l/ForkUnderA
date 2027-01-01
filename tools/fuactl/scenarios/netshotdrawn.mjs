// [MGOOOOOO] A hitscan at a running player is judged where the shooter's screen had them, read from the figure that client draws and not from the shot log's own word for it: exit 0 when no shot is further off than OFFSET_BAR, or than LEGACY_BAR with the old netcode.
//
// usage:  node scenarios/netshotdrawn.mjs [port] [--config level2lan|level2ping|level2jitter|legacylan|...|snap3jitter]
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";
import { repliesEachTic } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, playsPlayers } from "../src/netplay.mjs";
import { drawnBody } from "./netplayerseen.mjs";
import { buildUnlaggedHitWad, strafeAt, OFFSET_BAR } from "./unlaggedhit.mjs";

// [MGOOOOOO] Quarter seconds of fire, the tics read over them, the shots of each shooter that must have been matched, the link's ping and jitter in ms, and the ms of ping that move a snapshot's arrival a third of a tic on in its client's own.
const QUARTERS = 24, TICS = 215, LEAST = 8, PING = 100, JITTER = 60, THIRD = 19;

// [MGOOOOOO] The old netcode rewinds a target to a whole tic, and draws them up to a quarter of one from it.
const LEGACY_BAR = 5;

const report = async (c) => parseConsoleJson(await cap.exec(c, "fua_unlagged_report", cap.SLOW_COMMAND))?.shots ?? [];

// [MGOOOOOO] The target runs a second each way across the shooter's client's reads while the shooter holds the trigger.
async function fireWhileTheyRun(shooters, target) {
  await Promise.all(shooters.map((s) => cap.exec(s.c, "+attack", { quietMs: 40 })));
  let now = null;
  for (let q = 0; q < QUARTERS; q++) {
    const until = Date.now() + 250, want = strafeAt(q, false);
    if (want !== now) await cap.exec(target, `${now ? `-${now}; ` : ""}+${want}`, { quietMs: 10 });
    now = want;
    await cap.sleep(Math.max(0, until - Date.now()));
  }
  await cap.exec(target, `-${now}`, { quietMs: 10 });
  await Promise.all(shooters.map((s) => cap.exec(s.c, "-attack", { quietMs: 40 })));
}

// [MGOOOOOO] Each shot both sides counted, with how far the server's place for `player` was from where the frame `back` tics before the shot's command drew them (past one with threaded tics, so in the read before), ahead of their run above 0, as they moved at least a unit that tic.
export function shotsOff(server, client, reads, player) {
  const rowAt = new Map(reads.map(({ tic, replies: [r] }) => [tic, drawnBody(r?.actors || [], player)]));
  const byNumber = new Map(client.map((s) => [s.n, s]));
  return server.flatMap((s) => {
    const own = byNumber.get(s.n), back = Math.max(0, own?.back ?? 0), whole = Math.max(0, Math.ceil(back) - 1);
    const row = own && rowAt.get(own.tic - whole), at = (s.players || []).find((p) => p.p === player);
    if (!row || !at) return [];
    const run = [row.x - row.px, row.y - row.py], length = Math.hypot(...run);
    if (length < 1) return [];
    const off = [at.x - (row.x - (back - whole) * run[0]), at.y - (row.y - (back - whole) * run[1])];
    return [{ n: s.n, tic: own.tic, back, run: length, off: (off[0] * run[0] + off[1] * run[1]) / length, apart: Math.hypot(...off) }];
  });
}

export async function judgeNetplay(set, label, { config } = {}) {
  const bar = playsPlayers(config) ? OFFSET_BAR : LEGACY_BAR;
  const sc = set.server.c, target = set.clients[1], shooters = set.clients.filter((c) => c !== target);
  await Promise.all(set.clients.map((c) => cap.exec(c.c, "cl_run 1", { quietMs: 40 })));
  await cap.waitTics(sc, 35);
  await Promise.all([sc, ...shooters.map((s) => s.c)].map((c) => cap.exec(c, "fua_unlagged_report reset", { quietMs: 120 })));
  const [reads] = await Promise.all([Promise.all(shooters.map((s) => repliesEachTic(s.c, TICS, [["world.actors", { limit: 100000, players: true, mirrors: true }]]))), fireWhileTheyRun(shooters, target.c)]);
  await cap.waitTics(sc, 35);
  const judged = await report(sc);
  // [MGOOOOOO] The server numbers everyone's shots together, each client only its own.
  const each = await Promise.all(shooters.map(async (s, k) => shotsOff(judged.filter((j) => j.shooter === s.player).map((j, n) => ({ ...j, n: n + 1 })), await report(s.c), reads[k], target.player)));
  if (process.env.ZX_CHANGES_LOG) each.forEach((shots, k) => console.log(`${label} shooter ${k}: ` + shots.map((s) => `${s.n}@${s.tic} back ${s.back.toFixed(2)} run ${s.run.toFixed(1)} off ${s.off.toFixed(1)}`).join(" | ")));
  const lines = each.map((shots, k) => {
    const by = shots.map((s) => s.apart).sort((a, b) => a - b), past = by.filter((x) => x > bar).length;
    const middle = by[Math.floor(by.length / 2)] ?? NaN, ahead = shots.filter((s) => s.off > bar).length;
    return `${by.length < LEAST || past ? "FAIL" : "PASS"} ${label}, shooter ${k + 1}: ${past} of ${by.length} shots were judged more than ${bar} units from the player drawn (${middle.toFixed(1)} in the middle, ${(by.at(-1) ?? NaN).toFixed(1)} at most; ${ahead} ahead of them, ${past - ahead} behind)`;
  });
  return { line: lines.join("\n"), failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const seats = { players: 4, observers: 0, clientCvars: { vid_vsync: 0, vid_maxfps: 144 } };
// [MGOOOOOO] The three shooters' pings a third of a tic apart, as how far off a shot is depends on where in its client's tic the snapshots land.
const pings = (from) => [from, from, from + THIRD, from + 2 * THIRD].join(",");
const LINKS = [["lan", { lag: pings(0) }], ["ping", { lag: pings(PING) }], ["jitter", { jitter: [JITTER, JITTER, JITTER, JITTER].join(",") }]];
const LEVELS = [["level2", LEVEL2_SNAP_CVARS], ["legacy", LEGACY_SERVER_CVARS], ["snap3", { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }]];
// [MGOOOOOO] The old netcode draws a player wherever the last packet left them, so its shots on a jittery link are out by that much and not judged.
export const CONFIGS = LEVELS.flatMap(([level, serverCvars]) => LINKS.map(([link, how]) => ({ name: `${level}${link}`, ...seats, ...how, serverCvars: { ...serverCvars, teamdamage: 0 } }))).filter((c) => c.name !== "legacyjitter");

runScenarioIfMain(import.meta.url, () => ({ name: "netshotdrawn", wad: buildUnlaggedHitWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
