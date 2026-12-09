// [rc4l] One ZScript trial mod (features/zscript/trials/<trial>) loaded on ours, or with --uzdoom on a UZDoom build: exit 0 when the level starts and every check the trial expects logs a pass.
//
// usage:  node scenarios/zscripttrial.mjs <trial> [--uzdoom]
//
// A trial is a folder packed as a pk3. Its zscript prints `zstrial <check> pass|fail` per check and `zstrial done` at
// the end; trial.json names the checks that must pass and what the trial proves. A trial.json with "warnings" lists
// the load warnings ours must give, without the mod's name, and "uzdoom": "error" says UZDoom must refuse the mod.
// "summon" names a class the runner summons once the level starts, on both engines, for a trial that drives itself
// from an actor. "saveload": { "saveAfterTics": N } saves N tics after that on ours, then loads the save: every
// `zstrial state <key> <value>` line the trial printed after the save must print again, the same, after the load.
// "hosted": { "players": N, "observers": M } plays it too on a server with N players and M observers: the checks
// must pass in the server's log, and each client's world must agree with the server's (netdiff), with no replication misses.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, compareOfflineAndOnline, isMain } from "../src/template.mjs";
import { clientAgreement } from "../src/netdiff.mjs";
import { runUzdoom, uzdoomEntered } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

export const TRIALS_DIR = fileURLToPath(new URL("../../../src/zandronum/src/features/zscript/trials/", import.meta.url));
// [rc4l] Tics a trial gets after the level starts before its log is read; a trial that needs longer says so in trial.json.
export const SETTLE_TICS = 70;

// [rc4l] Every file under dir as a pk3 entry named by its path from dir, trial.json left out since it describes the trial rather than being part of it.
export function trialFiles(dir, read = fs.readFileSync, list = (d) => fs.readdirSync(d, { withFileTypes: true })) {
  const out = [];
  const walk = (d, prefix) => {
    for (const e of list(d).sort((a, b) => (a.name < b.name ? -1 : 1))) {
      const rel = prefix ? `${prefix}/${e.name}` : e.name;
      if (e.isDirectory()) walk(path.join(d, e.name), rel);
      else if (rel !== "trial.json") out.push({ name: rel, data: read(path.join(d, e.name)) });
    }
  };
  walk(dir, "");
  return out;
}

// [rc4l] A trial's description and expectations from its trial.json, with defaults for what it leaves out.
export function trialSpec(name, dir = path.join(TRIALS_DIR, name), read = fs.readFileSync) {
  const spec = JSON.parse(read(path.join(dir, "trial.json"), "utf8"));
  return { name, dir, what: spec.what || name, checks: spec.checks || [], map: spec.map || "MAP01", settleTics: spec.settleTics || SETTLE_TICS, warnings: spec.warnings || null, uzdoom: spec.uzdoom || "loads", summon: spec.summon || null, saveload: spec.saveload || null };
}

// [rc4l] The state a trial printed as `zstrial state <key> <value>`, each key's last value.
export function trialState(log) {
  return new Map([...String(log).matchAll(/zstrial state (\S+) ([^\r\n]*)/g)].map((m) => [m[1], m[2].trim()]));
}

// [rc4l] What differs between the state a trial printed after its save and after loading it: a key the load did not print again or printed with another value, or no state at all.
export function judgeSaveLoad(before, after) {
  const a = trialState(before), b = trialState(after);
  if (!a.size) return ["the trial printed no zstrial state after the save"];
  const faults = [];
  for (const [k, v] of a) {
    if (!b.has(k)) faults.push(`state ${k} was not printed after the load`);
    else if (b.get(k) !== v) faults.push(`state ${k} was ${v}, after the load ${b.get(k)}`);
  }
  return faults;
}

// [rc4l] The load warnings fua_zs_warnings printed, each without the mod's name the trial cannot know.
export function loadWarnings(text) {
  return [...String(text).matchAll(/zscript warning: [^:\r\n]+: ([^\r\n]+)/g)].map((m) => m[1].trim());
}

// [rc4l] What differs between the warnings a trial expects and those ours gave, order and case aside since an engine spells a name as it first met it: one fault per missing or extra warning.
export function judgeWarnings(spec, text) {
  if (!spec.warnings) return [];
  const left = loadWarnings(text);
  const faults = [];
  for (const w of spec.warnings) {
    const i = left.findIndex((g) => g.toLowerCase() === w.toLowerCase());
    if (i < 0) faults.push(`no warning "${w}"`);
    else left.splice(i, 1);
  }
  for (const w of left) faults.push(`unexpected warning "${w}"`);
  return faults;
}

// [rc4l] Each check's last logged verdict, and whether the trial logged its end.
export function trialResults(log) {
  const text = String(log);
  const results = new Map([...text.matchAll(/zstrial (\S+) (pass|fail)\b/g)].map((m) => [m[1], m[2]]));
  return { results, done: /zstrial done\b/.test(text) };
}

// [rc4l] What is wrong with a trial's log: a check it expects that failed or logged nothing, a check that failed though not expected, and a trial with checks that never logged its end.
export function judgeTrialLog(spec, log) {
  const { results, done } = trialResults(log);
  const faults = [];
  for (const c of spec.checks) {
    const v = results.get(c);
    if (v !== "pass") faults.push(`${c} ${v ? "failed" : "logged nothing"}`);
  }
  for (const [c, v] of results) if (v === "fail" && !spec.checks.includes(c)) faults.push(`${c} failed`);
  if (spec.checks.length && !done) faults.push("the trial never logged zstrial done");
  return faults;
}

// [rc4l] The lines in UZDoom's log that say a script failed to compile or aborted, which a trial must never print.
export function uzdoomScriptErrors(log) {
  return String(log).split(/\r?\n/).filter((l) => /Script error|ZScript error|Execution could not continue|VM execution aborted|JIT error|, line \d+: /i.test(l));
}

export const verdict = (label, faults, pass) => ({ line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${pass}`, failed: faults.length ? 1 : 0 });
export const readLog = (f) => (f && fs.existsSync(f) ? fs.readFileSync(f, "utf8") : "");

// [rc4l] A mod folder packed and played in UZDoom for its tics, with any extra command-line arguments; its log, and what went wrong before any check: a level never entered or a script that failed.
export function playModInUzdoom(spec, { dir = fs.mkdtempSync(path.join(os.tmpdir(), `zstrial-${spec.name}-uz-`)), run = runUzdoom, extra = [] } = {}) {
  const file = path.join(dir, `${spec.name}.pk3`);
  fs.writeFileSync(file, pk3(trialFiles(spec.dir)));
  const summon = spec.summon ? `wait 2;summon ${spec.summon};` : "";
  const log = run({ pk3: file, map: spec.map, chain: `${summon}wait ${spec.settleTics};quit`, dir: path.join(dir, "run"), timeoutMs: 90000, extra });
  return { log, faults: [...(uzdoomEntered(log, spec.map) ? [] : [`UZDoom never entered ${spec.map}`]), ...uzdoomScriptErrors(log)] };
}

// [rc4l] The trial in UZDoom, judged by its log: the level must start, no script may fail, and every expected check must pass; a trial UZDoom must refuse passes on a script error instead.
export function runTrialInUzdoom(spec, opts = {}) {
  const { log, faults } = playModInUzdoom(spec, opts);
  if (spec.uzdoom === "error") return verdict(`${spec.name} uzdoom`, uzdoomScriptErrors(log).length ? [] : ["UZDoom took the mod without a script error"], "UZDoom refuses the mod");
  return verdict(`${spec.name} uzdoom`, [...faults, ...judgeTrialLog(spec, log)], spec.what);
}

// [rc4l] The trial on ours: launched into its map, its class summoned, given its tics, saved and loaded when it asks, then judged by the engine's log and the load warnings fua_zs_warnings lists.
export function judgeLaunchFor(spec, exec = cap.exec, waitTics = cap.waitTics) {
  return async (c, inst, label) => {
    const files = [inst.log, inst.stdioLog];
    const marks = () => files.map((f) => readLog(f).length);
    const since = (at) => files.map((f, i) => readLog(f).slice(at[i])).join("\n");
    const log = () => since([0, 0]);
    if (spec.summon) await exec(c, `summon ${spec.summon}`);
    const faults = [];
    if (spec.saveload) {
      await waitTics(c, spec.saveload.saveAfterTics);
      await exec(c, `save fuactl_zstrial_${spec.name}.zds`);
      const saved = marks();
      await waitTics(c, spec.settleTics);
      const before = since(saved);
      await exec(c, `load fuactl_zstrial_${spec.name}.zds`);
      const loaded = marks();
      await waitTics(c, spec.settleTics);
      faults.push(...judgeSaveLoad(before, since(loaded)));
    } else {
      await waitTics(c, spec.settleTics);
    }
    const warnings = spec.warnings ? await exec(c, "fua_zs_warnings") : "";
    return verdict(`${spec.name} ${label}`, [...judgeTrialLog(spec, log()), ...judgeWarnings(spec, warnings), ...faults], spec.what);
  };
}

// [rc4l] A hosted trial's one netplay configuration, its players and observers as trial.json asks.
export function hostedConfigs(spec) {
  return spec.hosted ? [{ name: "hosted", players: spec.hosted.players ?? 1, observers: spec.hosted.observers ?? 0 }] : [];
}

// [rc4l] The trial on a server: given its tics once every client is in, its checks judged by the server's log, then each client's world held to the server's.
export function judgeHostedFor(spec, waitTics = cap.waitTics, agreement = clientAgreement) {
  return async (set, label) => {
    await waitTics(set.server.c, spec.settleTics);
    const log = [set.server.inst.log, set.server.inst.stdioLog].map(readLog).join("\n");
    const own = verdict(`${spec.name} ${label}`, judgeTrialLog(spec, log), spec.what);
    const agreed = await agreement(set.server.c, set.clients, `${spec.name} ${label}`);
    return { lines: [own.line, ...agreed.lines], failed: own.failed + agreed.failed };
  };
}

// [rc4l] The trial named on the command line: the first word that is neither a flag, a flag's value nor a port.
export function trialArg(argv = process.argv.slice(2)) {
  for (let i = 0; i < argv.length; i++) {
    if (["--engine", "--map", "--config"].includes(argv[i])) i++;
    else if (!argv[i].startsWith("--") && !/^\d+$/.test(argv[i])) return argv[i];
  }
  return null;
}

if (isMain(import.meta.url) && process.argv.includes("--uzdoom")) {
  const name = trialArg();
  if (!name) { console.error("usage: node scenarios/zscripttrial.mjs <trial> [--uzdoom]"); process.exit(2); }
  const r = runTrialInUzdoom(trialSpec(name));
  console.log(r.line);
  process.exit(r.failed);
} else {
  runScenarioIfMain(import.meta.url, () => {
    const spec = trialSpec(trialArg());
    return { name: `zstrial-${spec.name}`, wad: pk3(trialFiles(spec.dir)), maps: [spec.map], sides: [{ name: "vk" }], judgeLaunch: judgeLaunchFor(spec),
      configs: hostedConfigs(spec), judgeNetplay: judgeHostedFor(spec) };
  }, (opts) => (opts.configs.length ? compareOfflineAndOnline(opts) : compareEachLaunch(opts)));
}
