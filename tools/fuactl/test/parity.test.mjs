import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { EventEmitter } from "node:events";
import { parityHarnesses, harnessArgs, harnessOutcome, killTree, runHarness, summaryLine, PARITY_DIR, HARNESS_LIMIT_MS } from "../src/parity.mjs";

const listing = () => ["shots.mjs", "lightparity.mjs", "README.md", "flipparity.mjs", "objparity.mjs"];

test("the harnesses are the parity scripts in the folder, sorted, and --only picks among them", () => {
  assert.deepEqual(parityHarnesses("d", [], listing), ["flipparity", "lightparity", "objparity"]);
  assert.deepEqual(parityHarnesses("d", ["objparity", "flipparity"], listing), ["flipparity", "objparity"]);
  assert.throws(() => parityHarnesses("d", ["sectorlight"], listing), /no parity harness sectorlight \(flipparity, lightparity, objparity\)/);
});

test("the repository's harness folder holds every harness the runner knows", () => {
  const names = parityHarnesses(PARITY_DIR);
  for (const n of ["lightparity", "sectorlightparity", "mirrorlightparity", "modelparity", "objparity", "flipparity", "rollparity", "squareparity", "faceparity", "transparity"]) assert.ok(names.includes(n), n);
  assert.ok(!names.includes("shots"));
});

test("only the flags every harness takes are passed through, and a bare flag is dropped", () => {
  assert.deepEqual(harnessArgs({ port: 7942, api: "opengl", "uzdoom-backend": "vulkan", only: "objparity", "limit-min": 5 }), ["--port", "7942", "--api", "opengl", "--uzdoom-backend", "vulkan"]);
  assert.deepEqual(harnessArgs({ api: true }), []);
});

test("a harness passes on exit 0, fails on any other code, and is hung when the limit stopped it, telling whether it reached process.exit", () => {
  assert.deepEqual(harnessOutcome({ code: 0, timedOut: false, output: "" }), { verdict: "pass", note: "" });
  assert.deepEqual(harnessOutcome({ code: 1, timedOut: false, output: "" }), { verdict: "fail", note: "exit 1" });
  assert.equal(harnessOutcome({ code: null, timedOut: true, output: "(node:1) WARNING: Exited the environment with code 0" }).note, "stopped at the limit after reaching process.exit");
  assert.equal(harnessOutcome({ code: null, timedOut: true, output: "Shots in x" }).note, "stopped at the limit before reaching process.exit");
  assert.equal(harnessOutcome({ code: null, timedOut: true, output: "" }).verdict, "hung");
});

test("a hung harness's tree is killed with taskkill on Windows and by its process group elsewhere", () => {
  const ran = [];
  killTree(42, { platform: "win32", run: (cmd, args) => ran.push([cmd, ...args]) });
  assert.deepEqual(ran, [["taskkill", "/PID", "42", "/T", "/F"]]);
  const killed = [];
  killTree(42, { platform: "linux", kill: (pid, sig) => killed.push([pid, sig]) });
  assert.deepEqual(killed, [[-42, "SIGKILL"]]);
  assert.doesNotThrow(() => killTree(42, { platform: "linux", kill: () => { throw new Error("ESRCH"); } }));
});

// A child process stand-in that says `said` and closes with `code` unless `hang`, when only a kill closes it.
function fakeStart({ said = "", code = 0, hang = false } = {}) {
  const calls = [];
  const start = (exe, args, opts) => {
    const child = new EventEmitter();
    child.pid = 99;
    child.stdout = new EventEmitter();
    child.stderr = new EventEmitter();
    calls.push({ exe, args, opts, child });
    setImmediate(() => {
      child.stdout.emit("data", said);
      child.stderr.emit("data", "");
      if (!hang) child.emit("close", code);
    });
    return child;
  };
  return { start, calls };
}

test("a harness runs under node --trace-exit from the fuactl folder, its output kept and written to its log", async () => {
  const { start, calls } = fakeStart({ said: "PASS vulkan", code: 0 });
  const log = path.join(fs.mkdtempSync(path.join(os.tmpdir(), "parity-test-")), "x.log");
  const r = await runHarness("flipparity", ["--port", "7942"], { dir: "/h/uzdoom", log, start, platform: "win32" });
  assert.deepEqual(r, { code: 0, timedOut: false, output: "PASS vulkan" });
  assert.equal(fs.readFileSync(log, "utf8"), "PASS vulkan");
  assert.equal(calls[0].exe, process.execPath);
  assert.deepEqual(calls[0].args, ["--trace-exit", path.join("/h/uzdoom", "flipparity.mjs"), "--port", "7942"]);
  assert.equal(calls[0].opts.cwd, path.join("/h/uzdoom", ".."));
  assert.equal(calls[0].opts.detached, false);
  assert.equal(calls[0].opts.windowsHide, true);
});

test("a harness that never closes is killed at its limit and resolves as timed out, detached off Windows so its group can be killed", async () => {
  const { start, calls } = fakeStart({ said: "Shots in x", hang: true });
  const stopped = [];
  const r = await runHarness("sectorlightparity", [], { start, limitMs: 5, platform: "linux", stop: (pid) => { stopped.push(pid); calls[0].child.emit("close", null); } });
  assert.deepEqual(stopped, [99]);
  assert.deepEqual(r, { code: null, timedOut: true, output: "Shots in x" });
  assert.equal(calls[0].opts.detached, true);
});

test("the limit covers the longest harness with room, and a summary line names the verdict, the time and why", () => {
  assert.ok(HARNESS_LIMIT_MS >= 15 * 60 * 1000);
  assert.equal(summaryLine("objparity", { verdict: "pass", note: "" }, 61400), "objparity          pass    61 s");
  assert.equal(summaryLine("sectorlightparity", { verdict: "hung", note: "stopped at the limit" }, 1200000), "sectorlightparity  hung  1200 s  stopped at the limit");
});
