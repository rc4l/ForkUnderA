// [MGOOOOOO] What a server on a player's machine leaves to them: exit 0 when a game started beside one plays as this machine's first account, and, on Windows, when a file the game closed after it started a server can be renamed while that server runs.
// [MGOOOOOO] And, with --config moved, when Continue starts a server on the very build of a wad it ran before, whose copy is in the download folder, though another of its name is open and the first is gone, and joins it.
//
// usage:  node scenarios/hostkeeps.mjs [port] [--config beside|moved]
import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addOffline, readEngineLog } from "../src/netplay.mjs";
import { launchInstance, slashed, stopInstance } from "../src/launch.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { buildUpdatedWad, buildWadDownloadWad } from "./waddownload.mjs";

export const NAME = "zxkept.wad", WAIT_MS = 45000;
const until = async (is, ms = WAIT_MS) => { for (const end = Date.now() + ms; Date.now() < end; await cap.sleep(250)) if (await is()) return true; return false; };
const active = async (c) => (await c.rpc("net.state", {}).catch(() => null))?.connection === "active";

// [MGOOOOOO] The files the game's log says it started servers with, the last start's.
export const startedWith = (log) => String(log).split(/^hosting: -iwad .*$/m).slice(1).pop()?.split("\n").flatMap((l) => /^hosting: {3}-file (.+?)\s*$/.exec(l)?.[1] ?? []) ?? [];

// [MGOOOOOO] The copy of the wad the newest program to write that log opened, as one that restarts onto other files writes over what the last one said.
export const openedCopy = (log) => [...String(log).matchAll(/^ adding (.+), \d+ lumps/gm)].map((m) => m[1]).filter((f) => f.endsWith(NAME)).slice(-1);

export function judgeBeside(label, { copy, hosted, held }, windows = process.platform === "win32") {
  const faults = [...(copy === 0 ? [] : [`a game started beside a server plays as copy ${copy + 1} on this machine, not 1`]),
    ...(!hosted ? ["the game never joined the server it started"] : held ? [`its server keeps a file the game has closed (${held})`] : [])];
  return faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: a game beside a server is copy 1 on this machine, and ${windows ? "a file it closed is free while its own server runs" : "its own server runs (no other system keeps a held file from a new name)"}`;
}

export function judgeMoved(label, { hosted, files, kept, joined }) {
  if (!hosted) return `FAIL ${label}: the game never joined the server it started, so nothing was left to continue`;
  if (files.length !== 1 || !files[0].startsWith(kept)) return `FAIL ${label}: Continue started the server with ${files.join(", ") || "no file"}, not the copy in ${kept}`;
  return joined ? `PASS ${label}: Continue started the server on the copy of the build it ran before, and joined it` : `FAIL ${label}: Continue started the server on the copy of the build it ran before, and the game never got onto it`;
}

async function judgeBesideRun(set, label, port) {
  const userDir = tempDir("hostkeeps-user-"), dir = tempDir("hostkeeps-"), got = {};
  const launch = (o) => launchInstance({ ...o, userDir });
  // [MGOOOOOO] The accounts' folder first, as a machine that has none yet can't have an account taken either.
  fs.mkdirSync(path.join(userDir, "identity"));
  await cap.waitInLevel((await addOffline(set, { args: ["-host", "-port", String(port + 2), "+sv_broadcast", "0"] }, { launch })).c);
  const { c } = await addOffline(set, { args: ["+map", "MAP01"] }, { launch });
  await cap.waitInLevel(c);
  got.copy = (await c.rpc("ui.continue", {})).instance;
  await cap.exec(c, `logfile ${slashed(path.join(dir, "kept.txt"))}`, { quietMs: 200 });
  await cap.exec(c, `fua_hostmap MAP01 port ${port}`, { quietMs: 800 });
  got.hosted = await until(() => active(c));
  await cap.exec(c, "logfile", { quietMs: 200 });
  for (const f of fs.readdirSync(dir)) try { fs.renameSync(path.join(dir, f), path.join(dir, `${f}.moved`)); } catch (e) { got.held = e.code; }
  return judgeBeside(label, got);
}

async function judgeMovedRun(set, label, port) {
  const userDir = tempDir("hostkeeps-user-"), [first, second, store] = ["first", "second", "store"].map((n) => tempDir(`hostkeeps-${n}-`)), old = buildWadDownloadWad(), files = set.files;
  fs.writeFileSync(path.join(first, NAME), old);
  fs.writeFileSync(path.join(second, NAME), buildUpdatedWad());
  const start = (held) => {
    set.files = held;
    return addOffline(set, { args: ["+map", "MAP01"], cvars: { cl_fua_download_dir: slashed(store) } }, { launch: (o) => launchInstance({ ...o, userDir }) });
  };
  const host = await start([path.join(first, NAME)]);
  await cap.waitInLevel(host.c);
  await cap.exec(host.c, `fua_hostmap MAP01 port ${port}`, { quietMs: 800 });
  const got = { hosted: await until(() => active(host.c)), kept: slashed(store), files: [] };
  if (got.hosted) await cap.waitInLevel(host.c);
  await cap.exec(host.c, "quit", { quietMs: 500, maxMs: 15000 }).catch(() => "");
  host.c.close();
  await stopInstance(host.inst);
  set.offline.pop();
  // [MGOOOOOO] The store's place for a build whose plain name another may have (PlanFileResolve).
  const kept = path.join(store, "by-hash", crypto.createHash("md5").update(old).digest("hex"));
  fs.mkdirSync(kept, { recursive: true });
  fs.renameSync(path.join(first, NAME), path.join(kept, NAME));
  const back = await start([]);
  set.files = files;
  await cap.waitInLevel(back.c);
  // [MGOOOOOO] A reload without a map ends at the title, where Continue is offered once the server it was on last is known to be gone.
  await cap.exec(back.c, `wad_reload - ${slashed(path.join(second, NAME))}`, { quietMs: 600 }).catch(() => "");
  await until(async () => { const pill = await back.c.rpc("ui.continue", {}).catch(() => null); return pill?.shown && pill.kind === "hosted"; });
  await cap.send(back.c, "fua_continue").catch(() => {});
  // [MGOOOOOO] In its level, as a game with another build of the map is let on and then refused.
  got.joined = await until(async () => (await active(back.c)) && (await cap.waitInLevel(back.c).then(() => true, () => false))) && (await cap.sleep(2000), await active(back.c));
  const log = readEngineLog(back.inst);
  got.files = startedWith(log);
  if (!got.files.length) got.files = openedCopy(log);
  return judgeMoved(label, got);
}

export async function judgeNetplay(set, label, { config }) {
  const line = await { beside: judgeBesideRun, moved: judgeMovedRun }[config.name](set, label, set.gamePort + 24);
  return { line, failed: line.startsWith("FAIL") ? 1 : 0 };
}

export const CONFIGS = ["beside", "moved"].map((name) => ({ name, players: 0 }));

runScenarioIfMain(import.meta.url, () => ({ name: "hostkeeps", wad: buildWadDownloadWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
