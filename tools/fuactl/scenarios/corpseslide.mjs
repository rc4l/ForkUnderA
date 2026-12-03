// [Doruk-Aksoy] features/corpse-slide: monsterstairs.mjs's wide enemies walking up a flight narrower than they are (MAP05), each standing on the highest step under its box, and killed there with sv_fua_corpseslide on, hosted with a player and an observer: exit 0 when no corpse on the server rests above the floor under its centre, MBF's torque having slid each off the steps, and every client, a late joiner too, holds them where the server does, on loopback and at 100 ms of ping.
//
// usage:  node scenarios/corpseslide.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient } from "../src/netplay.mjs";
import { clientAgreement } from "../src/netdiff.mjs";
import * as cap from "../src/capture.mjs";
import { buildMonsterStairsPk3, MAPS as STAIR_MAPS, WAVE_SCRIPT, floorUnder } from "./monsterstairs.mjs";
import { RADIUS, WAVE_ON_STEPS, WAVE_WAIT_MS, stairWalkers } from "./netmonsterstairs.mjs";

export const MAPS = ["MAP05"];

// [Doruk-Aksoy] Each step's edge cut into lines this long, as a map's steps usually are: MBF's push grows with the line's length and its overdrive then halves it, so a corpse on one 512-unit line only creeps.
export const SEGMENT = 128;

// [Doruk-Aksoy] How long the corpses get to slide off the steps: MBF's push from a long step line is halved down to a fraction of a unit a tic and comes only while the corpse rests, so it creeps off.
export const SLIDE_MS = 20000;

// [Doruk-Aksoy] The dead enemies resting more than a unit above the floor under their centre, held up across steps by the highest one under their box.
export function hoveringCorpses(actors, floors) {
  return actors.filter((a) => RADIUS[a.c] !== undefined && a.health <= 0 && a.z > floorUnder(floors, a.y) + 1)
    .map((a) => `${a.c} ${a.netid} at y ${a.y.toFixed(0)}, z ${a.z.toFixed(0)} over floor ${floorUnder(floors, a.y)}`);
}

// [Doruk-Aksoy] The server's verdict: enough enemies stood on the steps to prove anything, and none of their corpses hovers.
export function slideVerdict(label, onSteps, hovering, ms) {
  if (onSteps < WAVE_ON_STEPS) return { line: `FAIL ${label}: only ${onSteps} enemies stood on the steps before they died, so nothing could slide`, failed: 1 };
  if (hovering.length) return { line: `FAIL ${label}: after ${SLIDE_MS / 1000} s ${hovering.length} corpse(s) still rest above the floor under them: ${hovering.join("; ")}`, failed: 1 };
  return { line: `PASS ${label}: ${onSteps} enemies died on the steps and every corpse slid down to the floor under it within ${(ms / 1000).toFixed(1)} s`, failed: 0 };
}

const actorsOf = async (c) => (await c.rpc("world.actors", { limit: 100000 }))?.actors || [];

export async function judgeNetplay(set, label, { map }) {
  const sc = set.server.c;
  const { floors } = STAIR_MAPS[map];
  for (const c of set.clients) for (const cheat of ["god", "notarget"]) await cap.exec(c.c, cheat, { quietMs: 120 });
  await cap.exec(sc, `puke ${WAVE_SCRIPT}`);
  let onSteps = 0;
  for (const until = Date.now() + WAVE_WAIT_MS; Date.now() < until && onSteps < WAVE_ON_STEPS; await cap.waitTics(sc, 2))
    onSteps = stairWalkers(await actorsOf(sc), floors).length;
  await cap.exec(sc, "kill monsters");
  const killed = Date.now();
  let hovering = [];
  do {
    await cap.waitTics(sc, 35);
    hovering = hoveringCorpses(await actorsOf(sc), floors);
  } while (hovering.length && Date.now() - killed < SLIDE_MS);
  const lines = [], verdict = slideVerdict(`${label} on the server`, onSteps, hovering, Date.now() - killed);
  lines.push(verdict.line);
  let failed = verdict.failed;
  // [Doruk-Aksoy] A joiner after the slide gets each corpse where it came to rest.
  await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 35 * 2);
  const agreed = await clientAgreement(sc, set.clients, `${label} after the slide`);
  return { lines: [...lines, ...agreed.lines], failed: failed + agreed.failed };
}

// [Doruk-Aksoy] Monster stairs on, so the wave walks onto the steps it is placed beside, and the slide on from launch.
const SERVER = { sv_fua_monsterstairs: 1, sv_fua_corpseslide: 1 };
export const CONFIGS = [
  { name: "lan", players: 1, observers: 1, serverCvars: SERVER },
  { name: "ping100", players: 1, observers: 1, lag: "100", serverCvars: SERVER },
];

runScenarioIfMain(import.meta.url, () => ({ name: "corpseslide", wad: buildMonsterStairsPk3(MAPS, [], { segment: SEGMENT }), maps: MAPS, configs: CONFIGS, judgeNetplay }), compareNetplay);
