import { test } from "node:test";
import assert from "node:assert/strict";
import { spawn, spawnSync } from "node:child_process";
import { once } from "node:events";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { nativePaths, needsBuild, ensureNative } from "../src/native.mjs";

test("a helper lives in its own folder, its executable under the build tree's Release", () => {
  const p = nativePaths("stackdump", "/n");
  assert.equal(p.source, path.join("/n", "stackdump", "stackdump.cpp"));
  assert.equal(p.exe, path.join("/n", "stackdump", "build", "Release", "stackdump.exe"));
});

test("a helper is built when missing or older than its source, and not otherwise", () => {
  const p = nativePaths("screencap", "/n");
  assert.equal(needsBuild(p, (f) => (f === p.exe ? null : 5)), true);
  assert.equal(needsBuild(p, (f) => (f === p.exe ? 4 : 5)), true);
  assert.equal(needsBuild(p, (f) => (f === p.exe ? 6 : 5)), false);
});

test("building runs cmake configure then build, and a failure names the helper and its errors", () => {
  const p = nativePaths("screencap", "/n");
  const calls = [];
  const exe = ensureNative("screencap", "cmake", { paths: { ...p, exe: "/nowhere/screencap.exe" }, run: (cm, args) => { calls.push(args[0]); return { status: 0 }; } });
  assert.equal(exe, "/nowhere/screencap.exe");
  assert.deepEqual(calls, ["-S", "--build"]);
  assert.throws(() => ensureNative("screencap", "cmake", { paths: { ...p, exe: "/nowhere/screencap.exe" }, run: () => ({ status: 1, stdout: "x\nerror C2065: nope\n" }) }), /screencap build failed: error C2065/);
  const fresh = path.join(fs.mkdtempSync(path.join(os.tmpdir(), "fuactl-native-")), "screencap.exe");
  fs.writeFileSync(fresh, "");
  assert.equal(ensureNative("screencap", "cmake", { paths: { source: fresh, build: "/b", exe: fresh }, run: () => { throw new Error("must not build"); } }), fresh);
});

// [Doruk-Aksoy] A suite's four hidden engines at normal priority slowed the user's own work; run where hiddenrun is built and as new as its source.
const hiddenrun = nativePaths("hiddenrun");
const hiddenrunBuilt = process.platform === "win32" && fs.existsSync(hiddenrun.exe) && !needsBuild(hiddenrun);
// [Doruk-Aksoy] The program sets itself back to normal first, as the engine's clock calibration and window activation do.
test("hiddenrun holds its program below normal priority when FUACTL_LOW_PRIORITY is 1, even as it sets its own, and leaves it at normal otherwise", { skip: !hiddenrunBuilt && "hiddenrun is not built here" }, () => {
  const priorityWith = (value) => {
    const env = { ...process.env, FUACTL_LOW_PRIORITY: value };
    const child = "const os = require('os'); os.setPriority(os.constants.priority.PRIORITY_NORMAL); console.log(os.getPriority())";
    const r = spawnSync(hiddenrun.exe, [process.execPath, "-e", child], { env, encoding: "utf8" });
    return Number(r.stdout.trim());
  };
  assert.equal(priorityWith("1"), os.constants.priority.PRIORITY_BELOW_NORMAL);
  assert.equal(priorityWith("0"), os.constants.priority.PRIORITY_NORMAL);
});

// [Doruk-Aksoy] Each destroyed desktop left dwm.exe holding handles it never freed, 33k after a day of suites, until a click froze the screen.
const desktopOf = (stderr) => (String(stderr).match(/on desktop (\S+)/) || [])[1];
test("two hidden launches at once run on different pool desktops, never one made for a single launch", { skip: !hiddenrunBuilt && "hiddenrun is not built here" }, async () => {
  const slow = spawn(hiddenrun.exe, [process.execPath, "-e", "setTimeout(() => {}, 1500)"], { stdio: ["ignore", "ignore", "pipe"] });
  let slowErr = "";
  slow.stderr.on("data", (d) => { slowErr += d; });
  for (let i = 0; i < 50 && !desktopOf(slowErr); i++) await new Promise((r) => setTimeout(r, 100));
  const quick = spawnSync(hiddenrun.exe, [process.execPath, "-e", "0"], { encoding: "utf8", timeout: 10000 });
  await once(slow, "exit");
  assert.equal(quick.error, undefined, "a launch returns as its program ends, the keeper it may start holding none of its output");
  assert.match(desktopOf(slowErr), /^fuactl-hidden-slot-\d+$/);
  assert.match(desktopOf(quick.stderr), /^fuactl-hidden-slot-\d+$/);
  assert.notEqual(desktopOf(slowErr), desktopOf(quick.stderr));
});

// [Doruk-Aksoy] One keeper holds the pool for every session's launches.
test("a keeper started while one runs exits at once", { skip: !hiddenrunBuilt && "hiddenrun is not built here" }, async () => {
  spawnSync(hiddenrun.exe, ["--start-keeper"], { timeout: 10000 });
  await new Promise((r) => setTimeout(r, 1000));
  const second = spawnSync(hiddenrun.exe, ["--keep"], { timeout: 5000 });
  assert.equal(second.error, undefined);
  assert.equal(second.status, 0);
});

// [Doruk-Aksoy] A keeper started from a worktree's build folder held it as its working folder, so the worktree could not be removed.
test("the keeper never holds the folder it was started from", { skip: !hiddenrunBuilt && "hiddenrun is not built here" }, async () => {
  const name = `fuactl-keeper-test-${process.pid}`;
  const from = fs.mkdtempSync(path.join(os.tmpdir(), "fuactl-keeper-from-"));
  spawnSync(hiddenrun.exe, ["--start-keeper"], { cwd: from, env: { ...process.env, FUACTL_KEEPER_NAME: name }, timeout: 10000 });
  let pid = 0;
  for (let i = 0; i < 50 && !pid; i++) {
    const row = spawnSync("tasklist", ["/FI", `IMAGENAME eq ${name}.exe`, "/FO", "CSV", "/NH"], { encoding: "utf8" }).stdout;
    pid = Number((row.match(/^"[^"]+","(\d+)"/m) || [])[1] || 0);
    if (!pid) await new Promise((r) => setTimeout(r, 100));
  }
  try {
    assert.ok(pid, "the keeper started");
    assert.doesNotThrow(() => fs.rmdirSync(from));
  } finally {
    if (pid) process.kill(pid);
    await new Promise((r) => setTimeout(r, 500));
    fs.rmSync(path.join(os.tmpdir(), `${name}.exe`), { force: true });
    fs.rmSync(from, { recursive: true, force: true });
  }
});
