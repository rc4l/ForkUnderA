// [Doruk-Aksoy] sensechase.mjs's flyers and dodgers on a server, a player firing down the middle lane and an observer watching: every client must have each where the server holds it, height included, while the diver dives and climbs back and the one shot at steps aside, and must draw the banking flyer leaning into its turns (features/fine-chase sends no command of its own).
//
// usage:  node scenarios/netsensechase.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { recordMoving } from "../src/netdiff.mjs";
import * as cap from "../src/capture.mjs";
import { apart, buildMap, buildWad, CRUISE, DODGERS, FLYERS, LEDGE, LEDGE_X, KINDS, laneY, PLAYER, PLAYER_TOP, rowsOf } from "./sensechase.mjs";
import { CONFIGS as SMART_CONFIGS, FEWEST_ROUNDS, SEE_EVERY_OFFSET, walkVerdict } from "./netsmartchase.mjs";

// [Doruk-Aksoy] How long they are watched, which takes the flyer over the ledge and the diver through a dive, and how far aside a shot must send the one it is fired at.
export const WATCH_SECONDS = 30, ASIDE = 24, LIMIT = 8;
// [Doruk-Aksoy] Shots hurt the dodgers all along, so their health is not compared.
const TOLERANCE = { ...SEE_EVERY_OFFSET, health: Infinity };
const NAMES = KINDS.map((k) => k.name), SHOT_AT = DODGERS[1].name;

// [Doruk-Aksoy] A start for each client, since the observer joining on the player's kills it.
export function buildNetMap() {
  const m = buildMap();
  m.thing({ x: PLAYER[0], y: laneY(0), angle: 180, type: 2 });
  return m;
}

// [Doruk-Aksoy] Whether the server's monsters did over the watch what the clients had to follow.
export function judgeDone(label, seen) {
  const of = (name) => seen.map((row) => row[name]).filter(Boolean), faults = [];
  const [soar, dive, shot] = [FLYERS[0].name, FLYERS[1].name, SHOT_AT].map(of);
  if (!soar.some((a) => a.x > LEDGE_X[0] && a.x < LEDGE_X[1] && a.z >= LEDGE.heightfloor)) faults.push(`${FLYERS[0].name} never flew over the ledge`);
  const low = dive.findIndex((a) => a.z < PLAYER_TOP + 30 && a.x > LEDGE_X[1] + 200);
  if (!dive.slice(0, Math.max(0, low)).some((a) => a.z > CRUISE - 20) || !dive.slice(low).some((a) => a.z > CRUISE)) faults.push(`${FLYERS[1].name} did not cruise, dive and climb back`);
  const aside = Math.max(0, ...shot.map((a) => Math.abs(a.y - laneY(1))));
  if (!of("SnShot").length) faults.push("no shot was fired");
  if (aside < ASIDE) faults.push(`${SHOT_AT} stepped aside by ${aside.toFixed(0)} units only`);
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.join("; ") || "on the server a flyer crossed the ledge, one dived and climbed back, and one stepped aside"}`, failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] How far a client must draw the banking flyer leaning, and the most its fua_BankAngle allows.
export const LEAN = [10, 30.1];
// [Doruk-Aksoy] A client's readings of the banking flyer: a roll above zero lowers its right side, so in a turn to the left, by which it faces a growing angle, it is below zero.
export function judgeLean(label, rows) {
  const lean = Math.max(0, ...rows.map((r) => Math.abs(apart(r.roll, 0))));
  const into = rows.slice(1).reduce((sum, r, i) => sum - apart(r.facing, rows[i].facing) * apart(r.roll, 0), 0);
  const failed = rows.length < FEWEST_ROUNDS || lean < LEAN[0] || lean > LEAN[1] || !(into > 0) ? 1 : 0;
  return { line: `${failed ? "FAIL" : "PASS"} ${label}: drew ${FLYERS[0].name} leaning up to ${lean.toFixed(1)} degrees, ${into > 0 ? "into" : "not into"} its turns, in ${rows.length} readings`, failed };
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, player = set.clients.find((c) => c.role === "player").c, seen = [];
  // [Doruk-Aksoy] The gun must have arrived before it is taken up, and be up before it fires.
  for (const cmd of ["god", "give SnGun", "use SnGun", "+attack"]) {
    await cap.exec(player, cmd, { quietMs: 200 });
    await cap.waitTics(sc, 35);
  }
  let watching = true;
  const drawn = set.clients.map(() => []);
  const leans = set.clients.map(async ({ c }, k) => {
    for (; watching; await cap.sleep(100)) {
      const row = rowsOf(await cap.exec(c, "fua_copy_monsters", { quietMs: 60 }))[FLYERS[0].name];
      if (row) drawn[k].push(row);
    }
  });
  const watch = (async () => {
    for (; watching; await cap.sleep(200)) {
      const { actors } = await sc.rpc("world.actors", { limit: 1000 });
      seen.push(Object.fromEntries((actors ?? []).filter((a) => NAMES.includes(a.c) || a.c === "SnShot").map((a) => [a.c, a])));
    }
  })();
  const ask = await recordMoving(sc, set.clients.map((c) => c.c), { seconds: WATCH_SECONDS });
  watching = false;
  await Promise.all([watch, ...leans]);
  await cap.exec(player, "-attack");
  // [Doruk-Aksoy] The shots are a client's own to draw, so only the monsters are compared.
  const rounds = ask({ tolerance: TOLERANCE, among: (a) => NAMES.includes(a.c) });
  const verdicts = [...set.clients.map((c, k) => walkVerdict(`${label} ${c.role} player ${c.player}`, rounds[k], LIMIT, "Sn")), ...set.clients.map((c, k) => judgeLean(`${label} ${c.role} player ${c.player}`, drawn[k])), judgeDone(label, seen)];
  return { lines: verdicts.map((v) => v.line), failed: verdicts.reduce((n, v) => n + v.failed, 0) };
}

export const CONFIGS = SMART_CONFIGS.filter((c) => c.name !== "plain").map((c) => ({ ...c, name: c.name.replace("smart", "senses") }));

runScenarioIfMain(import.meta.url, () => ({ name: "netsensechase", wad: buildWad(buildNetMap()), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
