// [Doruk-Aksoy] smartchase.mjs's walkers finding their way on a server, with a player and an observer watching, against the same walk by the plain chase: every walker must be on every client at its health, and no further from where the server holds it than MAX_APART (features/smart-chase sends nothing of its own).
//
// usage:  node scenarios/netsmartchase.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { recordMoving } from "../src/netdiff.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { buildLanesWad, ROOM, RUN_SCRIPT } from "./smartchase.mjs";

export const SEE_EVERY_OFFSET = { pos: 0, angle: 360, health: 0, height: 0.5 };
// [Doruk-Aksoy] Units a walker may be off where both sides were read at one tic, less than one step, the fewest such readings that judge a client, and how long they are watched.
export const MAX_APART = 8, FEWEST_ROUNDS = 10, WATCH_SECONDS = 40;
// [Doruk-Aksoy] Walkers that must have reached the room for the walk to count as smart: 58 to 62 do, and 33 or 34 by the plain chase.
export const MOST_PLAIN = 48;

export const inRoom = (actors) => actors.filter((a) => a.c.startsWith("ZxWalk") && a.x < ROOM - 20).length;

// [Doruk-Aksoy] One client's rounds of differences on the classes that begin with who: any but an offset fails, and so does the worst offset over the limit.
export function walkVerdict(label, rounds, limit = MAX_APART, who = "ZxWalk") {
  const all = rounds.flat().filter((d) => d.what.startsWith(who));
  const bad = all.filter((d) => d.apart === undefined && !/ facing /.test(d.what));
  const worst = Math.max(0, ...all.map((d) => d.apart ?? 0));
  if (rounds.length < FEWEST_ROUNDS) return { line: `FAIL ${label}: compared at one tic ${rounds.length} times, under ${FEWEST_ROUNDS}`, failed: 1 };
  if (bad.length) return { line: `FAIL ${label}: ${[...new Set(bad.map((d) => d.what))].slice(0, 5).join("; ")}`, failed: 1 };
  return { line: `${worst > limit ? "FAIL" : "PASS"} ${label}: worst offset ${worst.toFixed(1)} over ${rounds.length} comparisons (limit ${limit})`, failed: worst > limit ? 1 : 0 };
}

const walkersOn = async (c) => ((await c.rpc("world.actors", { limit: 100000 }))?.actors || []).filter((a) => a.c.startsWith("ZxWalk"));

// [Doruk-Aksoy] Whether any walker has left where it stood.
export function anyMoved(before, after) {
  const at = new Map(before.map((a) => [a.netid, a]));
  return after.some((a) => at.has(a.netid) && Math.hypot(a.x - at.get(a.netid).x, a.y - at.get(a.netid).y) > 16);
}

// [Doruk-Aksoy] The noise is the player's own, so its client pukes it, again when a lost packet took it along.
async function wake(sc, player) {
  const before = await walkersOn(sc);
  for (let k = 0; k < 5; k++) {
    await cap.exec(player, `puke ${RUN_SCRIPT}`);
    await cap.waitTics(sc, 70);
    if (anyMoved(before, await walkersOn(sc))) return true;
  }
  return false;
}

// [Doruk-Aksoy] A judge of the walk by the given verdicts, each with the tolerance its rounds of a client's differences are told by.
export const judgeWalk = (verdicts) => async (set, label, { config }) => {
  const sc = set.server.c, lines = [];
  let failed = 0;
  for (const c of set.clients) await cap.exec(c.c, "god", { quietMs: 120 });
  if (!await wake(sc, set.clients.find((c) => c.role === "player").c)) return { lines: [`FAIL ${label}: the player's noise never woke the walkers`], failed: 1 };
  for (const c of set.clients) await c.c.rpc("net.bandwidth", { op: "reset" });
  const ask = await recordMoving(sc, set.clients.map((c) => c.c), { seconds: WATCH_SECONDS });
  const rounds = verdicts.map(({ tolerance }) => ask({ tolerance }));
  for (const [k, c] of set.clients.entries()) {
    const seen = verdicts.map(({ verdict }, v) => verdict(`${label} ${c.role} player ${c.player}`, rounds[v][k]));
    const got = await c.c.rpc("net.bandwidth", { top: 1 });
    lines.push(...seen.map((v) => v.line), `     ${label} ${c.role} received ${(got.bytes_per_s / 1024).toFixed(1)} kB/s`);
    failed += seen.reduce((n, v) => n + v.failed, 0);
  }
  const arrived = inRoom((await sc.rpc("world.actors", { limit: 100000 }))?.actors || []);
  const smart = config?.serverCvars?.sv_fua_smartchase !== 0, wrong = smart && arrived < MOST_PLAIN;
  lines.push(`${wrong ? "FAIL" : "PASS"} ${label}: ${arrived} walkers in the room on the server`);
  return { lines, failed: failed + (wrong ? 1 : 0) };
};
export const PLACES = { verdict: walkVerdict, tolerance: SEE_EVERY_OFFSET };
export const judgeNetplay = judgeWalk([PLACES]);

const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, sv_nomonsters: 0 };
export const CONFIGS = [
  { name: "smart", players: 1, observers: 1, serverCvars: { ...level3, sv_fua_smartchase: 1 } },
  { name: "smart-ping100", players: 1, observers: 1, lag: "100", serverCvars: { ...level3, sv_fua_smartchase: 1 } },
  { name: "plain", players: 1, observers: 1, serverCvars: { ...level3, sv_fua_smartchase: 0 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsmartchase", wad: buildLanesWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
