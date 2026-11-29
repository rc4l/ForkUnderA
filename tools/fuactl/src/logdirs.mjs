// [Doruk-Aksoy] Each launch's temp folder (fuactl-*: the engine log, its stdio log, the bridge ini, any crash file), and removing the ones whose job is done.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { pidAlive } from "./registry.mjs";

// [Doruk-Aksoy] Who a folder belongs to: the engine it logs and the fuactl process that launched it, written beside the logs at launch.
export const OWNER_FILE = "fuactl-owner.json";
// [Doruk-Aksoy] A finished launch's logs stay this long after their last write while its fuactl still runs, so a judge reading them after the quit finds them.
export const READ_AFTER_MS = 60 * 60 * 1000;
// [Doruk-Aksoy] A crash file, and a folder that names no owner (an older launch's, or a `fuactl uzdoom` run's), stay a day.
export const KEEP_MS = 24 * 60 * 60 * 1000;

export function writeLogDirOwner(logDir, { enginePid, fuactlPid = process.pid }) {
  fs.writeFileSync(path.join(logDir, OWNER_FILE), JSON.stringify({ enginePid, fuactlPid }));
}

// [Doruk-Aksoy] Whether a folder's job is done: { owner, newestMs, crashMs } as readLogDir gives it, its engine gone and nothing left to read.
export function logDirDone({ owner, newestMs, crashMs }, now, isAlive = pidAlive) {
  if (crashMs && now - crashMs < KEEP_MS) return false;
  if (!owner) return now - newestMs >= KEEP_MS;
  if (isAlive(owner.enginePid)) return false;
  return !(isAlive(owner.fuactlPid) && now - newestMs < READ_AFTER_MS);
}

// [Doruk-Aksoy] A folder's owner (null when it names none or the file is unreadable), its newest write and its newest crash file's.
export function readLogDir(full) {
  let owner = null, newestMs = fs.statSync(full).mtimeMs, crashMs = 0;
  for (const n of fs.readdirSync(full)) {
    const st = fs.statSync(path.join(full, n));
    newestMs = Math.max(newestMs, st.mtimeMs);
    if (n.endsWith(".crash")) crashMs = Math.max(crashMs, st.mtimeMs);
    if (n === OWNER_FILE) {
      try { const o = JSON.parse(fs.readFileSync(path.join(full, n), "utf8")); if (Number.isInteger(o.enginePid)) owner = o; } catch { owner = null; }
    }
  }
  return { owner, newestMs, crashMs };
}

// [Doruk-Aksoy] Removes dir's fuactl-* folders whose job is done, returning their names; one in use by another process, or gone already, is skipped.
export function pruneLogDirs({ dir = os.tmpdir(), now = Date.now(), isAlive = pidAlive } = {}) {
  const removed = [];
  let names = [];
  try { names = fs.readdirSync(dir, { withFileTypes: true }).filter((e) => e.isDirectory() && e.name.startsWith("fuactl-")).map((e) => e.name); } catch { return removed; }
  for (const name of names) {
    const full = path.join(dir, name);
    try {
      if (!logDirDone(readLogDir(full), now, isAlive)) continue;
      fs.rmSync(full, { recursive: true, force: true });
      removed.push(name);
    } catch { /* [Doruk-Aksoy] Held open or removed meanwhile: the next launch tries again. */ }
  }
  return removed;
}

// [Doruk-Aksoy] How often a process's launches prune: each launch's profile holds a copy of its IWAD, so a long scenario run fills the disk without it.
export const PRUNE_EVERY_MS = 10 * 60 * 1000;
let lastPruneMs = -Infinity;
// [Doruk-Aksoy] The prune a launch runs when the last one this process ran is PRUNE_EVERY_MS old.
export function prunePeriodically(opts = {}) {
  const now = opts.now ?? Date.now();
  if (now - lastPruneMs < PRUNE_EVERY_MS) return [];
  lastPruneMs = now;
  return pruneLogDirs({ ...opts, now });
}
