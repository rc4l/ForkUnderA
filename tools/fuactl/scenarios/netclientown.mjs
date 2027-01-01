// [MGOOOOOO] What each client makes or decides for itself, played with two players: a crusher's blood, a sign that faces whoever looks, the "Bullet Puff Type" option, a user variable read by a CLIENTSIDE script, a thing such a script moves and turns, a skull popped off a player and a frozen player's pieces; exit 0 when each client shows what one of the old netcode does.
//
// usage:  node scenarios/netclientown.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { solidPNG } from "../src/pngcore.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { actorRows, addPlayerStarts, drawnRows, repliesEachTic } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";

const CRUSHER = 5, MOVED = 12, SIGN = [512, 512], PROP = [512, 700], WENT = [600, 760], ICE = 24;
const MOVE_SCRIPT = 21, CRUSH_SCRIPT = 22, FREEZE_SCRIPT = 23, POP_SCRIPT = 24;
const num = (v) => [PCD.PUSHNUMBER, v];
const DECORATE = [
  "ACTOR ZxTank 30600 { Monster Radius 20 Height 56 Health 1000000 Mass 100000 | States { Spawn: ZXST A -1 | Stop } }",
  "ACTOR ZxSign 30601 { +NOGRAVITY Radius 8 Height 16 | States { Spawn: ZXST A 1 A_FaceConsolePlayer | Loop } }",
  'ACTOR ZxVar 30602 { +NOGRAVITY Radius 8 Height 16 | var int user_x; | States { Spawn: ZXST A 105 | ZXST A 35 A_SetUserVar("user_x", 7) | ZXST A 35 A_ClientsideACSExecute("ZxReadVar") | ZXST A -1 | Stop } }',
  "ACTOR ZxProp 30603 { +NOGRAVITY Radius 8 Height 16 | States { Spawn: ZXST A -1 | Stop } }",
  "ACTOR ZxPop : DoomPlayer { | States { XDeath: PLAY O 5 | PLAY P 5 A_SkullPop | PLAY Q -1 | Stop } }",
].join("\n").replaceAll(" | ", "\n");
const MAPINFO = 'gameinfo { playerclasses = "ZxPop" }\n';

export function buildOwnPk3() {
  const m = new UdmfMap();
  const flats = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const room = m.room(0, 0, 1024, 1024, flats, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(96, 768, 224, 896, { ...flats, id: CRUSHER }, room, () => ({}), () => ({}));
  m.thing({ x: 160, y: 832, angle: 0, type: 30600 });
  m.thing({ x: SIGN[0], y: SIGN[1], angle: 45, type: 30601 });
  m.thing({ x: 700, y: 900, angle: 0, type: 30602 });
  m.thing({ x: PROP[0], y: PROP[1], angle: 0, type: 30603, id: MOVED });
  m.thing({ x: 128, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[896, 512]]);
  const S = { read: 0, move: 1, says: 2, user: 3 };
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
    { name: "ZxReadVar", type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, code: [PCD.BEGINPRINT, ...num(S.says), PCD.PRINTSTRING, ...callFunc(ACSF.GetUserVariable, [0, S.user]), PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE] },
    { number: MOVE_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE | SCRIPTF.NET, code: [...num(MOVED), ...WENT.flatMap((v) => num(v * 65536)), ...num(32 * 65536), ...num(0), PCD.SETACTORPOSITION, PCD.DROP, ...num(MOVED), ...num(0x4000), PCD.SETACTORANGLE, PCD.TERMINATE] },
    { number: CRUSH_SCRIPT, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Ceiling_CrushAndRaise, [CRUSHER, 32, 1]), PCD.TERMINATE] },
    { number: FREEZE_SCRIPT, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Damage, [PLAYER_TID, 1000, ICE]), PCD.TERMINATE] },
    { number: POP_SCRIPT, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Damage, [PLAYER_TID + 1, 10000, 0]), PCD.TERMINATE] }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, ["ZxReadVar", "ZxMove", "ZXVAR ", "user_x"]) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: MAPINFO }, { name: "sprites/ZXSTA0.png", data: solidPNG([0, 200, 255]) }]);
}

const eachTic = async (c, tics) => (await repliesEachTic(c, tics, [["world.actors", { limit: 100000, all: true, mirrors: true }]])).map(({ replies: [r] }) => drawnRows(r?.actors || []));
const most = (tics, cls) => Math.max(0, ...tics.map((rows) => rows.filter((r) => r.c === cls).length));
const turned = (a, b) => Math.abs(((a - b + 540) % 360) - 180);

export async function judgeNetplay(set, label) {
  const sc = set.server.c, [one, two] = [0, 1].map((p) => set.clients.find((c) => c.player === p)), lines = [];
  const line = (ok, what, says) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${what}: ${says}`);
  await cap.exec(two.c, "cl_pufftype 1", { quietMs: 60 });
  await cap.waitTics(sc, 200);

  const signs = await Promise.all([one, two].map(async (m) => {
    const rows = drawnRows(await actorRows(m.c, { all: true, mirrors: true })), sign = rows.find((r) => r.c === "ZxSign"), me = rows.find((r) => r.player === m.player);
    return turned(sign.angle, (Math.atan2(me.y - sign.y, me.x - sign.x) * 180) / Math.PI);
  }));
  line(signs.every((d) => d < 10), "a sign that faces whoever looks", `${signs.map((d) => d.toFixed(0)).join(" and ")} degrees from the two viewers`);

  const said = [one, two].map((m) => [...readEngineLog(m.inst).matchAll(/ZXVAR (-?\d+)/g)].map((x) => x[1]).join(" "));
  line(said.every((s) => s === "7"), "a variable a CLIENTSIDE script reads", `the clients read "${said.join('" and "')}", 7 being right`);

  await cap.exec(one.c, `puke ${MOVE_SCRIPT}`, { quietMs: 60 });
  await cap.waitTics(sc, 20);
  const prop = drawnRows(await actorRows(one.c, { all: true, mirrors: true })).find((r) => r.c === "ZxProp"), off = Math.hypot(prop.x - WENT[0], prop.y - WENT[1]), wrong = turned(prop.angle, 90);
  line(off < 1 && wrong < 1, "a thing a CLIENTSIDE script moved and turned", `drawn ${off.toFixed(0)} units and ${wrong.toFixed(0)} degrees from where the script put it`);

  const crushing = Promise.all([one, two].map((m) => eachTic(m.c, 105)));
  await cap.exec(sc, `puke ${CRUSH_SCRIPT}`, { quietMs: 60 });
  const bled = (await crushing).map((tics) => most(tics, "Blood"));
  line(bled.every((n) => n >= 2), "a crusher's blood", `${bled.join(" and ")} drops at once at the most on the two screens (at least 2)`);

  const watching = eachTic(two.c, 105);
  await cap.exec(one.c, "+attack", { quietMs: 60 });
  const puffs = await watching;
  await cap.exec(one.c, "-attack", { quietMs: 60 });
  line(most(puffs, "BulletPuff") === 0, "puffs as particles", `${puffs.filter((rows) => rows.some((r) => r.c === "BulletPuff")).length} of ${puffs.length} tics drew another's puff as a sprite with cl_pufftype 1`);

  const popping = Promise.all([one, two].map((m) => eachTic(m.c, 70)));
  await cap.exec(sc, `puke ${POP_SCRIPT}`, { quietMs: 60 });
  const skulls = (await popping).map((tics) => most(tics, "BloodySkull"));
  line(skulls.every((n) => n === 1), "a popped skull", `the other player saw ${skulls[0]} and its owner ${skulls[1]}`);

  const freezing = Promise.all([one, two].map((m) => eachTic(m.c, 700)));
  await cap.exec(sc, `puke ${FREEZE_SCRIPT}`, { quietMs: 60 });
  const pieces = (await freezing).map((tics) => most(tics, "IceChunk"));
  line(pieces.every((n) => n >= 20 && n <= 45), "a frozen player's pieces", `${pieces[0]} on their own screen and ${pieces[1]} on the other's (one set is 24 to 36)`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const link = { players: 2, observers: 0, clientCvars: { playerclass: "ZxPop" } };
export const CONFIGS = [
  { name: "level2", ...link, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...link, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...link, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netclientown", wad: buildOwnPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
