// [Doruk-Aksoy] netsmartchase.mjs's walk by A_fua_Chase, whose walkers face any angle: every client must have each where the server holds it, facing within one step's turn of the same way, as a client's facing may be a tic from its place (features/fine-chase sends nothing of its own).
//
// usage:  node scenarios/netfinechase.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { angleApart } from "../src/netdiff.mjs";
import { buildLanesWad, WALKERS } from "./smartchase.mjs";
import { CONFIGS as SMART_CONFIGS, judgeWalk, walkVerdict } from "./netsmartchase.mjs";

// [Doruk-Aksoy] A_fua_Chase's default turnspeed over the longest step any walker takes.
export const MAX_TURN = 12 * Math.max(...Object.values(WALKERS).map((w) => w.tics));

// [Doruk-Aksoy] One client's rounds of differences on which way the walkers face.
export function facingVerdict(label, rounds, limit = MAX_TURN) {
  const off = rounds.flat().map((d) => /^ZxWalk.* facing (-?[\d.]+) on the server, (-?[\d.]+) on the client/.exec(d.what)).filter(Boolean).map((m) => angleApart(Number(m[1]), Number(m[2])));
  const worst = Math.max(0, ...off);
  return { line: `${worst > limit ? "FAIL" : "PASS"} ${label}: faced ${worst.toFixed(1)} degrees off at worst, ${off.length} readings over a degree (limit ${limit})`, failed: worst > limit ? 1 : 0 };
}

export const CONFIGS = SMART_CONFIGS.filter((c) => c.name !== "plain").map((c) => ({ ...c, name: c.name.replace("smart", "fine") }));

runScenarioIfMain(import.meta.url, () => ({ name: "netfinechase", wad: buildLanesWad("", { chase: "A_fua_Chase" }), maps: ["MAP01"], configs: CONFIGS, judgeNetplay: judgeWalk([walkVerdict, facingVerdict], 1) }), compareNetplay);
