// [Doruk-Aksoy] Continue on a disconnect: a single-player game of Freedoom's MAP01 quits, leaving its Continue save in a user folder; clients with copies of that folder join a netgame on another map, one kicked by the server and one disconnecting. Exit 0 when each comes back up in that save, standing where the game was left, rather than crashing loading it onto the netgame's WAD set before the restart onto Freedoom, and when a client the server refuses stays where it was instead of restarting into that save.
//
// [Doruk-Aksoy] The client plays a class only the netgame's file has, whose number the save's own files do not reach, which used to respawn it before the save's level existed.
//
// usage:  node scenarios/continuedisconnect.mjs
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { stopInstance } from "../src/launch.mjs";
import { withAttached } from "../src/session.mjs";
import * as cap from "../src/capture.mjs";
import { scaled } from "../src/timeouts.mjs";
import { tempDir } from "../src/tempdir.mjs";

// [Doruk-Aksoy] The netgame's classes, the client playing the last.
export const CLASSES = ["ZxContA", "ZxContB", "ZxContC", "ZxContD"];
export const classesDecorate = () => CLASSES.map((c) => `actor ${c} : DoomPlayer { Player.DisplayName "${c}" }\n`).join("");
export const classesKeyconf = () => ["clearplayerclasses", ...CLASSES.map((c) => `addplayerclass ${c}`)].join("\n") + "\n";

// [Doruk-Aksoy] The netgame's map: one room, nothing like Freedoom's MAP01, so a save of that map loaded onto it links its actors to sectors it does not have.
export function buildContinueDisconnectWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384]]) m.thing({ x, y: 64, angle: 90, type });
  return wad([...mapLumps("MAP01", m), { name: "DECORATE", data: classesDecorate() }, { name: "KEYCONF", data: classesKeyconf() }]);
}

// [Doruk-Aksoy] How near the restored player must stand to where the single-player game was quit.
export const STOOD_WITHIN = 2;

// [Doruk-Aksoy] What is wrong with the client after its disconnect: none came back, it is still online, or it stands somewhere other than the save's spot.
export function judgeReturn(back, saved) {
  if (!back) return ["the client never came back up in a level after its disconnect"];
  if (back.role !== "single") return [`the client is ${back.role} after its disconnect, not single`];
  const apart = Math.hypot(back.x - saved.x, back.y - saved.y);
  return apart <= STOOD_WITHIN ? [] : [`the client stands ${apart.toFixed(1)} units from where the saved game was left`];
}

// [Doruk-Aksoy] The single-player game, quit as a player quits so Continue snapshots it, and where its player stood.
async function leaveSavedGame(port, iwad, userDir) {
  return withAttached({ port, iwad, map: "MAP01", userDir, focus: false }, async (c) => {
    await cap.waitInLevel(c);
    await cap.waitTics(c, 35);
    const at = await c.rpc("player.camera", {});
    await cap.exec(c, "quit", { quietMs: 500, maxMs: 15000 }).catch(() => "");
    return at;
  });
}

// [Doruk-Aksoy] The client's state once it is back in a level after the disconnect, or null when it never is.
async function waitForReturn(c) {
  const deadline = Date.now() + scaled(60000);
  let tic = null, net = null;
  while (Date.now() < deadline) {
    await cap.sleep(500);
    tic = await c.rpc("sim.tic").catch(() => null);
    net = await c.rpc("net.state", {}).catch(() => null);
    if (tic?.inlevel && net?.role === "single") {
      await cap.waitTics(c, 10);
      const at = await c.rpc("player.camera", {});
      return { role: net.role, x: at.x, y: at.y };
    }
  }
  console.log(`continuedisconnect: last seen ${JSON.stringify({ tic, net })}`);
  return null;
}

// [Doruk-Aksoy] A file the server does not load whose DECORATE is a protected lump, so a client carrying it is refused at the lump check.
export function buildRefusedWad() {
  return wad([{ name: "DECORATE", data: "actor FuaRefusedJoinProbe {}\n" }]);
}

export const REFUSED = "authentication failed";
export const RESTARTED = "restarting onto the new WAD set";

// [Doruk-Aksoy] What is wrong after a join the server refused: it was never refused, or Continue restarted it into the saved game it never left.
export function judgeRefused(joined, logText) {
  const text = String(logText);
  if (joined) return ["the client carrying a file the server lacks joined"];
  const at = text.indexOf(REFUSED);
  if (at < 0) return ["the client carrying a file the server lacks was never refused"];
  return text.indexOf(RESTARTED, at) < 0 ? [] : ["the refused client restarted into its saved game, though it never got into the server"];
}

// [Doruk-Aksoy] A client sharing the saved game's user folder whose join is refused, judged by its log once Continue has had time to act.
async function refusedJoin(set, userDir) {
  const extra = path.join(tempDir("continuedisconnect-refused-"), "refused.wad");
  fs.writeFileSync(extra, buildRefusedWad());
  const joined = await addClient(set, { role: "refused", userDir, files: [...set.files, extra] }, { timeoutMs: scaled(15000) }).then(() => true, () => false);
  await cap.sleep(scaled(8000));
  const client = set.clients.pop();
  const log = readEngineLog(client.inst);
  await stopInstance(client.inst).catch(() => {});
  return judgeRefused(joined, log);
}

// [Doruk-Aksoy] The two ways out of the netgame that Continue follows with the saved game: the server drops the client, or the client leaves, as the console that runs each command.
export const LEAVES = {
  kicked: (set, client) => [set.server.c, `kick_idx ${client.player}`],
  disconnected: (set, client) => [client.c, "disconnect"],
};

// [Doruk-Aksoy] Where a client with its own copy of the saved game's user folder ends up once it is out of the netgame.
async function returnAfter(set, userDir, how, leave) {
  const own = tempDir(`continuedisconnect-${how}-`);
  fs.cpSync(userDir, own, { recursive: true });
  const client = await addClient(set, { role: how, userDir: own, cvars: { ...set.clientCvars, playerclass: CLASSES[CLASSES.length - 1] } });
  await cap.exec(...leave(set, client), cap.SLOW_COMMAND);
  return waitForReturn(client.c);
}

export async function judgeNetplay(set, label, { iwad }) {
  const userDir = tempDir("continuedisconnect-");
  const saved = await leaveSavedGame(set.basePort + 9, iwad, userDir);
  if (!fs.existsSync(path.join(userDir, "continue", "offline.txt"))) return { lines: [`FAIL ${label}: the single-player quit left no Continue record in ${userDir}`], failed: 1 };
  const refused = await refusedJoin(set, userDir);
  const lines = [refused.length ? `FAIL ${label}: ${refused.join("; ")}` : `PASS ${label}: a refused join stays where it was`];
  let failed = refused.length ? 1 : 0;
  for (const [how, leave] of Object.entries(LEAVES)) {
    const faults = judgeReturn(await returnAfter(set, userDir, how, leave), saved);
    lines.push(faults.length ? `FAIL ${label} ${how}: ${faults.join("; ")}` : `PASS ${label} ${how}: back in the saved game where it was left`);
    if (faults.length) failed++;
  }
  return { lines, failed };
}

export const CONFIGS = [{ name: "lan", players: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "continuedisconnect", wad: buildContinueDisconnectWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
