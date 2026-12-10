// [rc4l] Which instruction pairs FUA's interpreter runs back to back across the trial mods, to pick the pairs worth fusing: each trial run as zscripttrial runs it with fua_zs_countpairs on, and its fua_zs_pairs counts summed.
//
// usage:  node scenarios/zscriptpairs.mjs [--top N] [--port P] [--json FILE] [--skip trial_a,trial_b]
import fs from "node:fs";
import { trialSpec, trialPk3, judgeLaunchFor, TRIALS_DIR } from "./zscripttrial.mjs";
import { compareEachLaunch, isMain } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

// [rc4l] The counts a fua_zs_pairs print lists, "zspair <first> <second> <count>", added into totals keyed "<first> <second>".
export function addPairs(totals, text) {
  for (const m of String(text).matchAll(/zspair (\S+) (\S+) (\d+)/g)) {
    const key = `${m[1]} ${m[2]}`;
    totals.set(key, (totals.get(key) || 0) + Number(m[3]));
  }
  return totals;
}

// [rc4l] The n pairs run most, most first, as lines "<first> <second> <count> <share of every pair run>".
export function topPairs(totals, n) {
  const all = [...totals.values()].reduce((a, b) => a + b, 0);
  return [...totals.entries()].sort((a, b) => b[1] - a[1] || (a[0] < b[0] ? -1 : 1)).slice(0, n)
    .map(([k, v]) => `${k} ${v} ${((100 * v) / all).toFixed(1)}%`);
}

// [rc4l] Every trial's name, in name order.
export function trialNames(dir = TRIALS_DIR, list = (d) => fs.readdirSync(d, { withFileTypes: true })) {
  return list(dir).filter((e) => e.isDirectory() && e.name.startsWith("trial_")).map((e) => e.name).sort();
}

// [rc4l] One trial run offline with its pairs counted, judged as zscripttrial judges it, its counts added to totals.
export function countTrial(spec, totals, { port, compare = compareEachLaunch, judge = judgeLaunchFor, exec = cap.exec } = {}) {
  return compare({ name: `zspairs-${spec.name}`, wad: trialPk3(spec), maps: [spec.map], port, sides: [{ name: "vk", launchCvars: { fua_zs_countpairs: 1 } }],
    judgeLaunch: async (c, inst, label) => {
      const v = await judge(spec)(c, inst, label);
      addPairs(totals, await exec(c, "fua_zs_pairs 0"));
      return v;
    } });
}

// [rc4l] The value after a flag, else the fallback.
export function flagValue(argv, flag, fallback) {
  const i = argv.indexOf(flag);
  return i >= 0 && i + 1 < argv.length ? argv[i + 1] : fallback;
}

if (isMain(import.meta.url)) {
  const argv = process.argv.slice(2);
  const totals = new Map();
  let failed = 0;
  const skip = String(flagValue(argv, "--skip", "")).split(",");
  for (const name of trialNames().filter((n) => !skip.includes(n))) {
    const r = await countTrial(trialSpec(name), totals, { port: Number(flagValue(argv, "--port", 7796)) });
    for (const l of r.lines) console.log(l);
    failed += r.failed;
  }
  for (const l of topPairs(totals, Number(flagValue(argv, "--top", 30)))) console.log(`pair ${l}`);
  const json = flagValue(argv, "--json", null);
  if (json) fs.writeFileSync(json, JSON.stringify(Object.fromEntries(totals), null, 1));
  process.exit(failed ? 1 : 0);
}
