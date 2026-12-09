// [rc4l] The ZScript trial runner: how a trial folder becomes a pk3, and how a log is judged.
import { test } from "node:test";
import assert from "node:assert/strict";
import path from "node:path";
import fs from "node:fs";
import { trialFiles, trialSpec, trialResults, judgeTrialLog, uzdoomScriptErrors, trialArg, runTrialInUzdoom, TRIALS_DIR, SETTLE_TICS } from "../scenarios/zscripttrial.mjs";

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
  assert.deepEqual(s, { name: "x", dir: "/d", what: "x", checks: ["a"], map: "MAP01", settleTics: SETTLE_TICS });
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
  const bad = runTrialInUzdoom(s, { dir, run: () => "Script error, \"t.pk3:zscript.zs\" line 1:\n" });
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /never entered MAP01/);
});

test("every trial in the repository has a trial.json naming what it proves", () => {
  for (const name of fs.readdirSync(TRIALS_DIR)) {
    const s = trialSpec(name);
    assert.ok(s.what && s.what !== name, `${name} says what it proves`);
    assert.ok(trialFiles(s.dir).some((f) => /^zscript(\.|$)/i.test(f.name)), `${name} has a ZSCRIPT lump`);
  }
});
