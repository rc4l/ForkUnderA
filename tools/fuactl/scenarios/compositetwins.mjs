// [Doruk-Aksoy] compositeshare's sprites asked which composite each shows: exit 0 when only the identical one shows its twin's picture with sharing on, and each shows its own with it off.
//
// usage:  node scenarios/compositetwins.mjs [port]
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { buildCompositeShareWad, FRAMES, SHARE_SIDES } from "./compositeshare.mjs";

// [Doruk-Aksoy] What fua_composite_twins says each named composite shows, by name.
export function parseShows(text) {
  const out = {};
  for (const m of (text || "").matchAll(/^(\S+) shows (\S+)$/gm)) out[m[1].toUpperCase()] = m[2].toUpperCase();
  return out;
}

// [Doruk-Aksoy] With sharing B shows A and the rest themselves; without it every one shows itself.
export function judgeTwins(label, shows, shared) {
  const wrong = FRAMES.map((f) => `ZXSH${f}0`).filter((n) => shows[n] !== (shared && n === "ZXSHB0" ? "ZXSHA0" : "ITSELF"));
  if (wrong.length) return { line: `FAIL ${label}: ${wrong.map((n) => `${n} shows ${shows[n] || "nothing reported"}`).join(", ")}`, failed: 1 };
  return { line: `PASS ${label}: ${shared ? "ZXSHB0 shows ZXSHA0, the rest themselves" : "each composite shows itself"}`, failed: 0 };
}

export async function judgeLaunch(c, inst, label, { side }) {
  const text = await cap.exec(c, `fua_composite_twins ${FRAMES.map((f) => `ZXSH${f}0`).join(" ")}`, { quietMs: 400 });
  return judgeTwins(label, parseShows(text), side.launchCvars?.fua_share_composites !== "0");
}

// [Doruk-Aksoy] Sharing on first, the side an API pass runs alone.
runScenarioIfMain(import.meta.url, () => ({ name: "compositetwins", wad: buildCompositeShareWad(), maps: ["MAP01"],
  sides: [...SHARE_SIDES].reverse(), judgeLaunch }), compareEachLaunch);
