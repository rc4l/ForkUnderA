// [Doruk-Aksoy] `fuactl parity`: every UZDoom parity harness (uzdoom/*parity.mjs) in a child process of its own under a hard time limit, its whole process tree killed when it runs over,
// so one harness that never exits cannot stall a run left unattended (sectorlightparity once printed its results and then hung for two hours).
import fs from "node:fs";
import path from "node:path";
import { spawn, spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";

export const PARITY_DIR = fileURLToPath(new URL("../uzdoom/", import.meta.url));
// [Doruk-Aksoy] Each harness's limit: lightparity, the longest, takes about eight minutes.
export const HARNESS_LIMIT_MS = 20 * 60 * 1000;
// [Doruk-Aksoy] The flags every harness takes, the only ones passed through to them.
export const SHARED_FLAGS = ["port", "api", "uzdoom-backend"];
// [Doruk-Aksoy] What node's --trace-exit prints when process.exit is called, which tells a hang inside exit from one before it.
export const EXIT_TRACE = /Exited the environment with code/;

// [Doruk-Aksoy] The harnesses in `dir` by name (lightparity, ...), sorted, or only those `only` names; a name with no harness throws.
export function parityHarnesses(dir = PARITY_DIR, only = [], list = (d) => fs.readdirSync(d)) {
  const all = list(dir).filter((f) => f.endsWith("parity.mjs")).map((f) => f.slice(0, -4)).sort();
  const missing = only.filter((n) => !all.includes(n));
  if (missing.length) throw new Error(`no parity harness ${missing.join(", ")} (${all.join(", ")})`);
  return only.length ? all.filter((n) => only.includes(n)) : all;
}

// [Doruk-Aksoy] The shared flags among `flags` as a harness's arguments.
export const harnessArgs = (flags) => SHARED_FLAGS.filter((k) => flags[k] !== undefined && flags[k] !== true).flatMap((k) => [`--${k}`, String(flags[k])]);

// [Doruk-Aksoy] A finished harness's verdict: pass on exit 0, fail on any other, hung when the limit stopped it, saying whether it had reached process.exit.
export function harnessOutcome({ code, timedOut, output }) {
  if (timedOut) return { verdict: "hung", note: EXIT_TRACE.test(output) ? "stopped at the limit after reaching process.exit" : "stopped at the limit before reaching process.exit" };
  return code === 0 ? { verdict: "pass", note: "" } : { verdict: "fail", note: `exit ${code}` };
}

// [Doruk-Aksoy] Kills `pid` and everything it started: taskkill's tree on Windows, the process group elsewhere (the child is spawned detached, so it leads one).
export function killTree(pid, { platform = process.platform, run = spawnSync, kill = process.kill } = {}) {
  if (platform === "win32") { run("taskkill", ["/PID", String(pid), "/T", "/F"], { stdio: "ignore" }); return; }
  try { kill(-pid, "SIGKILL"); } catch { /* gone already */ }
}

// [Doruk-Aksoy] Runs one harness, its output written to `log`, and resolves to its exit code, whether the limit stopped it, and the output.
export function runHarness(name, args, { dir = PARITY_DIR, log, limitMs = HARNESS_LIMIT_MS, start = spawn, stop = killTree, platform = process.platform } = {}) {
  return new Promise((resolve) => {
    const child = start(process.execPath, ["--trace-exit", path.join(dir, `${name}.mjs`), ...args], { cwd: path.join(dir, ".."), detached: platform !== "win32", windowsHide: true });
    let output = "", timedOut = false;
    const take = (d) => { output += d; };
    child.stdout.on("data", take);
    child.stderr.on("data", take);
    const timer = setTimeout(() => { timedOut = true; stop(child.pid); }, limitMs);
    child.on("close", (code) => {
      clearTimeout(timer);
      if (log) fs.writeFileSync(log, output);
      resolve({ code, timedOut, output });
    });
  });
}

// [Doruk-Aksoy] One summary line: the harness, its verdict, how long it ran and why, when it did not pass.
export const summaryLine = (name, outcome, ms) => `${name.padEnd(18)} ${outcome.verdict.padEnd(4)} ${(ms / 1000).toFixed(0).padStart(5)} s${outcome.note ? `  ${outcome.note}` : ""}`;
