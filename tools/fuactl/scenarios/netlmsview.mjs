// [MGOOOOOO] Last man standing with lms_spectatorview off: one who is out of it sees neither fighter till the round is over; exit 0 when no picture of a fighter reaches them during the round and the winner
// is drawn after it. The mode is switched on once all three have joined, as a client that comes during a round is held in line.
// [MGOOOOOO] In teams, one who is out may still watch a teammate: their body is drawn in the chasecam and moves with the server's, and is gone again from the free view.
//
// usage:  node scenarios/netlmsview.mjs [port] [--config level2|legacy|snap3|level2team|legacyteam|snap3team]
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { solidPNG, decodePNG, boxStats } from "../src/pngcore.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows, addPlayerStarts, arriveOn } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import { drawnBody } from "./netplayerseen.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";

const RF_INVISIBLE = 0x8000;
const LMS = { lms_spectatorview: 0, sv_lmscountdowntime: 1, winlimit: 5 };
// [MGOOOOOO] The spots of the one who dies, of their teammate and of the other team's fighter, all looking east; the skin all three wear, and the part of the chasecam's view the teammate's body fills.
const PLACE = 10, SPOTS = [[128, 384], [384, 256], [384, 512]], SKIN = "zxskin", SKIN_SPRITE = "ZXSK", BODY = [0.46, 0.7, 0.54, 0.88];

export function buildFightWad() {
  const m = new UdmfMap();
  m.room(0, 0, 768, 768, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 96, y: 384, angle: 0, type: 1 });
  addPlayerStarts(m, [[384, 256], [384, 512]]);
  for (const [x, y] of [[384, 256], [384, 512], [512, 256], [512, 512]]) m.thing({ x, y, angle: 180, type: 11 });
  return wad([...mapLumps("MAP01", m), ...mapLumps("MAP02", m)]);
}

export function buildTeamPk3() {
  const num = (v) => [PCD.PUSHNUMBER, v];
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 96, y: 384, angle: 0, type: 1 });
  addPlayerStarts(m, SPOTS.slice(1));
  for (const [x, y] of [...SPOTS, [640, 384]]) m.thing({ x, y, angle: 0, type: 11 });
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) }, { number: 2, type: SCRIPT.RESPAWN, code: nameByNumber(PLAYER_TID) },
    ...SPOTS.map(([x, y], k) => ({ number: PLACE + k, type: SCRIPT.CLOSED, args: 1, code: [...num(PLAYER_TID), PCD.PUSHSCRIPTVAR, 0, PCD.ADD, ...num(x * 65536), ...num(y * 65536), ...num(0), ...num(0), PCD.SETACTORPOSITION, PCD.DROP, PCD.TERMINATE] }))];
  const map = (name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, m, { behavior: acsScripts(scripts) })) });
  return pk3([map("MAP01"), map("MAP02"), { name: "S_SKIN", data: `name = ${SKIN}\nsprite = ${SKIN_SPRITE}\n` },
    ...[..."ABCDEFGHIJKLMNOPQRSTUVW"].map((f) => ({ name: `sprites/${SKIN_SPRITE}${f}0.png`, data: solidPNG([0, 200, 255]) })),
    { name: "mapinfo.txt", data: 'map MAP01 "Teams"\n{\n}\nmap MAP02 "Teams again"\n{\n}\n' }]);
}

// [MGOOOOOO] Whether a client shows a player: the body it draws for them, if any, isn't invisible.
export const shows = (rows, player) => {
  const body = drawnBody(rows, player);
  return !!body && !(Number(body.rf) & RF_INVISIBLE);
};

// [MGOOOOOO] Switches `mode` on, readies the clients with `ready` and waits for the round; whether one began, and who never came.
async function fight(set, label, mode, ready = async () => {}) {
  const sc = set.server.c, lines = [], begun = () => /FIGHT!/.test(readEngineLog(set.server.inst));
  await cap.exec(sc, `${mode} 1`, { quietMs: 60 });
  // [MGOOOOOO] A new game rather than the next map, as the mode is latched till one.
  await cap.exec(sc, "map MAP02", { quietMs: 400 });
  for (const m of [set.server, ...set.clients]) if (!(await arriveOn(m, "MAP02"))) lines.push(`FAIL ${label} ${who(m)} never arrived on MAP02`);
  // [MGOOOOOO] A new game numbers the players again as their clients come in.
  for (const m of set.clients) m.player = (await m.c.rpc("net.state")).consoleplayer;
  await ready();
  for (let i = 0; i < 40 && !begun(); i++) await cap.waitTics(sc, 10);
  await cap.waitTics(sc, 50);
  return { fighting: begun(), lines };
}

async function judgeTeams(set, label) {
  const sc = set.server.c, [dead, mate, foe] = set.clients, out = tempDir("netlmsview-");
  const { fighting, lines } = await fight(set, label, "teamlms", async () => {
    for (const [m, team] of [[dead, "Red"], [mate, "Red"], [foe, "Blue"]]) { await cap.exec(m.c, `skin ${SKIN}; changeteam ${team}`, { quietMs: 60 }); await cap.waitTics(sc, 10); }
  });
  const line = (ok, what, says) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${what}: ${says}`);
  const body = async (c) => drawnBody(await actorRows(c, { all: true, mirrors: true }), mate.player);
  // [MGOOOOOO] What the client holds of the teammate and what its screen shows where the chasecam has them, whose skin is far bluer than the grey floor behind it.
  const look = async (name) => {
    const file = await captureVulkan(dead.c, path.join(out, `${label.replace(" ", "-")}-${name}.png`)), { r, b } = file ? boxStats(decodePNG(file), BODY) : { r: NaN, b: NaN };
    const [here, there] = [await body(dead.c), await body(sc)], apart = here && there ? Math.hypot(here.x - there.x, here.y - there.y) : NaN;
    return { drawn: b - r > 60, apart, at: here?.x, says: `the screen shows ${b - r > 60 ? "their skin" : "the floor alone"} (red ${r.toFixed(0)}, blue ${b.toFixed(0)}), their actor is ${here ? `${Number(here.rf) & RF_INVISIBLE ? "invisible" : "visible"} and ${apart.toFixed(0)} units from the server's` : "not there"}` };
  };
  const hidden = async (what) => { const row = await body(dead.c); line(fighting && (!row || Number(row.rf) & RF_INVISIBLE), what, `${fighting ? "" : "no round begun; "}player ${mate.player} is ${!row ? "not there" : Number(row.rf) & RF_INVISIBLE ? "hidden" : "shown"} to ${who(dead)}, who is out of it, and should be hidden`); };
  for (const [k, m] of set.clients.entries()) await cap.exec(sc, `puke ${PLACE + k} ${m.player}`, { quietMs: 30 });
  await cap.exec(dead.c, "crosshair 0; screenblocks 12", { quietMs: 60 });
  await cap.waitTics(sc, 20);
  await cap.exec(dead.c, "kill", { quietMs: 60 });
  await cap.waitTics(sc, 70);
  await hidden("in the free view");
  await cap.exec(dead.c, "spynext; chase", { quietMs: 60 });
  await cap.waitTics(sc, 35);
  const watched = await look("watched");
  line(watched.drawn && watched.apart < 8, "watching a teammate", watched.says);
  await cap.exec(mate.c, "+forward", { quietMs: 30 });
  await cap.waitTics(sc, 20);
  await cap.exec(mate.c, "-forward", { quietMs: 30 });
  await cap.waitTics(sc, 35);
  const moved = await look("moved");
  line(moved.drawn && moved.apart < 8 && moved.at - watched.at > 64, "as they walk on", `${moved.says}, ${(moved.at - watched.at).toFixed(0)} units on`);
  await cap.exec(dead.c, "spynext", { quietMs: 60 });
  await cap.waitTics(sc, 35);
  await hidden("back in the free view");
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export async function judgeNetplay(set, label, { config }) {
  if (config.teams) return judgeTeams(set, label);
  const sc = set.server.c, dead = set.clients.at(-1), fighters = set.clients.slice(0, -1);
  await cap.exec(dead.c, "spectate", { quietMs: 60 });
  const { fighting, lines } = await fight(set, label, "lastmanstanding");
  const seen = async (player) => shows(await actorRows(dead.c, { all: true, mirrors: true }), player);
  const during = await Promise.all(fighters.map((m) => seen(m.player)));
  if (process.env.ZX_CHANGES_LOG) console.log(JSON.stringify((await actorRows(dead.c, { all: true, mirrors: true })).filter((r) => r.c === "DoomPlayer")));
  lines.push(`${!fighting || during.some((s) => s) ? "FAIL" : "PASS"} ${label} ${fighting ? "during the round" : "with no round begun"}: ${who(dead)}, out of it, is shown ${fighters.map((m, i) => `${during[i] ? "" : "nothing of "}player ${m.player}`).join(" and ")}`);
  await cap.exec(fighters[0].c, "kill", { quietMs: 60 });
  await cap.waitTics(sc, 50);
  const after = await seen(fighters[1].player);
  lines.push(`${after ? "PASS" : "FAIL"} ${label} after the round: ${who(dead)} is shown ${after ? "" : "nothing of "}player ${fighters[1].player}, who won it`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const teams = { players: 3, observers: 0, teams: true, wad: buildTeamPk3() };
export const CONFIGS = [
  { name: "level2", players: 2, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS, ...LMS } },
  { name: "legacy", players: 2, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS, ...LMS } },
  { name: "snap3", players: 2, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, ...LMS, fua_snap_nolegacy: 3 } },
  { name: "level2team", ...teams, serverCvars: { ...LEVEL2_SNAP_CVARS, ...LMS } },
  { name: "legacyteam", ...teams, serverCvars: { ...LEGACY_SERVER_CVARS, ...LMS } },
  { name: "snap3team", ...teams, serverCvars: { ...SNAP_SERVER_CVARS, ...LMS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netlmsview", wad: buildFightWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
