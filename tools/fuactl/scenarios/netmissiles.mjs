// [Doruk-Aksoy] Live missiles in a netgame: exit 0 when every client holds two slow missiles' exact velocity (1.375 a tic, which a snapshot's
// quarter-unit step rounds), one fired as a missile and one spawned as an item, and a client joining while they fly gets the translation and
// render flag a server script gave the second after its spawn, on the legacy netcode and with snapshots.
//
// usage:  node scenarios/netmissiles.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, createTranslation, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const STRINGS = ["XFLIP"];
export const BALL_TID = 30, LAUNCHER_TID = 31, BALL_SPEED = 1.375, RF_XFLIP = 0x0001, CHANGE_TICS = 40;
export const VELOCITY_TOLERANCE = 0.002;

export const DECORATE = [
  "actor ZxSlowBall", "{", "\tRadius 6", "\tHeight 8", "\tSpeed 0", "\tDamage 0", "\tProjectile", "\tStates", "\t{", "\tSpawn:", "\t\tBAL1 A -1", "\t\tStop", "\t}", "}",
  "actor ZxLauncher : SwitchableDecoration 20390", "{", "\t+NOGRAVITY", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A -1", "\t\tStop", "\tActive:",
  `\t\tTNT1 A 1 A_SpawnItemEx("ZxSlowBall", 16, 0, 32, ${BALL_SPEED}, 0, 0, 0, SXF_NOCHECKPOSITION, 0, ${BALL_TID})`,
  '\t\tTNT1 A -1 A_CustomMissile("ZxSlowBolt", 48, 0, 0, CMF_AIMDIRECTION)', "\t\tStop", "\t}", "}",
  "actor ZxSlowBolt", "{", "\tRadius 6", "\tHeight 8", `\tSpeed ${BALL_SPEED}`, "\tDamage 0", "\tProjectile", "\tStates", "\t{", "\tSpawn:", "\t\tBAL1 A -1", "\t\tStop", "\t}", "}",
  ""].join("\n");

// [Doruk-Aksoy] Puked once every client is in, so the ball reaches them in play; the server alone changes it later, so a client that missed a command cannot make the change itself.
export const FIRE_SCRIPT = [...callSpecial(SPECIAL.Thing_Activate, [LAUNCHER_TID]), PCD.DELAYDIRECT, CHANGE_TICS, ...createTranslation(1, [[0, 255, 176, 191]]),
  ...callSpecial(SPECIAL.Thing_SetTranslation, [BALL_TID, 1]), ...callFunc(ACSF.SetActorFlag, [BALL_TID, 0, 1]), PCD.DROP, PCD.TERMINATE];

export function buildMissilesMap() {
  const m = new UdmfMap();
  m.room(0, 0, 3072, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128], [768, 128]]);
  m.thing({ x: 64, y: 512, angle: 0, type: 20390, id: LAUNCHER_TID });
  return m;
}

export function buildMissilesPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMissilesMap(), { behavior: acsScripts([{ code: FIRE_SCRIPT, open: false, number: 1 }], STRINGS) })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Doruk-Aksoy] The two missiles: the item-spawned ball the script changes, and the bolt fired as a missile, judged by its velocity alone.
export const MISSILES = [{ cls: "ZxSlowBall", what: "ball", changed: true }, { cls: "ZxSlowBolt", what: "bolt", changed: false }];

// [Doruk-Aksoy] Where the server's own missile is off: missing, not at its speed, or not changed by the script.
export function judgeServerMissile(row, { cls, what, changed }) {
  if (!row) return [`the server holds no ${cls}`];
  const faults = [];
  if (Math.abs(row.vx - BALL_SPEED) > VELOCITY_TOLERANCE || row.vy !== 0 || row.vz !== 0) faults.push(`its ${what} flies at (${row.vx}, ${row.vy}, ${row.vz})`);
  if (changed && !row.tr) faults.push(`the script left its ${what} untranslated`);
  if (changed && !(row.rf & RF_XFLIP)) faults.push(`the script left its ${what} unflipped`);
  return faults;
}

// [Doruk-Aksoy] Where a client's copies of the server's missile (its legacy copy and its snapshot mirror) differ from the server's.
export function judgeClientCopies(server, rows, { cls, what, changed }) {
  const mine = rows.filter((r) => r.c === cls && r.netid === server.netid);
  if (!mine.length) return [`holds no copy of the server's ${what}`];
  return mine.flatMap((r) => {
    const copy = r.mirror ? `its mirror of the ${what}` : `its ${what}`;
    const faults = [];
    if (Math.max(Math.abs(r.vx - server.vx), Math.abs(r.vy - server.vy), Math.abs(r.vz - server.vz)) > VELOCITY_TOLERANCE)
      faults.push(`${copy} flies at (${r.vx}, ${r.vy}, ${r.vz}), the server's at (${server.vx}, ${server.vy}, ${server.vz})`);
    if (changed && r.tr !== server.tr) faults.push(`${copy} has translation ${r.tr}, the server's ${server.tr}`);
    if (changed && (r.rf & RF_XFLIP) !== (server.rf & RF_XFLIP)) faults.push(`${copy} is ${r.rf & RF_XFLIP ? "" : "not "}flipped as the server's is${server.rf & RF_XFLIP ? "" : " not"}`);
    return faults;
  });
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }), rows = actorRows, join = addClient } = deps;
  const sc = set.server.c;
  await exec(sc, "puke 1");
  await waitTics(sc, CHANGE_TICS + 15);
  await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  const serverRows = await rows(sc);
  const clientRows = [];
  for (const m of set.clients) clientRows.push(await rows(m.c, { mirrors: 1 }));
  const faults = MISSILES.flatMap((missile) => {
    const row = serverRows.find((r) => r.c === missile.cls);
    const own = judgeServerMissile(row, missile).map((f) => `the server: ${f}`);
    return row ? [...own, ...set.clients.flatMap((m, k) => judgeClientCopies(row, clientRows[k], missile).map((f) => `${who(m)}: ${f}`))] : own;
  });
  return result(label, faults, "every client holds the server's missiles at their exact speed, the late joiner the ball's translation and flip");
}

export const LEGACY_SERVER_CVARS = { fua_snap: 0, fua_snap_send: 0, fua_snap_nolegacy: 0 };
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "netmissiles", wad: buildMissilesPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
