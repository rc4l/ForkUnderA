// [rc4l] One ZScript trial mod (features/zscript/trials/<trial>) loaded on ours, or with --uzdoom on a UZDoom build: exit 0 when the level starts and every check the trial expects logs a pass.
//
// usage:  node scenarios/zscripttrial.mjs <trial> [--uzdoom]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { pk3, wad, mapLumps, UdmfMap } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, compareOfflineAndOnline, isMain } from "../src/template.mjs";
import { clientAgreement } from "../src/netdiff.mjs";
import { addClient } from "../src/netplay.mjs";
import { scaled } from "../src/timeouts.mjs";
import { pressKey, readMenu, typeText } from "../src/ui.mjs";
import { readHud, hudVerdict } from "../src/hudquads.mjs";
import { runUzdoom, uzdoomEntered } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

export const TRIALS_DIR = fileURLToPath(new URL("../../../src/zandronum/src/features/zscript/trials/", import.meta.url));
// [rc4l] Tics a trial gets after the level starts before its log is read; a trial that needs longer says so in trial.json.
export const SETTLE_TICS = 70;
// [rc4l] Doom's tics a second.
const TICRATE = 35;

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
  return { name, dir, what: spec.what || name, checks: spec.checks || [], map: spec.map || "MAP01", settleTics: spec.settleTics || SETTLE_TICS, warnings: spec.warnings || null, uzdoom: spec.uzdoom || "loads", summon: spec.summon || null, saveload: spec.saveload || null, hosted: spec.hosted || null, room: !!spec.room,
    steps: spec.steps || [], clientChecks: spec.clientChecks || {}, serverChecks: spec.serverChecks || null, netfields: spec.netfields || null, hud: spec.hud || null, predict: spec.predict || null };
}

// [rc4l] A square lit room with four player starts facing east, for a trial that must not depend on the IWAD's map.
export function trialRoom() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (let i = 1; i <= 4; i++) m.thing({ x: 384, y: 320 + i * 64, angle: 0, type: i });
  return wad(mapLumps("MAP01", m));
}

// [rc4l] A trial's folder as a pk3, with its room as maps/MAP01.wad when it asks for one.
export function trialPk3(spec, files = trialFiles) {
  return pk3([...files(spec.dir), ...(spec.room ? [{ name: "maps/MAP01.wad", data: trialRoom() }] : [])]);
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

// [rc4l] What is wrong with a log's check results: a check it expects that failed or logged nothing, and a check that failed though not expected.
export function judgeChecks(checks, results) {
  const faults = [];
  for (const c of checks) {
    const v = results.get(c);
    if (v !== "pass") faults.push(`${c} ${v ? "failed" : "logged nothing"}`);
  }
  for (const [c, v] of results) if (v === "fail" && !checks.includes(c)) faults.push(`${c} failed`);
  return faults;
}

// [rc4l] What is wrong with a trial's log: its checks' faults, and a trial with checks that never logged its end.
export function judgeTrialLog(spec, log) {
  const { results, done } = trialResults(log);
  const faults = judgeChecks(spec.checks, results);
  if (spec.checks.length && !done) faults.push("the trial never logged zstrial done");
  return faults;
}

// [rc4l] The lines in UZDoom's log that say a script failed to compile or aborted, which a trial must never print.
export function uzdoomScriptErrors(log) {
  return String(log).split(/\r?\n/).filter((l) => /Script error|ZScript error|Execution could not continue|VM execution aborted|JIT error|, line \d+: /i.test(l));
}

export const verdict = (label, faults, pass) => ({ line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${pass}`, failed: faults.length ? 1 : 0 });
export const readLog = (f) => (f && fs.existsSync(f) ? fs.readFileSync(f, "utf8") : "");

// [rc4l] A trial's player steps as one UZDoom console chain, each typed command as itself and each wait as `wait`; a pressed key has no console form and is left out.
export function uzdoomStepChain(steps = []) {
  return steps.filter((s) => (s.role || "player") === "player").map((s) => `${s.exec ? `${s.exec};` : ""}${s.tics ? `wait ${s.tics};` : ""}`).join("");
}

// [rc4l] The save and load a trial's saveload asks for, as UZDoom's console chain: saved its tics in, then loaded once it settled.
export function uzdoomSaveLoadChain(spec) {
  if (!spec.saveload) return "";
  return `wait ${spec.saveload.saveAfterTics};save zstrial;wait ${spec.settleTics};load zstrial;`;
}

// [rc4l] The texts a read step expects that the screen's text does not hold, case aside, each as a fault naming who read it.
export function missingText(lines, expected, who) {
  const seen = lines.join("\n").toLowerCase();
  return expected.filter((t) => !seen.includes(t.toLowerCase())).map((t) => `${who} read no "${t}" on its screen`);
}

// [rc4l] A mod folder packed and played in UZDoom for its tics, with any extra command-line arguments; its log, and what went wrong before any check: a level never entered or a script that failed.
export function playModInUzdoom(spec, { dir = fs.mkdtempSync(path.join(os.tmpdir(), `zstrial-${spec.name}-uz-`)), run = runUzdoom, extra = [] } = {}) {
  const file = path.join(dir, `${spec.name}.pk3`);
  fs.writeFileSync(file, trialPk3(spec));
  // [rc4l] With "uzdoom": "steps" the player's steps run there too, typed as ours types them, a second in as ours runs them once the level settled.
  const steps = spec.uzdoom === "steps" ? uzdoomStepChain(spec.steps) : "";
  const summon = spec.summon ? `summon ${spec.summon};` : "";
  const start = steps ? `wait ${TICRATE};` : summon ? "wait 2;" : "";
  // [rc4l] A save goes in the run's own folder, never the user's save directory.
  const runDir = path.join(dir, "run");
  const saves = spec.saveload ? ["-savedir", `"${runDir}"`] : [];
  const log = run({ pk3: file, map: spec.map, chain: `${start}${summon}${steps}${uzdoomSaveLoadChain(spec)}wait ${spec.settleTics};quit`, dir: runDir, timeoutMs: 90000, extra: [...saves, ...extra] });
  return { log, faults: [...(uzdoomEntered(log, spec.map) ? [] : [`UZDoom never entered ${spec.map}`]), ...uzdoomScriptErrors(log)] };
}

// [rc4l] The trial in UZDoom, judged by its log: the level must start, no script may fail, and every expected check must pass; a trial UZDoom must refuse passes on a script error instead.
export function runTrialInUzdoom(spec, opts = {}) {
  const { log, faults } = playModInUzdoom(spec, opts);
  if (spec.uzdoom === "error") return verdict(`${spec.name} uzdoom`, uzdoomScriptErrors(log).length ? [] : ["UZDoom took the mod without a script error"], "UZDoom refuses the mod");
  // [rc4l] A trial whose checks need input UZDoom's console cannot send, a pressed key or typed text, is held only to UZDoom taking the mod.
  if (spec.uzdoom === "compiles") return verdict(`${spec.name} uzdoom`, faults, "UZDoom takes the mod and enters the level");
  return verdict(`${spec.name} uzdoom`, [...faults, ...judgeTrialLog(spec, log)], spec.what);
}

// [rc4l] A trial's player steps on a launch without a server, those naming another role left to netplay; a read step's missing texts come back as faults.
export async function runLaunchSteps(c, steps, { exec = cap.exec, waitTics = cap.waitTics, press = pressKey, read = readMenu, type = typeText } = {}) {
  const faults = [];
  for (const s of steps.filter((s) => (s.role || "player") === "player")) {
    if (s.exec) await exec(c, s.exec);
    if (s.key) await press(c, s.key);
    if (s.type) await type(c, s.type);
    if (s.read) faults.push(...missingText((await read(c)).lines.map((l) => l.text), s.read, "the player"));
    if (s.tics) await waitTics(c, s.tics);
  }
  return faults;
}

// [rc4l] A trial's HUD judge for trial.json's hud: the offline run's script HUD is the reference, which must have quads, and each hosted client of hud.roles must draw it alike.
export function hudJudge(spec, { read = readHud } = {}) {
  let reference = null;
  return {
    async offline(c) {
      reference = await read(c);
      return reference.quads.length ? [] : ["its script HUD drew nothing"];
    },
    async hosted(set, label) {
      const out = [];
      for (const cl of set.clients.filter((cl) => spec.hud.roles.includes(cl.role))) {
        const name = `${label} ${cl.role} player ${cl.player} HUD`;
        out.push(reference ? hudVerdict(name, reference, await read(cl.c), { tolerance: spec.hud.tolerance ?? 0.5 }) : { line: `FAIL ${name}: no offline HUD to match`, failed: 1 });
      }
      return out;
    },
  };
}

// [rc4l] One client's prediction tally (net.predict) as a PASS or FAIL line: it must have compared corrections, with no more than `missed` a unit or more off, and none worse than worstXY and worstZ map units.
export function predictVerdict(label, tally, { worstXY = 0, worstZ = 0, missed = 0 } = {}) {
  const t = tally || {};
  const faults = [];
  if (!t.compared) faults.push("it compared no corrections");
  else {
    if (t.missed > missed) faults.push(`${t.missed} of ${t.compared} corrections a unit or more off`);
    if (t.worstXY > worstXY) faults.push(`worst XY ${t.worstXY}`);
    if (t.worstZ > worstZ) faults.push(`worst Z ${t.worstZ}`);
  }
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: ${t.compared} corrections, worst XY ${t.worstXY}, Z ${t.worstZ}`, failed: 0 };
}

// [rc4l] A trial's prediction judge for trial.json's predict: each hosted client of predict.roles clears its tally before the steps and is held to predictVerdict after them.
export function predictJudge(spec) {
  const of = (set) => set.clients.filter((cl) => spec.predict.roles.includes(cl.role));
  return {
    // [rc4l] Only the configurations predict.configs names, when it names any: under loss the server misses commands and no prediction holds.
    judges: (config) => !spec.predict.configs || spec.predict.configs.includes(config.name),
    async begin(set) {
      for (const cl of of(set)) await cl.c.rpc("net.predict", { clear: true });
    },
    async end(set, label) {
      const out = [];
      for (const cl of of(set)) out.push(predictVerdict(`${label} ${cl.role} player ${cl.player} prediction`, await cl.c.rpc("net.predict", {}), spec.predict));
      return out;
    },
  };
}

// [rc4l] The trial on ours: launched into its map, its class summoned, its player steps run, given its tics, saved and loaded when it asks, then judged by the engine's log and the load warnings fua_zs_warnings lists.
export function judgeLaunchFor(spec, exec = cap.exec, waitTics = cap.waitTics, press = pressKey, hud = null, read = readMenu) {
  return async (c, inst, label) => {
    const files = [inst.log, inst.stdioLog];
    const marks = () => files.map((f) => readLog(f).length);
    const since = (at) => files.map((f, i) => readLog(f).slice(at[i])).join("\n");
    const log = () => since([0, 0]);
    if (spec.summon) await exec(c, `summon ${spec.summon}`);
    const faults = await runLaunchSteps(c, spec.steps || [], { exec, waitTics, press, read });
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
    if (hud) faults.push(...await hud.offline(c));
    return verdict(`${spec.name} ${label}`, [...judgeTrialLog(spec, log()), ...judgeWarnings(spec, warnings), ...faults], spec.what);
  };
}

// [rc4l] A hosted trial's netplay configurations as trial.json's hosted lists them, one object standing for one named "hosted": players, observers, per-client lag and loss, and a late joiner.
export function hostedConfigs(spec) {
  if (!spec.hosted) return [];
  const list = Array.isArray(spec.hosted) ? spec.hosted : [{ name: "hosted", ...spec.hosted }];
  return list.map((h) => ({ name: h.name, players: h.players ?? 1, observers: h.observers ?? 0, ...(h.lag ? { lag: h.lag } : {}), ...(h.loss ? { loss: h.loss } : {}), lateJoin: !!h.lateJoin }));
}

// [rc4l] A trial's steps in a netgame: each run on every member of its role (the server for "server", players when it names none), a command typed in the console, a letter key pressed or the screen read, then the tics it asks for; a read's missing texts come back as faults.
export async function runTrialSteps(set, steps, { exec = cap.exec, waitTics = cap.waitTics, press = pressKey, read = readMenu, type = typeText } = {}) {
  const faults = [];
  for (const s of steps) {
    const members = s.role === "server" ? [set.server] : set.clients.filter((c) => c.role === (s.role || "player"));
    for (const m of members) {
      if (s.exec) await exec(m.c, s.exec);
      if (s.key) await press(m.c, s.key);
      if (s.type) await type(m.c, s.type);
      if (s.read) faults.push(...missingText((await read(m.c)).lines.map((l) => l.text), s.read, `${m.role} player ${m.player}`));
    }
    if (s.tics) await waitTics(set.server.c, s.tics);
  }
  return faults;
}

const logOf = (m) => [m.inst?.log, m.inst?.stdioLog].map(readLog).join("\n");

// [rc4l] Each mod's script warning counts as a log's load summaries give them, "mod.pk3: 1 refused call", which is what a server's launcher reply carries.
export function summaryLines(log) {
  return [...new Set([...String(log).matchAll(/zscript: ([^:\r\n]+): ([^;\r\n]+); fua_zs_warnings lists them/g)].map((m) => `${m[1].trim()}: ${m[2]}`))];
}

// [rc4l] A hosted trial's browser judge: the first client's server browser queries the server by address and must list the script warning lines the server's log summarised.
export async function browserWarningsVerdict(set, label, { sleep = cap.sleep, timeoutMs = scaled(15000) } = {}) {
  const name = `${label} browser`;
  const expected = summaryLines(logOf(set.server));
  if (!expected.length) return { line: `FAIL ${name}: the server's log summarised no script warnings`, failed: 1 };
  const c = set.clients[0].c;
  const address = `127.0.0.1:${set.gamePort}`;
  await c.rpc("browser.add", { address });
  let got = [];
  for (const deadline = Date.now() + timeoutMs; ; await sleep(250)) {
    const s = ((await c.rpc("browser.list", {}))?.servers || []).find((x) => x.address === address && x.name);
    got = s?.scripts || [];
    if (got.length || Date.now() > deadline) break;
  }
  if (JSON.stringify(got) === JSON.stringify(expected)) return { line: `PASS ${name}: it lists ${got.join("; ")}`, failed: 0 };
  return { line: `FAIL ${name}: it lists ${got.length ? got.join("; ") : "no script warnings"}, the server summarised ${expected.join("; ")}`, failed: 1 };
}

// [rc4l] The trial on a server: given its tics once every client is in, its steps run, a late joiner added when the configuration asks and given the tics again, then judged by the server's log against its own checks when it has them, each client's own checks by role, and each client's world and named script fields held to the server's.
export function judgeHostedFor(spec, { waitTics = cap.waitTics, agreement = clientAgreement, steps = runTrialSteps, join = addClient, hud = null, predict = null, browse = browserWarningsVerdict } = {}) {
  return async (set, label, { config = {} } = {}) => {
    await waitTics(set.server.c, spec.settleTics);
    const judge = predict && predict.judges(config) ? predict : null;
    if (judge) await judge.begin(set);
    const stepFaults = (await steps(set, spec.steps)) || [];
    const predicted = judge ? await judge.end(set, `${spec.name} ${label}`) : [];
    if (config.lateJoin) {
      await join(set, { role: "latejoin" });
      await waitTics(set.server.c, spec.settleTics);
    }
    const own = verdict(`${spec.name} ${label}`, judgeTrialLog({ ...spec, checks: spec.serverChecks || spec.checks }, logOf(set.server)), spec.what);
    const clients = set.clients.filter((c) => spec.clientChecks[c.role]).map((c) =>
      verdict(`${spec.name} ${label} ${c.role} player ${c.player}`, judgeChecks(spec.clientChecks[c.role], trialResults(logOf(c)).results), `its checks pass (${spec.clientChecks[c.role].join(", ") || "none expected"})`));
    const agreed = await agreement(set.server.c, set.clients, `${spec.name} ${label}`, undefined, spec.netfields ? { netfields: spec.netfields } : {});
    const huds = hud ? await hud.hosted(set, `${spec.name} ${label}`) : [];
    const browsed = spec.warnings?.length ? [await browse(set, `${spec.name} ${label}`)] : [];
    const screens = spec.steps.some((s) => s.read) ? [verdict(`${spec.name} ${label} screens`, stepFaults, "each screen read shows the texts it expects")] : [];
    return { lines: [own.line, ...clients.map((v) => v.line), ...agreed.lines, ...huds.map((v) => v.line), ...predicted.map((v) => v.line), ...screens.map((v) => v.line), ...browsed.map((v) => v.line)], failed: own.failed + [...clients, ...huds, ...predicted, ...screens, ...browsed].reduce((n, v) => n + v.failed, 0) + agreed.failed };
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
    // [rc4l] A HUD trial's clients open the offline run's window size, so their HUDs lay out alike.
    const hud = spec.hud ? hudJudge(spec) : null;
    const predict = spec.predict ? predictJudge(spec) : null;
    return { name: `zstrial-${spec.name}`, wad: trialPk3(spec), maps: [spec.map], sides: [{ name: "vk" }], judgeLaunch: judgeLaunchFor(spec, undefined, undefined, undefined, hud),
      configs: hostedConfigs(spec), judgeNetplay: judgeHostedFor(spec, { hud, predict }), ...(hud ? { clientSize: [1280, 720] } : {}) };
  }, (opts) => (opts.configs.length ? compareOfflineAndOnline(opts) : compareEachLaunch(opts)));
}
