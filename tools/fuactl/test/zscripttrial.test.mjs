// [rc4l] The ZScript trial runner: how a trial folder becomes a pk3, and how a log is judged.
import { test } from "node:test";
import assert from "node:assert/strict";
import path from "node:path";
import fs from "node:fs";
import os from "node:os";
import { trialFiles, trialSpec, trialPk3, trialResults, judgeTrialLog, uzdoomScriptErrors, trialArg, runTrialInUzdoom, loadWarnings, judgeWarnings, judgeLaunchFor, trialState, judgeSaveLoad, hostedConfigs, judgeHostedFor, summaryLines, browserWarningsVerdict, runTrialSteps, runLaunchSteps, judgeChecks, hudJudge, predictVerdict, predictJudge, uzdoomStepChain, uzdoomSaveLoadChain, missingText, TRIALS_DIR, SETTLE_TICS } from "../scenarios/zscripttrial.mjs";
import { readPk3, readWad } from "../src/udmf.mjs";

const spec = (checks) => ({ name: "t", checks, what: "w", map: "MAP01", settleTics: 1 });

test("a trial folder packs every file by its path, without trial.json", () => {
  const tree = { "/t": ["zscript.zs", "trial.json", "zscript"], "/t/zscript": ["a.zs"] };
  const list = (d) => tree[d.replace(/\\/g, "/")].map((name) => ({ name, isDirectory: () => !!tree[`${d.replace(/\\/g, "/")}/${name}`] }));
  const files = trialFiles("/t", (f) => `data of ${path.basename(f)}`, list);
  assert.deepEqual(files.map((f) => f.name), ["zscript/a.zs", "zscript.zs"]);
  assert.equal(files[1].data, "data of zscript.zs");
});

test("a spec fills in its defaults", () => {
  const s = trialSpec("x", "/d", () => JSON.stringify({ checks: ["a"] }));
  assert.deepEqual(s, { name: "x", dir: "/d", what: "x", checks: ["a"], map: "MAP01", settleTics: SETTLE_TICS, warnings: null, uzdoom: "loads", summon: null, saveload: null, hosted: null, room: false,
    steps: [], clientChecks: {}, serverChecks: null, netfields: null, hud: null, predict: null });
});

test("a trial asking for a room carries it as maps/MAP01.wad, and one that does not carries its own files alone", () => {
  const files = () => [{ name: "zscript.zs", data: Buffer.from("x") }];
  assert.deepEqual(readPk3(trialPk3({ dir: "/d", room: false }, files)).map((f) => f.name), ["zscript.zs"]);
  const room = readPk3(trialPk3({ dir: "/d", room: true }, files));
  assert.deepEqual(room.map((f) => f.name), ["zscript.zs", "maps/MAP01.wad"]);
  assert.deepEqual(readWad(room[1].data).map((l) => l.name).slice(0, 2), ["MAP01", "TEXTMAP"]);
});

test("a trial's state is each key's last value", () => {
  assert.deepEqual([...trialState("zstrial state hp 100\r\nzstrial state pos 1 2 3\nzstrial state hp 80\nzstrial a pass")], [["hp", "80"], ["pos", "1 2 3"]]);
});

test("a load must print again every state printed after the save, the same", () => {
  assert.deepEqual(judgeSaveLoad("zstrial state hp 80\nzstrial state ticks 9", "zstrial state ticks 9\nzstrial state hp 80"), []);
  assert.deepEqual(judgeSaveLoad("zstrial state hp 80\nzstrial state ticks 9", "zstrial state hp 70"), ["state hp was 80, after the load 70", "state ticks was not printed after the load"]);
  assert.deepEqual(judgeSaveLoad("", "zstrial state hp 70"), ["the trial printed no zstrial state after the save"]);
});

test("ours summons the trial's class, saves, loads and judges the state either side", async () => {
  const lines = [];
  const dir = fs.mkdtempSync(path.join(fs.realpathSync(process.env.TEMP || "/tmp"), "zstrial-sl-"));
  const logFile = path.join(dir, "e.log");
  fs.writeFileSync(logFile, "");
  const say = (t) => fs.appendFileSync(logFile, t + "\n");
  const exec = async (c, text) => { lines.push(text); return ""; };
  let waits = 0;
  const waitTics = async () => { waits++; if (waits > 1) say("zstrial state hp 80"); };
  const s = { ...spec([]), summon: "Runner", saveload: { saveAfterTics: 5 } };
  const r = await judgeLaunchFor(s, exec, waitTics)({}, { log: logFile, stdioLog: null }, "vk");
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(lines, ["summon Runner", "save fuactl_zstrial_t.zds", "load fuactl_zstrial_t.zds"]);
  assert.equal(waits, 3);
});

test("load warnings are read without the mod's name", () => {
  const text = "zscript warning: fua-zstrial-x-0123-template.pk3: refused CVar.SaveConfig (zscript.zs:8)\r\nother\nzscript warning: m.pk3: skipped zscript.zs\n";
  assert.deepEqual(loadWarnings(text), ["refused CVar.SaveConfig (zscript.zs:8)", "skipped zscript.zs"]);
});

test("a trial's warnings must match ours exactly, order aside", () => {
  const s = { warnings: ["skipped zscript.zs", "shadow gameaction (a.zs:1)"] };
  assert.deepEqual(judgeWarnings(s, "zscript warning: m.pk3: shadow gameaction (a.zs:1)\nzscript warning: m.pk3: skipped zscript.zs\n"), []);
  assert.deepEqual(judgeWarnings(s, "zscript warning: m.pk3: skipped zscript.zs\nzscript warning: m.pk3: body F (a.zs:2)\n"), ['no warning "shadow gameaction (a.zs:1)"', 'unexpected warning "body F (a.zs:2)"']);
  assert.deepEqual(judgeWarnings({ warnings: null }, "zscript warning: m.pk3: skipped zscript.zs"), []);
  assert.deepEqual(judgeWarnings({ warnings: ["stub-gameplay Wads.FindLump (a.zs:3)"] }, "zscript warning: m.pk3: stub-gameplay wads.FindLump (a.zs:3)"), []);
});

test("ours is judged by its log and, when the trial expects warnings, by fua_zs_warnings", async () => {
  const s = { ...spec([]), settleTics: 0, warnings: ["skipped zscript.zs"] };
  const asked = [];
  const exec = async (c, text) => { asked.push(text); return "zscript warning: m.pk3: skipped zscript.zs\n"; };
  const c = { rpc: async () => ({ gametic: 0 }), onEvent: () => () => {} };
  const r = await judgeLaunchFor(s, exec)(c, { log: null, stdioLog: null }, "vk");
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(asked, ["fua_zs_warnings"]);
  const none = await judgeLaunchFor({ ...s, warnings: null }, exec)(c, { log: null, stdioLog: null }, "vk");
  assert.equal(none.failed, 0, none.line);
  assert.equal(asked.length, 1);
});

test("every trial's spec reads, and a trial UZDoom must refuse says so", () => {
  for (const name of fs.readdirSync(TRIALS_DIR)) trialSpec(name);
  assert.equal(trialSpec("trial_badsyntax").uzdoom, "error");
  assert.deepEqual(trialSpec("trial_badsyntax").warnings, ["skipped zscript.zs"]);
  assert.deepEqual(hostedConfigs(trialSpec("trial_handler")), [{ name: "hosted", players: 1, observers: 1, lateJoin: false }]);
});

test("the last verdict a check logged is its result", () => {
  const { results, done } = trialResults("zstrial a fail\nzstrial a pass\nzstrial b fail\nzstrial done\n");
  assert.equal(results.get("a"), "pass");
  assert.equal(results.get("b"), "fail");
  assert.ok(done);
});

test("a log passes when every expected check passed and the trial ended", () => {
  assert.deepEqual(judgeTrialLog(spec(["a"]), "zstrial a pass\nzstrial done"), []);
  assert.deepEqual(judgeTrialLog(spec([]), "nothing at all"), []);
});

test("a log fails on a missing, failed or unexpected failing check, and on a trial that never ended", () => {
  assert.deepEqual(judgeTrialLog(spec(["a", "b"]), "zstrial a fail\nzstrial c fail"), ["a failed", "b logged nothing", "c failed", "the trial never logged zstrial done"]);
});

test("UZDoom's script errors are found in its log", () => {
  assert.deepEqual(uzdoomScriptErrors("ok\nScript error, \"x.pk3:zscript.zs\" line 3:\nfine"), ["Script error, \"x.pk3:zscript.zs\" line 3:"]);
  assert.deepEqual(uzdoomScriptErrors("all clear"), []);
  assert.deepEqual(uzdoomScriptErrors("t.pk3:zscript/lang.zs, line 59: Invalid qualifiers"), ["t.pk3:zscript/lang.zs, line 59: Invalid qualifiers"]);
  assert.equal(uzdoomScriptErrors("H.WorldLoaded: Unexpected JIT error: Unknown REGT").length, 1);
});

test("the trial is the first word that is no flag, flag value or port", () => {
  assert.equal(trialArg(["--engine", "e.exe", "7800", "trial_lang", "--uzdoom"]), "trial_lang");
  assert.equal(trialArg(["--uzdoom"]), null);
});

test("UZDoom's run is judged by its log", () => {
  const dir = fs.mkdtempSync(path.join(fs.realpathSync(process.env.TEMP || "/tmp"), "zstrial-test-"));
  const s = trialSpec("trial_empty");
  const entered = "Execution of the map MAP01 begins\n";
  const ok = runTrialInUzdoom(s, { dir, run: () => "\nMAP01 - Entryway\n" + entered });
  assert.equal(ok.failed, 0, ok.line);
  let chain = null;
  runTrialInUzdoom({ ...s, summon: "Runner" }, { dir, run: (o) => { chain = o.chain; return entered; } });
  assert.match(chain, /^wait 2;summon Runner;wait \d+;quit$/);
  const steps = [{ exec: "+jump", tics: 3 }, { exec: "-jump" }, { key: "k", tics: 5 }, { role: "observer", exec: "spynext" }];
  runTrialInUzdoom({ ...s, steps }, { dir, run: (o) => { chain = o.chain; return entered; } });
  assert.match(chain, /^wait \d+;quit$/);
  runTrialInUzdoom({ ...s, steps, uzdoom: "steps" }, { dir, run: (o) => { chain = o.chain; return entered; } });
  assert.match(chain, /^wait 35;\+jump;wait 3;-jump;wait 5;wait \d+;quit$/);
  let extra = null;
  runTrialInUzdoom({ ...s, saveload: { saveAfterTics: 20 }, settleTics: 9 }, { dir, run: (o) => { chain = o.chain; extra = o.extra; return entered; } });
  assert.equal(chain, "wait 20;save zstrial;wait 9;load zstrial;wait 9;quit");
  assert.equal(extra[0], "-savedir");
  assert.equal(extra[1], `"${path.join(dir, "run")}"`);
  const bad = runTrialInUzdoom(s, { dir, run: () => "Script error, \"t.pk3:zscript.zs\" line 1:\n" });
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /never entered MAP01/);
  assert.equal(runTrialInUzdoom({ ...s, uzdoom: "compiles" }, { dir, run: () => "\nMAP01 - Entryway\n" + entered }).failed, 0);
  assert.equal(runTrialInUzdoom({ ...s, uzdoom: "compiles" }, { dir, run: () => "Script error, \"t.pk3:zscript.zs\" line 1:\nMAP01 - Entryway\n" + entered }).failed, 1);
  const refuse = trialSpec("trial_badsyntax");
  assert.equal(runTrialInUzdoom(refuse, { dir, run: () => "Script error, \"t.pk3:zscript.zs\" line 6:\n" }).failed, 0);
  assert.match(runTrialInUzdoom(refuse, { dir, run: () => "\nMAP01 - Entryway\n" + entered }).line, /without a script error/);
});

test("every trial in the repository has a trial.json naming what it proves", () => {
  for (const name of fs.readdirSync(TRIALS_DIR)) {
    const s = trialSpec(name);
    assert.ok(s.what && s.what !== name, `${name} says what it proves`);
    assert.ok(trialFiles(s.dir).some((f) => /^zscript(\.|$)/i.test(f.name)), `${name} has a ZSCRIPT lump`);
  }
});

test("a hosted trial plays each configuration it lists, or one named hosted", () => {
  assert.deepEqual(hostedConfigs({}), []);
  assert.deepEqual(hostedConfigs({ hosted: { players: 2 } }), [{ name: "hosted", players: 2, observers: 0, lateJoin: false }]);
  assert.deepEqual(hostedConfigs({ hosted: { observers: 1 } }), [{ name: "hosted", players: 1, observers: 1, lateJoin: false }]);
  assert.deepEqual(hostedConfigs({ hosted: [{ name: "lan", observers: 1, lateJoin: true }, { name: "lossy", observers: 1, loss: "0,10", lag: "50" }] }),
    [{ name: "lan", players: 1, observers: 1, lateJoin: true }, { name: "lossy", players: 1, observers: 1, lag: "50", loss: "0,10", lateJoin: false }]);
});

test("a check fails when it failed or logged nothing, or failed unexpected", () => {
  const results = new Map([["a", "pass"], ["b", "fail"], ["c", "fail"]]);
  assert.deepEqual(judgeChecks(["a"], results), ["b failed", "c failed"]);
  assert.deepEqual(judgeChecks(["a", "b", "d"], new Map([["a", "pass"], ["b", "fail"]])), ["b failed", "d logged nothing"]);
});

test("a hosted read step reads each member of its role and names who missed a text", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }, { c: "o", role: "observer", player: 1 }] };
  const read = async (c) => ({ lines: [{ text: c === "p" ? "Taps 1" : "nothing" }] });
  assert.deepEqual(await runTrialSteps(set, [{ read: ["Taps"] }, { role: "observer", read: ["Taps"] }], { read }), ['observer player 1 read no "Taps" on its screen']);
});

test("a trial's steps run on their role's members, then wait their tics", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player" }, { c: "o", role: "observer" }, { c: "p2", role: "player" }] };
  const did = [];
  await runTrialSteps(set, [{ exec: "bind k netevent ping" }, { role: "player", key: "k", tics: 35 }, { role: "server", exec: "say hi" }, { role: "observer", key: "j" }, { role: "observer", type: "hi" }],
    { exec: async (c, t) => did.push(`${c} exec ${t}`), press: async (c, k) => did.push(`${c} key ${k}`), waitTics: async (c, n) => did.push(`${c} wait ${n}`), type: async (c, t) => did.push(`${c} type ${t}`) });
  assert.deepEqual(did, ["p exec bind k netevent ping", "p2 exec bind k netevent ping", "p key k", "p2 key k", "s wait 35", "s exec say hi", "o key j", "o type hi"]);
});

test("a launch runs a trial's player steps and leaves the other roles' to netplay", async () => {
  const did = [];
  await runLaunchSteps("c", [{ exec: "bind k netevent ping" }, { role: "player", key: "k", tics: 35 }, { role: "server", exec: "say hi" }, { role: "observer", key: "j" }, { type: "hi" }],
    { exec: async (c, t) => did.push(`${c} exec ${t}`), press: async (c, k) => did.push(`${c} key ${k}`), waitTics: async (c, n) => did.push(`${c} wait ${n}`), type: async (c, t) => did.push(`${c} type ${t}`) });
  assert.deepEqual(did, ["c exec bind k netevent ping", "c key k", "c wait 35", "c type hi"]);
  const read = async () => ({ lines: [{ text: "TRIAL OPTIONS" }, { text: "Taps 1" }] });
  assert.deepEqual(await runLaunchSteps("c", [{ read: ["Trial options", "taps", "Never"] }], { read }), ['the player read no "Never" on its screen']);
  const pressed = [];
  const r = await judgeLaunchFor({ ...spec([]), settleTics: 0, steps: [{ key: "k" }] }, async () => "", async () => {}, async (c, k) => pressed.push(k))({}, { log: null, stdioLog: null }, "vk");
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(pressed, ["k"]);
});

test("a hosted trial is judged by the server's log and each client's agreement", async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "zstrial-hosted-"));
  const log = path.join(dir, "server.log");
  fs.writeFileSync(log, "zstrial a pass\nzstrial done\n");
  const set = { server: { c: "sc", inst: { log, stdioLog: null } }, clients: [{ c: "cc", role: "observer", player: 1 }] };
  let waited = 0;
  const agree = async (sc, clients, label) => ({ lines: [`PASS ${label} observer`], failed: 0 });
  const none = async () => {};
  const judge = judgeHostedFor({ ...spec(["a"]), name: "t", steps: [], clientChecks: {} }, { waitTics: async (c, n) => { waited = n; }, agreement: agree, steps: none });
  const r = await judge(set, "MAP01 hosted");
  assert.equal(waited, 1);
  assert.deepEqual(r.lines, ["PASS t MAP01 hosted: w", "PASS t MAP01 hosted observer"]);
  assert.equal(r.failed, 0);
  const differ = async () => ({ lines: ["FAIL x"], failed: 1 });
  const bad = await judgeHostedFor({ ...spec(["a", "b"]), name: "t", steps: [], clientChecks: {} }, { waitTics: none, agreement: differ, steps: none })(set, "MAP01 hosted");
  assert.equal(bad.failed, 2);
  const own = await judgeHostedFor({ ...spec(["a", "b"]), name: "t", steps: [], clientChecks: {}, serverChecks: ["a"] }, { waitTics: none, agreement: agree, steps: none })(set, "MAP01 hosted");
  assert.equal(own.failed, 0, own.lines.join("\n"));
  const reads = [{ read: ["Taps"] }];
  const unread = await judgeHostedFor({ ...spec(["a"]), name: "t", steps: reads, clientChecks: {} }, { waitTics: none, agreement: agree, steps: async () => ['observer player 1 read no "Taps" on its screen'] })(set, "MAP01 hosted");
  assert.equal(unread.failed, 1);
  assert.match(unread.lines.at(-1), /^FAIL t MAP01 hosted screens: observer player 1 read no "Taps"/);
  const shown = await judgeHostedFor({ ...spec(["a"]), name: "t", steps: reads, clientChecks: {} }, { waitTics: none, agreement: agree, steps: async () => [] })(set, "MAP01 hosted");
  assert.match(shown.lines.at(-1), /^PASS t MAP01 hosted screens/);
});

test("a server's script warning lines are its log's load summaries without their prefix and hint", () => {
  const log = "\x1cIzscript: mod.pk3: 1 refused call, 2 gameplay stubs; fua_zs_warnings lists them\nzscript: mod.pk3: 1 refused call, 2 gameplay stubs; fua_zs_warnings lists them\nzscript: other.pk3: 1 skipped lump; fua_zs_warnings lists them\n";
  assert.deepEqual(summaryLines(log), ["mod.pk3: 1 refused call, 2 gameplay stubs", "other.pk3: 1 skipped lump"]);
  assert.deepEqual(summaryLines("nothing"), []);
});

test("a hosted trial with warnings asks the first client's browser for the server's and judges what it lists", async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "zstrial-browse-"));
  const log = path.join(dir, "server.log");
  fs.writeFileSync(log, "zscript: mod.pk3: 1 refused call; fua_zs_warnings lists them\n");
  const calls = [];
  const client = (lists) => ({ rpc: async (cmd, args) => { calls.push(cmd); return cmd === "browser.list" ? { servers: lists.shift() || [] } : { ok: true }; } });
  const setOf = (c, serverLog = log) => ({ gamePort: 10670, server: { inst: { log: serverLog, stdioLog: null } }, clients: [{ c }] });
  const at = "127.0.0.1:10670";
  const ok = await browserWarningsVerdict(setOf(client([[], [{ address: at, name: "s", scripts: ["mod.pk3: 1 refused call"] }]])), "t", { sleep: async () => {} });
  assert.equal(ok.failed, 0, ok.line);
  assert.deepEqual(calls, ["browser.add", "browser.list", "browser.list"]);
  const wrong = await browserWarningsVerdict(setOf(client([[{ address: at, name: "s", scripts: ["x"] }]])), "t", { sleep: async () => {} });
  assert.match(wrong.line, /^FAIL t browser: it lists x, the server summarised mod.pk3: 1 refused call/);
  const none = await browserWarningsVerdict(setOf(client([])), "t", { sleep: async () => {}, timeoutMs: 0 });
  assert.match(none.line, /it lists no script warnings/);
  const quiet = path.join(dir, "quiet.log");
  fs.writeFileSync(quiet, "");
  assert.match((await browserWarningsVerdict(setOf(client([]), quiet), "t")).line, /summarised no script warnings/);
  const judged = await judgeHostedFor({ ...spec([]), name: "t", steps: [], clientChecks: {}, warnings: ["refused x"] }, { waitTics: async () => {}, agreement: async () => ({ lines: [], failed: 0 }), steps: async () => {}, browse: async (s, label) => ({ line: `FAIL ${label} browser`, failed: 1 }) })(setOf(client([])), "MAP01 hosted");
  assert.equal(judged.failed, 1);
  assert.equal(judged.lines.at(-1), "FAIL t MAP01 hosted browser");
});

test("a hosted trial adds its late joiner, judges each client's own checks and passes its script fields to netdiff", async () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "zstrial-hosted-"));
  const write = (name, text) => { const f = path.join(dir, name); fs.writeFileSync(f, text); return { log: f, stdioLog: null }; };
  const set = { server: { c: "sc", inst: write("server.log", "zstrial a pass\nzstrial done\n") }, clients: [{ c: "pc", role: "player", player: 0, inst: write("player.log", "zstrial pong pass\n") }] };
  const joined = [], waits = [];
  let extra = null;
  const join = async (s, spec2) => { joined.push(spec2.role); const c = { c: "lc", role: "latejoin", player: 1, inst: write("late.log", "zstrial pong fail\n") }; s.clients.push(c); return c; };
  const agree = async (sc, clients, label, diff, x) => { extra = x; return { lines: clients.map((c) => `PASS ${label} ${c.role}`), failed: 0 }; };
  const s = { ...spec(["a"]), name: "t", steps: [], clientChecks: { player: ["pong"], latejoin: ["pong"] }, netfields: { "P.f": "all" } };
  const r = await judgeHostedFor(s, { waitTics: async (c, n) => waits.push(n), agreement: agree, steps: async () => {}, join })(set, "MAP01 lan", { config: { lateJoin: true } });
  assert.deepEqual(joined, ["latejoin"]);
  assert.deepEqual(waits, [1, 1]);
  assert.deepEqual(extra, { netfields: { "P.f": "all" } });
  assert.deepEqual(r.lines, ["PASS t MAP01 lan: w", "PASS t MAP01 lan player player 0: its checks pass (pong)", "FAIL t MAP01 lan latejoin player 1: pong failed",
    "PASS t MAP01 lan player", "PASS t MAP01 lan latejoin"]);
  assert.equal(r.failed, 1);
});

test("a HUD trial holds each hosted client of its roles to the offline run's script HUD, which must have quads", async () => {
  const q = { m: "STBAR", x: 0, y: 0, w: 10, h: 10, r: 1, g: 1, b: 1, a: 1, t: 0, k: 0, bl: 0, s: 1 };
  const huds = { off: { w: 1280, h: 720, recorded: true, quads: [q] }, pc: { w: 1280, h: 720, recorded: true, quads: [q] }, oc: { w: 1280, h: 720, recorded: true, quads: [{ ...q, x: 3 }] } };
  const read = async (c) => huds[c];
  const s = { hud: { roles: ["player", "observer"] } };
  const set = { clients: [{ c: "pc", role: "player", player: 0 }, { c: "oc", role: "observer", player: 1 }, { c: "lc", role: "latejoin", player: 2 }] };
  const early = hudJudge(s, { read });
  assert.deepEqual(await early.hosted(set, "t MAP01 hosted"), [{ line: "FAIL t MAP01 hosted player player 0 HUD: no offline HUD to match", failed: 1 }, { line: "FAIL t MAP01 hosted observer player 1 HUD: no offline HUD to match", failed: 1 }]);
  const judge = hudJudge(s, { read });
  assert.deepEqual(await judge.offline("off"), []);
  const lines = (await judge.hosted(set, "t MAP01 hosted")).map((v) => v.line);
  assert.deepEqual(lines, ["PASS t MAP01 hosted player player 0 HUD: its HUD matches, 1 quads", "FAIL t MAP01 hosted observer player 1 HUD: its HUD differs (reference/this): quad 0 (STBAR): x 0/3"]);
  const loose = hudJudge({ hud: { roles: ["observer"], tolerance: 4 } }, { read });
  await loose.offline("off");
  assert.equal((await loose.hosted(set, "t"))[0].failed, 0);
  huds.empty = { w: 1280, h: 720, recorded: true, quads: [] };
  assert.deepEqual(await hudJudge(s, { read }).offline("empty"), ["its script HUD drew nothing"]);
});

test("a trial's launch and hosted judges run its HUD judge when it has one", async () => {
  const offline = [], hosted = [];
  const hud = { offline: async (c) => { offline.push(c); return ["its script HUD drew nothing"]; }, hosted: async (set, label) => { hosted.push(label); return [{ line: `FAIL ${label} HUD`, failed: 1 }]; } };
  const r = await judgeLaunchFor({ ...spec([]), settleTics: 0 }, async () => "", async () => {}, async () => {}, hud)("c", { log: null, stdioLog: null }, "vk");
  assert.deepEqual(offline, ["c"]);
  assert.match(r.line, /its script HUD drew nothing/);
  assert.equal(r.failed, 1);
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "zstrial-hud-"));
  const log = path.join(dir, "server.log");
  fs.writeFileSync(log, "zstrial done\n");
  const set = { server: { c: "sc", inst: { log, stdioLog: null } }, clients: [] };
  const h = await judgeHostedFor({ ...spec([]), name: "t", steps: [], clientChecks: {} }, { waitTics: async () => {}, agreement: async () => ({ lines: [], failed: 0 }), steps: async () => {}, hud })(set, "MAP01 hosted");
  assert.deepEqual(hosted, ["t MAP01 hosted"]);
  assert.equal(h.lines.at(-1), "FAIL t MAP01 hosted HUD");
  assert.equal(h.failed, 1);
});

test("a prediction verdict needs compared corrections, and none past its limits", () => {
  assert.deepEqual(predictVerdict("p", { compared: 40, missed: 0, worstXY: 0, worstZ: 0 }), { line: "PASS p: 40 corrections, worst XY 0, Z 0", failed: 0 });
  assert.deepEqual(predictVerdict("p", { compared: 0, missed: 0, worstXY: 0, worstZ: 0 }), { line: "FAIL p: it compared no corrections", failed: 1 });
  assert.deepEqual(predictVerdict("p", null), { line: "FAIL p: it compared no corrections", failed: 1 });
  assert.deepEqual(predictVerdict("p", { compared: 40, missed: 3, worstXY: 2.5, worstZ: 41 }), { line: "FAIL p: 3 of 40 corrections a unit or more off; worst XY 2.5; worst Z 41", failed: 1 });
  assert.equal(predictVerdict("p", { compared: 40, missed: 3, worstXY: 2.5, worstZ: 4 }, { missed: 3, worstXY: 3, worstZ: 4 }).failed, 0);
});

test("a prediction trial clears each client of its roles before the steps and judges them after", async () => {
  const calls = [];
  const tallies = { pc: { compared: 9, missed: 0, worstXY: 0, worstZ: 0 }, oc: { compared: 9, missed: 1, worstXY: 0, worstZ: 3 } };
  const client = (name, role, player) => ({ role, player, c: { rpc: async (m, a) => { calls.push(`${name} ${m} ${JSON.stringify(a)}`); return tallies[name]; } } });
  const set = { clients: [client("pc", "player", 0), client("oc", "observer", 1)] };
  const judge = predictJudge({ predict: { roles: ["player"] } });
  assert.equal(judge.judges({ name: "any" }), true);
  const named = predictJudge({ predict: { roles: ["player"], configs: ["lag"] } });
  assert.deepEqual([named.judges({ name: "lag" }), named.judges({ name: "lossy" })], [true, false]);
  await judge.begin(set);
  const lines = (await judge.end(set, "t MAP01 lag")).map((v) => v.line);
  assert.deepEqual(calls, ['pc net.predict {"clear":true}', "pc net.predict {}"]);
  assert.deepEqual(lines, ["PASS t MAP01 lag player player 0 prediction: 9 corrections, worst XY 0, Z 0"]);
  const order = [];
  const predict = { judges: (config) => config.name === "lag", begin: async () => order.push("begin"), end: async (s, label) => { order.push(`end ${label}`); return [{ line: `FAIL ${label} prediction`, failed: 1 }]; } };
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "zstrial-pred-"));
  const log = path.join(dir, "server.log");
  fs.writeFileSync(log, "zstrial done\n");
  const hosted = judgeHostedFor({ ...spec([]), name: "t", steps: [], clientChecks: {} }, { waitTics: async () => {}, agreement: async () => ({ lines: [], failed: 0 }), steps: async () => order.push("steps"), predict });
  const hostedSet = () => ({ server: { c: "sc", inst: { log, stdioLog: null } }, clients: [] });
  const h = await hosted(hostedSet(), "MAP01 lag", { config: { name: "lag" } });
  assert.deepEqual(order, ["begin", "steps", "end t MAP01 lag"]);
  assert.equal(h.lines.at(-1), "FAIL t MAP01 lag prediction");
  assert.equal(h.failed, 1);
  order.length = 0;
  const lossy = await hosted(hostedSet(), "MAP01 lossy", { config: { name: "lossy" } });
  assert.deepEqual(order, ["steps"]);
  assert.equal(lossy.failed, 0);
});

test("a trial's save and load become UZDoom's console chain, and none without a saveload", () => {
  assert.equal(uzdoomSaveLoadChain({ saveload: { saveAfterTics: 30 }, settleTics: 70 }), "wait 30;save zstrial;wait 70;load zstrial;");
  assert.equal(uzdoomSaveLoadChain({ saveload: null }), "");
});

test("a read misses only the texts no line holds, case aside", () => {
  assert.deepEqual(missingText(["Trial Options", "Taps 3"], ["trial options", "TAPS", "Slider"], "x"), ['x read no "Slider" on its screen']);
  assert.deepEqual(missingText([], [], "x"), []);
});

test("a trial's player steps become one UZDoom console chain, its keys and other roles left out", () => {
  assert.equal(uzdoomStepChain([{ exec: "+user1", tics: 2 }, { tics: 4 }, { key: "k" }, { role: "server", exec: "kill" }]), "+user1;wait 2;wait 4;");
  assert.equal(uzdoomStepChain(), "");
});
