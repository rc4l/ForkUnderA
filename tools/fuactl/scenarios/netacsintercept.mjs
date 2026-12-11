// [Doruk-Aksoy] fua_SpawnIntercept in a netgame (features/acs-intercept): the first player's client runs a NET script on the server that tags the second
// player and fires a led shot at it from a turret. Exit 0 when the server logs the time, every client and the observer hold the server's projectile with its
// velocity and the turret turned to the lead angle, and the shot takes the second player's health down by its damage on the server and on that player's
// client. Fails on a build without the functions, and with the projectile's or the angle's send left out.
//
// usage:  node scenarios/netacsintercept.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots, result, who, actorRows } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import { FN, FI, logged } from "./acsintercept.mjs";

const ONE = 65536, AAPTR_PLAYER2 = 0x80, SET_ACTIVATOR = 12;
export const TID = { turret: 50, target: 60, shot: 70 };
export const SHOT_DAMAGE = 10, SHOT_SPEED = 12;
export const STRINGS = ["icn", " ", "ZxIcNetShot"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const DECORATE = [
  "actor ZxIcTurret 30912\n{\n\t+SOLID\n\tradius 16\n\theight 32\n\tstates\n\t{\n\tSpawn:\n\t\tBAR1 A -1\n\t\tstop\n\t}\n}",
  `actor ZxIcNetShot\n{\n\tProjectile\n\tradius 6\n\theight 8\n\tspeed ${SHOT_SPEED}\n\tdamage (${SHOT_DAMAGE})\n\tstates\n\t{\n\tSpawn:\n\t\tBAL1 A -1\n\t\tstop\n\tDeath:\n\t\tBAL1 C 1\n\t\tstop\n\t}\n}`,
].join("\n");

// [Doruk-Aksoy] 1: the second player tagged, then the turret's led shot at it, 32 up and spawned 16 forward, turning the turret; logs the time aimed for.
export const SCRIPTS = [
  { number: 1, code: [...callFunc(SET_ACTIVATOR, [0, AAPTR_PLAYER2]), PCD.DROP, ...callSpecial(SPECIAL.Thing_ChangeTID, [0, TID.target]),
    PCD.BEGINPRINT, PCD.PUSHNUMBER, S.icn, PCD.PRINTSTRING, PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING,
    ...callFunc(FN.SpawnIntercept, [TID.turret, TID.target, S.ZxIcNetShot, SHOT_SPEED * ONE, FI.SETANGLE | FI.SETTRACER, 0, 0, 32 * ONE, 0, 0, 16 * ONE, 0, 0, TID.shot]),
    PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE] },
].map((s) => ({ ...s, type: SCRIPT.CLOSED, flags: SCRIPTF.NET }));

// [Doruk-Aksoy] A long room: the first player's start facing east at the second's, which faces back, the observer's out of the line of fire, and the turret south of the first facing north.
export function buildNetInterceptPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 192, y: 512, angle: 0, type: 1 });
  m.thing({ x: 704, y: 512, angle: 180, type: 2 });
  m.thing({ x: 192, y: 832, angle: 0, type: 3 });
  m.thing({ x: 192, y: 256, angle: 90, type: 30912, id: TID.turret });
  const behavior = acsScripts(SCRIPTS, STRINGS, { enhanced: true });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

const shotOf = (rows) => rows.find((r) => r.c === "ZxIcNetShot") ?? null;
const turretOf = (rows) => rows.find((r) => r.c === "ZxIcTurret") ?? null;
const healthOf = (rows, player) => rows.find((r) => r.player === player && r.c !== "ZxIcNetShot")?.health ?? null;

// [Doruk-Aksoy] What is wrong with a machine's projectile and turret against the server's.
export function judgeCopy(name, mine, server) {
  const faults = [];
  const shot = shotOf(mine), want = shotOf(server);
  if (!shot) faults.push(`${name} holds no projectile`);
  else if (want && ["vx", "vy", "vz"].some((k) => Math.abs(shot[k] - want[k]) > 0.01)) {
    faults.push(`${name}'s projectile flies at (${shot.vx}, ${shot.vy}, ${shot.vz}), not the server's (${want.vx}, ${want.vy}, ${want.vz})`);
  }
  const turret = turretOf(mine), turned = turretOf(server);
  if (!turret || !turned || Math.abs(turret.angle - turned.angle) > 0.5) faults.push(`${name}'s turret faces ${turret?.angle}, not the server's ${turned?.angle}`);
  return faults;
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const d = { exec: cap.exec, listen: cap.listen, waitTics: cap.waitTics, rows: actorRows, ...deps };
  const [shooter, target] = set.clients;
  await d.waitTics(set.server.c, 35);
  const heard = d.listen(set.server.c);
  await d.exec(shooter.c, "puke 1", { quietMs: 60 });
  for (let t = 0; t < 70 && !logged(heard.text(), "icn"); t += 5) await d.waitTics(set.server.c, 5);
  heard.off();
  const time = logged(heard.text(), "icn")?.[0];
  const faults = [];
  if (!(time > 0)) faults.push(`the server: fua_SpawnIntercept gave ${time}, not a time`);
  await d.waitTics(set.server.c, 6);
  const server = await d.rows(set.server.c);
  const turret = turretOf(server);
  if (!shotOf(server)) faults.push("the server: no projectile");
  if (!turret || Math.abs(turret.angle - 90) < 0.01) faults.push(`the server: the turret still faces ${turret?.angle}`);
  for (const m of set.clients) faults.push(...judgeCopy(who(m), await d.rows(m.c), server));
  await d.waitTics(set.server.c, 70);
  const want = 100 - SHOT_DAMAGE;
  const onServer = healthOf(await d.rows(set.server.c), 1), onTarget = healthOf(await d.rows(target.c), 1);
  if (onServer !== want) faults.push(`the server: the second player has ${onServer} health, not ${want}`);
  if (onTarget !== want) faults.push(`${who(target)}: its player has ${onTarget} health, not ${want}`);
  return result(label, faults, `the led shot aimed for ${(time / ONE).toFixed(2)} tics, every machine held it and the turned turret, and it hit for ${SHOT_DAMAGE}`);
}

// [Doruk-Aksoy] Two players and an observer on snapshots, on a LAN and at 200 ms.
export const CONFIGS = onSnapshots([{ name: "lan", players: 2, observers: 1 }, { name: "ping200", players: 2, observers: 1, lag: "200" }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netacsintercept", wad: buildNetInterceptPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
