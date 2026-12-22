import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { OWNER_FILE, READ_AFTER_MS, KEEP_MS, PRUNE_EVERY_MS, writeLogDirOwner, logDirDone, readLogDir, pruneLogDirs, prunePeriodically } from "../src/logdirs.mjs";
import { tempDir } from "../src/tempdir.mjs";

const NOW = 1_000_000_000_000;
const alive = (...pids) => (pid) => pids.includes(pid);

test("a folder is kept while its engine runs, and for a reader's hour after while its fuactl still does", () => {
  const owner = { enginePid: 10, fuactlPid: 20 };
  assert.equal(logDirDone({ owner, newestMs: NOW - KEEP_MS * 3, crashMs: 0 }, NOW, alive(10)), false, "a live engine keeps it however old");
  assert.equal(logDirDone({ owner, newestMs: NOW - READ_AFTER_MS + 1, crashMs: 0 }, NOW, alive(20)), false);
  assert.equal(logDirDone({ owner, newestMs: NOW - READ_AFTER_MS, crashMs: 0 }, NOW, alive(20)), true);
  assert.equal(logDirDone({ owner, newestMs: NOW, crashMs: 0 }, NOW, alive()), true, "both gone: done at once");
});

test("a crash file keeps its folder a day, and a folder naming no owner goes a day after its last write", () => {
  const owner = { enginePid: 10, fuactlPid: 20 };
  assert.equal(logDirDone({ owner, newestMs: NOW, crashMs: NOW - KEEP_MS + 1 }, NOW, alive()), false);
  assert.equal(logDirDone({ owner, newestMs: NOW, crashMs: NOW - KEEP_MS }, NOW, alive()), true);
  assert.equal(logDirDone({ owner: null, newestMs: NOW - KEEP_MS + 1, crashMs: 0 }, NOW, alive()), false);
  assert.equal(logDirDone({ owner: null, newestMs: NOW - KEEP_MS, crashMs: 0 }, NOW, alive()), true);
});

function scratch() {
  return tempDir("logdirs-test-");
}

function folder(root, name, { owner, files = ["engine-7890.log"], ageMs = 0 } = {}) {
  const full = path.join(root, name);
  fs.mkdirSync(path.join(full, "profile", "iwads", "abc"), { recursive: true });
  for (const f of files) fs.writeFileSync(path.join(full, f), "x");
  fs.writeFileSync(path.join(full, "profile", "iwads", "abc", "freedoom2.wad"), "wad");
  if (owner) writeLogDirOwner(full, owner);
  const at = new Date(NOW - ageMs);
  for (const f of fs.readdirSync(full)) fs.utimesSync(path.join(full, f), at, at);
  fs.utimesSync(full, at, at);
  return full;
}

test("a folder's owner, newest write and newest crash file are read back", () => {
  const root = scratch();
  try {
    const full = folder(root, "fuactl-a", { owner: { enginePid: 5, fuactlPid: 6 }, files: ["engine-7890.log", "engine-7890.log.crash"], ageMs: 5000 });
    const got = readLogDir(full);
    assert.deepEqual(got.owner, { enginePid: 5, fuactlPid: 6 });
    assert.equal(Math.round(got.newestMs), NOW - 5000);
    assert.equal(Math.round(got.crashMs), NOW - 5000);
    fs.writeFileSync(path.join(full, OWNER_FILE), "not json");
    assert.equal(readLogDir(full).owner, null);
    fs.writeFileSync(path.join(full, OWNER_FILE), JSON.stringify({ fuactlPid: 6 }));
    assert.equal(readLogDir(full).owner, null, "an owner without an engine pid names none");
    assert.equal(readLogDir(folder(root, "fuactl-b")).crashMs, 0);
  } finally { fs.rmSync(root, { recursive: true, force: true }); }
});

// [Doruk-Aksoy] Seen 2026-11-30: 30,616 launch folders in the temp folder, the last day's 2,452 each holding a 27.5 MB copy of freedoom2.wad, 63 GB in all.
test("the prune removes the finished launches' folders with their IWAD copies and keeps the rest", () => {
  const root = scratch();
  try {
    folder(root, "fuactl-done", { owner: { enginePid: 1, fuactlPid: 2 } });
    folder(root, "fuactl-running", { owner: { enginePid: 3, fuactlPid: 2 } });
    folder(root, "fuactl-crashed", { owner: { enginePid: 1, fuactlPid: 2 }, files: ["engine-7890.log.crash"] });
    folder(root, "fuactl-old", { ageMs: KEEP_MS });
    folder(root, "fuactl-new");
    folder(root, "other-done", { owner: { enginePid: 1, fuactlPid: 2 } });
    fs.writeFileSync(path.join(root, "fuactl-file"), "a file, not a folder");
    const removed = pruneLogDirs({ dir: root, now: NOW, isAlive: alive(3) }).sort();
    assert.deepEqual(removed, ["fuactl-done", "fuactl-old"]);
    assert.deepEqual(fs.readdirSync(root).sort(), ["fuactl-crashed", "fuactl-file", "fuactl-new", "fuactl-running", "other-done"]);
  } finally { fs.rmSync(root, { recursive: true, force: true }); }
});

test("a missing temp folder prunes nothing, and a folder that can't be read is skipped", () => {
  assert.deepEqual(pruneLogDirs({ dir: path.join(os.tmpdir(), "logdirs-test-missing-folder"), now: NOW }), []);
  const root = scratch();
  try {
    folder(root, "fuactl-done", { owner: { enginePid: 1, fuactlPid: 2 } });
    fs.mkdirSync(path.join(root, "fuactl-broken"));
    const removed = pruneLogDirs({ dir: root, now: NOW, isAlive: () => { throw new Error("no process list"); } });
    assert.deepEqual(removed, []);
    assert.equal(fs.readdirSync(root).length, 2);
  } finally { fs.rmSync(root, { recursive: true, force: true }); }
});

test("launches prune at most once every ten minutes", () => {
  const root = scratch();
  try {
    folder(root, "fuactl-done", { owner: { enginePid: 1, fuactlPid: 2 } });
    assert.deepEqual(prunePeriodically({ dir: root, now: NOW, isAlive: alive() }), ["fuactl-done"]);
    folder(root, "fuactl-done2", { owner: { enginePid: 1, fuactlPid: 2 } });
    assert.deepEqual(prunePeriodically({ dir: root, now: NOW + PRUNE_EVERY_MS - 1, isAlive: alive() }), []);
    assert.deepEqual(prunePeriodically({ dir: root, now: NOW + PRUNE_EVERY_MS, isAlive: alive() }), ["fuactl-done2"]);
  } finally { fs.rmSync(root, { recursive: true, force: true }); }
});

test("the owner file names this process by default", () => {
  const root = scratch();
  try {
    writeLogDirOwner(root, { enginePid: 42 });
    assert.deepEqual(JSON.parse(fs.readFileSync(path.join(root, OWNER_FILE), "utf8")), { enginePid: 42, fuactlPid: process.pid });
  } finally { fs.rmSync(root, { recursive: true, force: true }); }
});
