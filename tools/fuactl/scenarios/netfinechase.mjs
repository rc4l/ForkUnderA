// [Doruk-Aksoy] netsmartchase.mjs's walk by A_fua_Chase, whose walkers face any angle: every client must have each where the server holds it, facing the same way, places and facings each at its own tic as a client may show them a tic apart (features/fine-chase sends nothing of its own).
//
// usage:  node scenarios/netfinechase.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { angleApart } from "../src/netdiff.mjs";
import { buildLanesWad } from "./smartchase.mjs";
import { CONFIGS as SMART_CONFIGS, FEWEST_ROUNDS, judgeWalk, PLACES, SEE_EVERY_OFFSET } from "./netsmartchase.mjs";

// [Doruk-Aksoy] One client's rounds of differences on which way the walkers face, each round told at the tic the facings fit best.
export function facingVerdict(label, rounds) {
  const off = rounds.flat().map((d) => /^ZxWalk.* facing (-?[\d.]+) on the server, (-?[\d.]+) on the client/.exec(d.what)).filter(Boolean).map((m) => angleApart(Number(m[1]), Number(m[2])));
  if (rounds.length < FEWEST_ROUNDS) return { line: `FAIL ${label}: facings compared ${rounds.length} times, under ${FEWEST_ROUNDS}`, failed: 1 };
  return { line: `${off.length ? "FAIL" : "PASS"} ${label}: ${off.length} walkers faced another way over ${rounds.length} comparisons${off.length ? `, ${Math.max(...off).toFixed(1)} degrees at worst` : ""}`, failed: off.length ? 1 : 0 };
}

export const FACINGS = { verdict: facingVerdict, tolerance: { ...SEE_EVERY_OFFSET, pos: Infinity, angle: 1 } };

export const CONFIGS = SMART_CONFIGS.filter((c) => c.name !== "plain").map((c) => ({ ...c, name: c.name.replace("smart", "fine") }));

runScenarioIfMain(import.meta.url, () => ({ name: "netfinechase", wad: buildLanesWad("", { chase: "A_fua_Chase" }), maps: ["MAP01"], configs: CONFIGS, judgeNetplay: judgeWalk([PLACES, FACINGS]) }), compareNetplay);
