// [MGOOOOOO] What one client draws of another player whose records are what it draws: the icon over their head on the drawn body (under it as they hang from the ceiling), look flags a script sets on them, their steps past 32 units a tic
// spread over the tic's frames, and the body they leave at a respawn in their skin; exit 0 when the watching client draws each as the old netcode does.
//
// usage:  node scenarios/netplayerseen.mjs [port] [--config level2|legacy|snap3]
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { solidPNG, decodePNG, boxStats } from "../src/pngcore.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { ACSF, acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { repliesEachTic, actorRows } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";

const LENGTH = 5120, X = 192;
const SKIN = "zxskin", SKIN_SPRITE = "ZXSK";
const RUN = 2, DASH = 3, FLAG = 4, LIE = 5, HANG = 6, STAND = 7;
// [MGOOOOOO] The viewer's place, looking west at where the player dies, and the part of that view the skin's body fills there; how far its colour may go by its respawn, in levels of 255.
const EYE = { x: 384, y: 2048 }, BODY = [0.48, 0.57, 0.52, 0.64], KEEPS = 12;
// [MGOOOOOO] A running player's units a tic, and a dash past the 32 a drawn step may slide.
const RUN_SPEED = 16, DASH_SPEED = 40, TICS = 100, READS = 40;
// [MGOOOOOO] How far from the drawn body an icon over its head may stand, and the renderflags bits of BRIGHT (RF_FULLBRIGHT) and YFLIP.
const NEAR = 4, FULLBRIGHT = 0x10, YFLIP = 0x2;

const speedFor = (speed, tics) => Array.from({ length: tics }, () => [
  ...callFunc(ACSF.SetActorVelocity, [PLAYER_TID, 0, speed * 65536, 0, 0, 0]), PCD.DROP, PCD.DELAYDIRECT, 1]).flat();
const num = (v) => [PCD.PUSHNUMBER, v];
const place = (y) => [...num(PLAYER_TID), ...num(X * 65536), ...num(y * 65536), ...num(0), ...num(0), PCD.SETACTORPOSITION, PCD.DROP], home = place(128);

export function buildSeenPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, LENGTH, { heightfloor: 0, heightceiling: 512, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: X, y: 128, angle: 90, type: 1 });
  m.thing({ ...EYE, angle: 180, type: 2 });
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
    { number: RUN, type: SCRIPT.CLOSED, code: [...home, ...speedFor(RUN_SPEED, TICS), PCD.TERMINATE] },
    { number: DASH, type: SCRIPT.CLOSED, code: [...home, ...speedFor(DASH_SPEED, TICS), PCD.TERMINATE] },
    { number: FLAG, type: SCRIPT.CLOSED, code: [...callFunc(ACSF.SetActorFlag, [PLAYER_TID, 0, 1]), PCD.DROP, ...callFunc(ACSF.SetActorFlag, [PLAYER_TID, 1, 1]), PCD.DROP, PCD.TERMINATE] },
    { number: LIE, type: SCRIPT.CLOSED, code: [...callFunc(ACSF.SetActorFlag, [PLAYER_TID, 0, 0]), PCD.DROP, ...place(EYE.y), PCD.TERMINATE] },
    ...[[HANG, 1], [STAND, 0]].map(([number, on]) => ({ number, type: SCRIPT.CLOSED, code: [...callFunc(ACSF.SetActorFlag, [PLAYER_TID, 2, on]), PCD.DROP, PCD.TERMINATE] }))];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, ["YFLIP", "BRIGHT", "REVERSEGRAVITY"]) })) },
    { name: "S_SKIN", data: `name = ${SKIN}\nsprite = ${SKIN_SPRITE}\n` },
    ...[..."ABCDEFGHIJKLMNOPQRSTUVW"].map((f) => `${f}0`).map((f) => ({ name: `sprites/${SKIN_SPRITE}${f}.png`, data: solidPNG([0, 200, 255]) })),
    { name: "mapinfo.txt", data: `map MAP01 "Seen"\n{\n}\n` }]);
}

// [MGOOOOOO] The body a client draws for a player: their mirror where one stands, else their pawn.
export const drawnBody = (rows, player) => rows.find((r) => r.player === player && r.mirror) || rows.find((r) => r.player === player);
const eachTic = (c, tics) => repliesEachTic(c, tics, [["world.actors", { limit: 100000, all: true, mirrors: true }]]);

const middle = (list) => [...list].sort((a, b) => a - b)[Math.floor(list.length / 2)];

export async function judgeNetplay(set, label) {
  const sc = set.server.c, player = set.clients.find((c) => c.role === "player"), eye = set.clients.find((c) => c.role === "observer").c;
  const lines = [], line = (ok, what, says) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${what}: ${says}`);
  await cap.exec(player.c, `skin ${SKIN}`);
  await cap.waitTics(sc, 70);

  // [MGOOOOOO] The icon, with the player's console down, so the in-console one stands over them as they run.
  await cap.exec(player.c, "toggleconsole");
  await cap.waitTics(sc, 20);
  await cap.exec(sc, `puke ${RUN}`);
  await cap.waitTics(sc, 20);
  const ran = (await eachTic(eye, READS)).flatMap(({ replies: [r] }) => {
    const rows = r?.actors || [], icon = rows.find((a) => a.c === "FloatyIcon"), body = drawnBody(rows, player.player), pawn = rows.find((a) => a.player === player.player && !a.mirror);
    return icon && body ? [{ off: body.y - icon.y, pawn: pawn ? pawn.y - icon.y : null, at: [body.py, body.y, icon.py, icon.y, pawn?.py, pawn?.y].map((v) => Math.round(v * 10) / 10) }] : [];
  });
  if (process.env.ZX_CHANGES_LOG) console.log("body from, to; icon from, to; pawn from, to: " + ran.slice(10, 18).map((r) => r.at.join(" ")).join(" | "));
  const off = middle(ran.map((r) => r.off));
  line(ran.length > 10 && Math.abs(off) <= NEAR, "icon", ran.length ? `behind a runner's drawn body by ${off?.toFixed(1)} units (${Math.min(...ran.map((r) => r.off)).toFixed(1)} to ${Math.max(...ran.map((r) => r.off)).toFixed(1)}), over ${ran.length} tics` : "no icon and body read");
  // [MGOOOOOO] Then hanging from the ceiling, where over their feet is inside it: the icon belongs under their head.
  await cap.exec(sc, `puke ${HANG}`);
  await cap.waitTics(sc, 120);
  const hung = await actorRows(eye, { all: true, mirrors: true }), hangs = drawnBody(hung, player.player), under = hung.find((a) => a.c === "FloatyIcon");
  const gap = hangs && under ? hangs.z - under.z : null;
  line(gap !== null && hangs.z > 256 && gap > 0 && gap < 32, "hanging icon", gap === null ? "no icon and body read" : `${gap.toFixed(1)} units under a body hanging at ${hangs.z.toFixed(1)}, ${hangs.hgt} tall, below a ceiling at 512`);
  await cap.exec(sc, `puke ${STAND}`);
  await cap.exec(player.c, "toggleconsole");
  await cap.waitTics(sc, 120);

  // [MGOOOOOO] The dash: a tic whose drawn body starts where it ends has no step to spread over its frames.
  await cap.exec(sc, `puke ${DASH}`);
  await cap.waitTics(sc, 20);
  const dashed = (await eachTic(eye, READS)).map(({ tic, replies: [r] }) => ({ tic, body: drawnBody(r?.actors || [], player.player) })).filter((r) => r.body);
  const moved = dashed.slice(1).filter((r, i) => Math.abs(r.body.y - dashed[i].body.y) > 32 && r.tic === dashed[i].tic + 1);
  const jumps = moved.filter((r) => r.body.y === r.body.py);
  line(moved.length > 10 && jumps.length === 0, "dash", `${jumps.length} of ${moved.length} steps past 32 units drawn as a jump`);
  await cap.waitTics(sc, 60);

  // [MGOOOOOO] The flags a script sets on their body.
  await cap.exec(sc, `puke ${FLAG}`);
  await cap.waitTics(sc, 20);
  const truth = drawnBody(await actorRows(sc, { all: true }), player.player), flagged = drawnBody(await actorRows(eye, { all: true, mirrors: true }), player.player);
  const bits = (rf) => `BRIGHT ${rf & FULLBRIGHT ? "on" : "off"}, YFLIP ${rf & YFLIP ? "on" : "off"}`;
  line((truth.rf & (FULLBRIGHT | YFLIP)) === (flagged.rf & (FULLBRIGHT | YFLIP)) && (truth.rf & YFLIP), "flags", `${bits(flagged.rf)} on the drawn body, ${bits(truth.rf)} on the server`);

  // [MGOOOOOO] The body left at a respawn, before the viewer, by what its row names and by its colours on the screen.
  const out = tempDir("netplayerseen-");
  const colour = async (name) => { const f = await captureVulkan(eye, path.join(out, `${name}.png`)); const { r, g, b } = f ? boxStats(decodePNG(f), BODY) : { r: NaN, g: NaN, b: NaN }; return [r, g, b]; };
  await cap.exec(eye, "crosshair 0; screenblocks 12");
  await cap.exec(sc, `puke ${LIE}`);
  await cap.waitTics(sc, 20);
  const alive = drawnBody(await actorRows(eye, { all: true, mirrors: true }), player.player)?.sprite;
  await cap.exec(player.c, "kill");
  await cap.waitTics(sc, 90);
  const dead = drawnBody(await actorRows(eye, { all: true, mirrors: true }), player.player)?.sprite, before = await colour(`${label.replace(" ", "-")}-dead`);
  await cap.exec(player.c, "+use");
  await cap.waitTics(sc, 15);
  await cap.exec(player.c, "-use");
  await cap.waitTics(sc, 40);
  const left = (rows) => rows.filter((r) => r.c === "DoomPlayer" && r.player < 0);
  const body = left(await actorRows(eye, { all: true, mirrors: true })), served = left(await actorRows(sc, { all: true }));
  const shown = (body.find((r) => r.mirror) || body[0])?.sprite, after = await colour(`${label.replace(" ", "-")}-left`);
  const apart = Math.max(...before.map((v, i) => Math.abs(v - after[i]))), rgb = (c) => c.map((v) => v.toFixed(0)).join(",");
  line(apart <= KEEPS && before[2] - before[0] > 40, "body", `drawn ${rgb(before)} dead and ${rgb(after)} left behind, at most ${KEEPS} apart (named ${alive}, ${dead} and ${shown}, on the server ${served[0]?.sprite}; ${body.length} rows)`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netplayerseen", wad: buildSeenPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
