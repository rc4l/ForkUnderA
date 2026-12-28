// [rc4l] The server's flood rule for userinfo changes (zandronum@227ae3070e3f, ComputeTimeInstancesFlood): exit 0 when a client changing its gender three times in a few tics is kicked, and one changing it a second and more apart is not.
// [Doruk-Aksoy] And its command flood rule from this machine: a client asking to spectate past 8 times a minute is kicked, not banned, so 127.0.0.1 stays off the ban list and the observer beside it stays in.
// [rc4l] And its small command rule: a client dragging its window through 300 sizes stays in, since it tells the server only the size it settles on (ComputeResolutionSettled).
//
// usage:  node scenarios/netflood.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [rc4l] Past the 105-tic window, so the userinfo the client sent on joining no longer counts.
export const SETTLE_TICS = 110;
// [rc4l] Tics between changes: a flood's are inside the 7-tic window, steady ones outside the 42- and 105-tic windows two and three back.
// [rc4l] Gender, since a client holds back its own renames for seconds whatever the server allows.
export const CHANGES = ["gender female", "gender other", "gender male"];
export const GAPS = { flood: 3, steady: 60 };

// [Doruk-Aksoy] Ten commands under the command flood rule (8 in 60 s): spectate, which a client sends every time, a spectator's too, where it holds back a join for 3 s.
export const COMMANDS = Array(10).fill("spectate");
export const COMMAND_GAP = 4;
// [rc4l] A drag well past the 100 small commands in ten seconds a server allows, so a client that skips some frames still passes it.
export const SIZES = Array.from({ length: 300 }, (_, i) => `vid_setsize ${640 + i} 480`);
export const SIZE_GAP = 1;
// [rc4l] Half again the drag's own tics, so a client running behind the server has finished it before it is judged.
export const DRAG_TICS = SIZES.length * (SIZE_GAP + 1) * 1.5;
// [rc4l] One line for the client to run by itself, since a command at a time waits for each one's answer and is slower than a drag.
export const DRAG = SIZES.join(`;wait ${SIZE_GAP};`);
// [Doruk-Aksoy] Where the command config's server keeps its bans, so an old build's ban of 127.0.0.1 never reaches the ban list every other local netgame reads.
export const BAN_FILE = path.join(os.tmpdir(), `fua-netflood-bans-${process.pid}.txt`).replace(/\\/g, "/");

// [Doruk-Aksoy] A ban list naming this machine, which would lock every local client out of its own server.
export function judgeBans(listing) {
  return /127\.0\.0\.1/.test(listing || "") ? ["banned 127.0.0.1, locking every local client out"] : [];
}

export function buildNetFloodPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256]]) m.thing({ x, y: 64, angle: 90, type });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }]);
}

// [rc4l] What is wrong with the server's clients after the changes: the changer kicked or kept as the config wants, the observer always kept.
export function judgeClients(clients, renamer, observer, wantKicked) {
  const has = (p) => (clients || []).some((c) => c.player === p);
  const faults = [];
  if (has(renamer) === wantKicked) faults.push(wantKicked ? `kept player ${renamer}, who flooded` : `kicked player ${renamer}, who changed steadily`);
  if (!has(observer)) faults.push(`dropped the observer, player ${observer}`);
  return faults;
}

export async function judgeNetplay(set, label, { config }) {
  const renamer = set.clients.find((c) => c.role === "player");
  const observer = set.clients.find((c) => c.role === "observer");
  const command = config.name === "command", drag = config.name === "drag", wantKicked = config.name === "flood" || command;
  await cap.waitTics(set.server.c, SETTLE_TICS);
  if (drag) {
    await cap.send(renamer.c, DRAG);
    await cap.waitTics(set.server.c, DRAG_TICS);
  }
  for (const change of command ? COMMANDS : drag ? [] : CHANGES) {
    await cap.exec(renamer.c, change).catch(() => {});
    await cap.waitTics(set.server.c, command ? COMMAND_GAP : GAPS[config.name]);
  }
  await cap.waitTics(set.server.c, 35);
  const clients = (await set.server.c.rpc("net.state", {}))?.clients;
  const faults = judgeClients(clients, renamer.player, observer.player, wantKicked);
  if (command) {
    faults.push(...judgeBans(await cap.exec(set.server.c, "viewbanlist")));
    // [Doruk-Aksoy] An old build's ban lifted, its file gone, so nothing after this run is refused.
    await cap.exec(set.server.c, "delban 127.0.0.1").catch(() => {});
    fs.rmSync(BAN_FILE, { force: true });
  }
  // [rc4l] A kicked client sits in its full console, which can leave the set's later checks without an answer, on old builds too.
  if (wantKicked) { renamer.c.close(); renamer.c = null; }
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: player ${renamer.player} ${wantKicked ? "kicked" : "kept"}${command ? ", 127.0.0.1 not banned" : ""}`], failed: faults.length ? 1 : 0 };
}

export const CONFIGS = [
  { name: "flood", players: 1, observers: 1 },
  { name: "steady", players: 1, observers: 1 },
  { name: "command", players: 1, observers: 1, serverCvars: { sv_banfile: BAN_FILE } },
  { name: "drag", players: 1, observers: 1 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netflood", wad: buildNetFloodPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
