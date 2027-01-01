// [rc4l] A hosted map in a wad no client has: exit 0 when a client joining from the browser fetches the wad from the server itself, checks it and plays the server's map, alone and two at once.
// [MGOOOOOO] And, with --config updated, when the client then joins a server with the next build of that wad under the same name, while its engine still has the first one open.
// [MGOOOOOO] And, with --config reloaded, when the server itself went over to that next build with wad_reload before the client came.
//
// usage:  node scenarios/waddownload.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import crypto from "node:crypto";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";
import { addClient, closeNetplay, joinGame, joinThroughBrowser, launchNetplay, readEngineLog } from "../src/netplay.mjs";
import { slashed } from "../src/launch.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { netdiff, diffLines } from "../src/netdiff.mjs";

const flats = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5" };

// [rc4l] A room unlike the IWAD's MAP01, with a dim corner and a clip, so a client on the wrong map differs from the server at once.
export function buildWadDownloadWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 768, 768, { ...flats, lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(512, 512, 704, 704, { ...flats, lightlevel: 112 }, room, () => ({}), () => ({ texturemiddle: "STARTAN2" }));
  for (const [i, y] of [[1, 128], [2, 256], [3, 384], [4, 512]]) m.thing({ x: 128, y, angle: 0, type: i });
  m.thing({ x: 384, y: 384, type: THING.Clip });
  return wad(mapLumps("MAP01", m));
}

// [MGOOOOOO] The host's next build under the same name: a taller, longer room, so its map and its digest both differ.
export function buildUpdatedWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { ...flats, heightceiling: 320, lightlevel: 160 }, () => ({ side: { texturemiddle: "STONE2" } }));
  for (const [i, y] of [[1, 128], [2, 256], [3, 384], [4, 512]]) m.thing({ x: 128, y, angle: 0, type: i });
  return wad(mapLumps("MAP01", m));
}

const md5 = (buf) => crypto.createHash("md5").update(buf).digest("hex");

// [rc4l] The verdict from each downloader: whether it got in, the copy in its download folder against the server's, and its netdiff.
export function judgeDownloads(label, name, rows) {
  const faults = [];
  for (const r of rows) {
    if (r.error) faults.push(`${r.who} never got in: ${r.error}`);
    else if (!r.md5) faults.push(`${r.who} plays without ${name} in its download folder`);
    else if (r.md5 !== r.wantMd5) faults.push(`${r.who}'s ${name} is not the server's (md5 ${r.md5}, not ${r.wantMd5})`);
    if (r.diffs?.length) faults.push(`${r.who}: ${diffLines("", r.diffs, r.compared).slice(1).join(";").trim()}`);
  }
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: ${rows.length} client(s) fetched ${name} from the server and play its map as the server has it`, failed: 0 };
}

// [MGOOOOOO] A file's digest in a client's download folder, the store's copy of `want` standing in for another under the plain name.
export function heldMd5(dir, name, want) {
  const flat = path.join(dir, name), stored = path.join(dir, "by-hash", want, name);
  const held = [flat, stored].filter((f) => fs.existsSync(f)).map((f) => md5(fs.readFileSync(f)));
  return held.find((d) => d === want) ?? held[0] ?? null;
}

// [MGOOOOOO] The wad's next build in a folder of its own, under the same name.
function writeUpdated(name) {
  const file = path.join(tempDir("waddownload-next-"), name);
  fs.writeFileSync(file, buildUpdatedWad());
  return { file, wantMd5: md5(buildUpdatedWad()) };
}

// [MGOOOOOO] The server restarts in its own process onto the next build, whose digest comes back.
async function reloadServer(set, name) {
  const { file, wantMd5 } = writeUpdated(name);
  await cap.exec(set.server.c, `wad_reload - ${slashed(file)} map=MAP01`, { quietMs: 600 });
  await cap.sleep(3000);
  await cap.waitInLevel(set.server.c);
  return wantMd5;
}

// [MGOOOOOO] The client goes from its game to a second server, which has the next build of the wad it plays with.
async function joinUpdated(set, client, dir, name) {
  const { file, wantMd5 } = writeUpdated(name);
  const second = await launchNetplay({ iwad: set.iwad, map: "MAP01", files: [file], players: 0, basePort: set.basePort + 12, gamePort: set.gamePort + 12 });
  const row = { who: "the client whose engine had the last build open", wantMd5, diffs: [], compared: {} };
  try {
    await joinThroughBrowser(client.c, `127.0.0.1:${second.gamePort}`, { exec: cap.exec, sleep: cap.sleep, timeoutMs: 20000 });
    const { joined } = await joinGame({ ...client, player: -1 }, second.server.c, { timeoutMs: 40000 });
    row.md5 = heldMd5(dir, name, wantMd5);
    if (joined) Object.assign(row, await netdiff(second.server.c, client.c, { seconds: 1 }));
    else row.error = readEngineLog(client.inst).split("\n").filter((l) => /Couldn't save|Couldn't find|Discarded|missing/i.test(l)).pop()?.trim() || "it stayed where it was";
  } finally { await closeNetplay(second); }
  return row;
}

export async function judgeNetplay(set, label, { wadPath, config }) {
  const name = path.basename(wadPath);
  const wantMd5 = config.reloaded ? await reloadServer(set, name) : md5(fs.readFileSync(wadPath));
  // [rc4l] One folder per client, emptied first, so an earlier run's copy cannot satisfy the join.
  const dirs = Array.from({ length: config.downloaders }, (_, i) => path.join(os.tmpdir(), `fua-waddownload-${i + 1}`));
  for (const d of dirs) { fs.rmSync(d, { recursive: true, force: true }); fs.mkdirSync(d, { recursive: true }); }
  // [rc4l] No mirrors, so the server's own endpoint is the only place the wad can come from.
  const joins = await Promise.allSettled(dirs.map((dir) => addClient(set, { files: [], via: "browser",
    cvars: { ...(config.clientCvars || {}), cl_fua_download_dir: dir.replace(/\\/g, "/"), cl_fua_downloadsites: "" } })));
  const rows = [];
  for (let i = 0; i < dirs.length; i++) {
    const file = path.join(dirs[i], name);
    const row = { who: `client ${i + 1}`, wantMd5, error: joins[i].status === "rejected" ? joins[i].reason.message : null,
      md5: fs.existsSync(file) ? md5(fs.readFileSync(file)) : null, diffs: [], compared: {} };
    if (!row.error) Object.assign(row, await netdiff(set.server.c, joins[i].value.c, { seconds: 1 }));
    rows.push(row);
  }
  if (config.updated && !rows[0].error) rows.push(await joinUpdated(set, joins[0].value, dirs[0], name));
  return judgeDownloads(label, name, rows);
}

// [rc4l] One client, then two at once; --side one --cvar sv_fua_download=0 shows a server that serves nothing failing it.
export const CONFIGS = [
  { name: "one", players: 0, downloaders: 1 },
  { name: "two-at-once", players: 0, downloaders: 2 },
  { name: "updated", players: 0, downloaders: 1, updated: true },
  { name: "reloaded", players: 0, downloaders: 1, reloaded: true },
];

runScenarioIfMain(import.meta.url, () => ({ name: "waddownload", wad: buildWadDownloadWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
