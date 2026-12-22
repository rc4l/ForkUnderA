import { test } from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { keepTemp, removeTempDirs, onExit, tempDir, collectTempDirs } from "../src/tempdir.mjs";

const MODULE = new URL("../src/tempdir.mjs", import.meta.url).href;

test("temp folders are kept after a failure or when FUACTL_KEEP_TEMP asks", () => {
  assert.equal(keepTemp(true, {}), false);
  assert.equal(keepTemp(false, {}), true);
  assert.equal(keepTemp(true, { FUACTL_KEEP_TEMP: "1" }), true);
  assert.equal(keepTemp(true, { FUACTL_KEEP_TEMP: "0" }), false);
  assert.equal(keepTemp(true, { FUACTL_KEEP_TEMP: "" }), false);
});

test("passing work's folders are removed, a failure's kept, and a held folder skipped", () => {
  const a = fs.mkdtempSync(path.join(os.tmpdir(), "tempdir-a-")), b = fs.mkdtempSync(path.join(os.tmpdir(), "tempdir-b-"));
  assert.equal(removeTempDirs([a, b], false, { env: {} }), 0);
  assert.ok(fs.existsSync(a) && fs.existsSync(b));
  assert.equal(removeTempDirs([a, b], true, { env: { FUACTL_KEEP_TEMP: "1" } }), 0);
  assert.ok(fs.existsSync(a));
  const rm = (dir, opts) => { if (dir === b) throw new Error("EBUSY"); fs.rmSync(dir, opts); };
  assert.equal(removeTempDirs([a, b], true, { env: {}, rm }), 1);
  assert.ok(!fs.existsSync(a) && fs.existsSync(b));
  assert.equal(removeTempDirs([b], true, { env: {} }), 1);
  assert.ok(!fs.existsSync(b));
});

test("a folder made inside collectTempDirs is its own, even beside another call", async () => {
  const later = (prefix) => new Promise((resolve) => setTimeout(() => resolve(tempDir(prefix)), 5));
  const [one, two] = await Promise.all([
    collectTempDirs(async () => [tempDir("tempdir-one-"), await later("tempdir-one-")]),
    collectTempDirs(async () => [await later("tempdir-two-")]),
  ]);
  assert.deepEqual([...one.dirs], one.value);
  assert.deepEqual([...two.dirs], two.value);
  assert.ok([...one.dirs, ...two.dirs].every((d) => fs.existsSync(d)));
  removeTempDirs([...one.dirs, ...two.dirs], true, { env: {} });
  // [Doruk-Aksoy] Owned folders are not the process's, so its exit leaves them to their owner.
  const kept = await collectTempDirs(() => tempDir("tempdir-owned-"));
  onExit(0, { env: {} });
  assert.ok(fs.existsSync(kept.value));
  removeTempDirs(kept.dirs, true, { env: {} });
});

test("a folder made outside any call goes when the process ends with code 0, under the root asked for", () => {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), "tempdir-root-"));
  const dir = tempDir("loose-", { root });
  assert.equal(path.dirname(dir), root);
  assert.equal(onExit(1, { env: {} }), 0);
  assert.ok(fs.existsSync(dir));
  assert.ok(onExit(0, { env: {} }) >= 1);
  assert.ok(!fs.existsSync(dir));
  fs.rmSync(root, { recursive: true, force: true });
});

test("a process's own exit removes its folders after code 0 and keeps them after a failure", () => {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), "tempdir-exit-"));
  const run = (code, env = {}) => {
    const script = `import { tempDir } from ${JSON.stringify(MODULE)}; console.log(tempDir("child-", { root: ${JSON.stringify(root)} })); process.exitCode = ${code};`;
    const r = spawnSync(process.execPath, ["--input-type=module", "-e", script], { encoding: "utf8", env: { ...process.env, FUACTL_KEEP_TEMP: "", ...env } });
    assert.equal(r.status, code, r.stderr);
    return r.stdout.trim();
  };
  assert.ok(!fs.existsSync(run(0)));
  assert.ok(fs.existsSync(run(1)));
  assert.ok(fs.existsSync(run(0, { FUACTL_KEEP_TEMP: "1" })));
  fs.rmSync(root, { recursive: true, force: true });
});
