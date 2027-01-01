// [Doruk-Aksoy] passagechase.mjs's monsters going through a pair of mouths on a server, a player and an observer watching: each must be on every client where the server holds it, also right after it came out of the other mouth (features/smart-chase sends the move as a teleport and nothing of its own).
//
// usage:  node scenarios/netpassagechase.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { recordMoving } from "../src/netdiff.mjs";
import { buildWad, CASES, judgeRooms, runCase } from "./passagechase.mjs";
import { CONFIGS as SMART_CONFIGS, SEE_EVERY_OFFSET, walkVerdict } from "./netsmartchase.mjs";

// [Doruk-Aksoy] Units one may be off, far less than from one mouth to the other, and how long they are watched.
export const LIMIT = 20, WATCH_SECONDS = 30;

export async function judgeNetplay(set, label) {
  const server = set.server.c, player = set.clients.find((c) => c.role === "player").c, kase = CASES[0];
  const run = runCase(server, kase, { shooter: player });
  const ask = await recordMoving(server, set.clients.map((c) => c.c), { seconds: WATCH_SECONDS });
  const { actors, passed } = await run;
  const rounds = ask({ tolerance: SEE_EVERY_OFFSET, among: (a) => a.c.startsWith("Pg") });
  const verdicts = [...set.clients.map((c, k) => walkVerdict(`${label} ${c.role} player ${c.player}`, rounds[k], LIMIT, "Pg")), judgeRooms(label, kase, actors, passed)];
  return { lines: verdicts.map((v) => v.line), failed: verdicts.reduce((n, v) => n + v.failed, 0) };
}

export const CONFIGS = SMART_CONFIGS.filter((c) => c.name !== "plain").map((c) => ({ ...c, name: c.name.replace("smart", "passages") }));

runScenarioIfMain(import.meta.url, () => ({ name: "netpassagechase", wad: buildWad(2), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
