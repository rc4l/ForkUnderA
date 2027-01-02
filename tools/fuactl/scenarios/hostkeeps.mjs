// [MGOOOOOO] What a server on a player's machine leaves to them: exit 0 when a game started beside one plays as this machine's first account, and, on Windows, when a file the game closed after it started a server can be renamed while that server runs.
//
// usage:  node scenarios/hostkeeps.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addOffline } from "../src/netplay.mjs";
import { launchInstance, slashed } from "../src/launch.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { buildWadDownloadWad } from "./waddownload.mjs";

const WAIT_MS = 45000;
const until = async (is, ms = WAIT_MS) => { for (const end = Date.now() + ms; Date.now() < end; await cap.sleep(250)) if (await is()) return true; return false; };
const active = async (c) => (await c.rpc("net.state", {}).catch(() => null))?.connection === "active";

export function judgeBeside(label, { copy, hosted, held }, windows = process.platform === "win32") {
  const faults = [...(copy === 0 ? [] : [`a game started beside a server plays as copy ${copy + 1} on this machine, not 1`]),
    ...(!hosted ? ["the game never joined the server it started"] : held ? [`its server keeps a file the game has closed (${held})`] : [])];
  return faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: a game beside a server is copy 1 on this machine, and ${windows ? "a file it closed is free while its own server runs" : "its own server runs (no other system keeps a held file from a new name)"}`;
}

async function judgeBesideRun(set, label, port) {
  const userDir = tempDir("hostkeeps-user-"), dir = tempDir("hostkeeps-"), got = {};
  const launch = (o) => launchInstance({ ...o, userDir });
  // [MGOOOOOO] The accounts' folder first, as a machine that has none yet can't have an account taken either.
  fs.mkdirSync(path.join(userDir, "identity"));
  await cap.waitInLevel((await addOffline(set, { args: ["-host", "-port", String(port + 2), "+sv_broadcast", "0"] }, { launch })).c);
  const { c } = await addOffline(set, { args: ["+map", "MAP01"] }, { launch });
  await cap.waitInLevel(c);
  got.copy = (await c.rpc("app.instance", {})).instance;
  await cap.exec(c, `logfile ${slashed(path.join(dir, "kept.txt"))}`, { quietMs: 200 });
  await cap.exec(c, `fua_hostmap MAP01 port ${port}`, { quietMs: 800 });
  got.hosted = await until(() => active(c));
  await cap.exec(c, "logfile", { quietMs: 200 });
  for (const f of fs.readdirSync(dir)) try { fs.renameSync(path.join(dir, f), path.join(dir, `${f}.moved`)); } catch (e) { got.held = e.code; }
  return judgeBeside(label, got);
}

export async function judgeNetplay(set, label) {
  const line = await judgeBesideRun(set, label, set.gamePort + 24);
  return { line, failed: line.startsWith("FAIL") ? 1 : 0 };
}

export const CONFIGS = [{ name: "beside", players: 0 }];

runScenarioIfMain(import.meta.url, () => ({ name: "hostkeeps", wad: buildWadDownloadWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
