import { AsyncLocalStorage } from "node:async_hooks";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";

// [Doruk-Aksoy] The folders made inside a collectTempDirs call belong to it; the rest wait for the process to end.
const owners = new AsyncLocalStorage();
const loose = new Set();
let exitHooked = false;

// [Doruk-Aksoy] Whether to keep a piece of work's temp folders: when it failed, or when FUACTL_KEEP_TEMP asks for every folder.
export function keepTemp(passed, env = process.env) {
  return !passed || (!!env.FUACTL_KEEP_TEMP && env.FUACTL_KEEP_TEMP !== "0");
}

// [Doruk-Aksoy] Removes the folders unless keepTemp says otherwise, skipping any a running process still holds; the number removed.
export function removeTempDirs(dirs, passed, { env = process.env, rm = fs.rmSync } = {}) {
  if (keepTemp(passed, env)) return 0;
  let removed = 0;
  for (const dir of dirs) {
    try { rm(dir, { recursive: true, force: true }); removed++; } catch { /* [Doruk-Aksoy] A held folder is no reason to fail a run. */ }
  }
  return removed;
}

// [Doruk-Aksoy] Removes the folders made outside any collectTempDirs call when the process ends with code 0.
export function onExit(code, opts) {
  return removeTempDirs(loose, code === 0, opts);
}

// [Doruk-Aksoy] A new empty folder under the system's temp folder, removed once the work that made it passes.
export function tempDir(prefix, { root = os.tmpdir() } = {}) {
  const dir = fs.mkdtempSync(path.join(root, prefix));
  const owner = owners.getStore();
  if (owner) owner.add(dir);
  else {
    loose.add(dir);
    if (!exitHooked) { exitHooked = true; process.on("exit", (code) => onExit(code)); }
  }
  return dir;
}

// [Doruk-Aksoy] Runs fn, returning its value with the folders tempDir made inside it (even beside other calls), for removeTempDirs once its outcome is known.
export async function collectTempDirs(fn) {
  const dirs = new Set();
  const value = await owners.run(dirs, fn);
  return { value, dirs };
}
