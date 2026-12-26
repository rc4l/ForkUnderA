// [Kaori-Chani] A barrel whose Death is zero-tic states and then Stop, killed as a player walks at
// it, while a second client's slow link has the server hold the barrel's last record: exit 0 when
// the player's own client walks on through where it stood, as the server's player does, and isn't
// stopped by what it no longer draws. Legacy, whose client destroys the barrel, is the control.
//
// usage:  node scenarios/netgonewalk.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { AcsScript, acsScripts, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { result, repliesEachTic } from "../src/netacs.mjs";
import { atLevel3, LEGACY_SERVER_CVARS, readEngineLog, SNAP_SERVER_CVARS }
  from "../src/netplay.mjs";
import { nameByNumber, numberFaults, PLAYER_TID } from "./netpawnfollow.mjs";

export const BARREL = "ZxWalkBarrel", BARREL_TID = 60, PCD_SPAWN = 149;
// [Kaori-Chani] The walk's row and start, and the barrel's place on it: two of radius 16 touch
// REACH apart.
export const WALK_X = 256, START_Y = 64, BARREL_Y = 1024, REACH = 32;
// [Kaori-Chani] How far short of touching it the server's player is at the kill: at a walk's 8.3
// units a tic long enough for the walker's client to hear of it, and well inside the hold.
export const KILL_SHORT = 130;
// [Kaori-Chani] The player's ping, whose client predicts them over that many tics more, each of
// which a barrel still there stops, and the second client's, whose acknowledgement comes some 30
// tics after the kill.
export const WALK_PING = 100, SLOW_PING = 900;
// [Kaori-Chani] Scripts: the server's, which spawns the barrel, kills it and logs its player, and
// the client's, which logs where it reads its own; their tags and how long each logs.
export const KILL_SCRIPT = 2, SEE_SCRIPT = 3, TAG = "ZXWALK ", SEE_TICS = 220;
// [Kaori-Chani] A step under this share of the usual one is a player held up.
export const HELD_SHARE = 0.5;
// [Kaori-Chani] The barrel's height, a quarter of which its death leaves it (AActor::Die), still
// past the 24 a player steps up, who would otherwise walk over it.
export const BARREL_HEIGHT = 128;

const invalid = (f) => `${f}, so the fixture is invalid`;

export const DECORATE = `
Actor ${BARREL}
{
  +SOLID
  +SHOOTABLE
  +NOBLOOD
  Radius 16
  Height ${BARREL_HEIGHT}
  Health 10
  States
  {
  Spawn:
    BAR1 A -1
    Stop
  Death:
    TNT1 A 0 A_SpawnItemEx("ZxWalkMark", 0, 0, 0, 0, 0, 0, 0, SXF_CLIENTSIDE)
    Stop
  }
}

Actor ZxWalkMark
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 1
    Stop
  }
}
`;
const STRINGS = [BARREL, TAG, " "];

// [Kaori-Chani] "ZXWALK <level time> <y>" each tic for SEE_TICS, `each` run first on every one.
const logged = (script, each) => {
  script.label("tic");
  each(script);
  return script.label("log").emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING, PCD.TIMER,
    PCD.PRINTNUMBER, PCD.PUSHNUMBER, 2, PCD.PRINTSTRING, PCD.PUSHNUMBER, PLAYER_TID, PCD.GETACTORY,
    PCD.PRINTNUMBER, PCD.ENDLOG, PCD.DELAYDIRECT, 1, PCD.INCSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 0,
    PCD.PUSHNUMBER, SEE_TICS, PCD.LT).jump(PCD.IFGOTO, "tic").emit(PCD.TERMINATE);
};
export const seeCode = (start) => logged(new AcsScript(), () => {}).words(start);
// [Kaori-Chani] The kill, by its health so it takes Death, on every tic past the place, of which
// the first has a barrel to kill.
export const killCode = (start) => logged(new AcsScript().emit(PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER,
  WALK_X * 65536, PCD.PUSHNUMBER, BARREL_Y * 65536, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, BARREL_TID,
  PCD.PUSHNUMBER, 64, PCD_SPAWN, PCD.DROP), (s) => s.emit(PCD.PUSHNUMBER, PLAYER_TID,
  PCD.GETACTORY, PCD.PUSHNUMBER, (BARREL_Y - REACH - KILL_SHORT) * 65536, PCD.LT)
  .jump(PCD.IFGOTO, "log").emit(...callSpecial(SPECIAL.Thing_Destroy, [BARREL_TID, 0])))
  .words(start);

export function buildGoneWalkPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 2560, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: WALK_X, y: START_Y, angle: 90, type: 1 });
  m.thing({ x: 64, y: START_Y, angle: 90, type: 2 });
  const scripts = [
    { number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
    { number: KILL_SCRIPT, type: SCRIPT.CLOSED, code: killCode },
    { number: SEE_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE | SCRIPTF.NET,
      code: seeCode },
  ];
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
  { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] A machine's logged walk, { t, y } a tic.
export const walkOf = (text) => [...String(text).matchAll(new RegExp(`${TAG}(\\d+) (-?\\d+)`, "g"))]
  .map((m) => ({ t: Number(m[1]), y: Number(m[2]) / 65536 }));

// [Kaori-Chani] A walk's steps a tic that start within reach of the barrel's place, or a step short
// of it, and its usual step, the median of those before.
export function crossingOf(walk) {
  const steps = walk.slice(1).map((b, i) => ({ from: walk[i].y, t: b.t,
    by: (b.y - walk[i].y) / Math.max(1, b.t - walk[i].t) }));
  const before = steps.filter((s) => (s.from > BARREL_Y / 2)
    && (s.from < BARREL_Y - REACH - KILL_SHORT)).map((s) => s.by).sort((a, b) => a - b);
  const usual = before.length ? before[Math.floor(before.length / 2)] : 0;
  const over = steps.filter((s) => s.from > BARREL_Y - REACH - usual * 1.5
    && s.from < BARREL_Y + REACH);
  return { usual, steps: over.length, held: over.filter((s) => s.by < usual * HELD_SHARE).length,
    passed: walk.some((r) => r.y > BARREL_Y + REACH) };
}

// [Kaori-Chani] A walk's faults: on the server only not getting there, the fixture's, as its steps
// come as the player's commands do.
export function walkFaults(c, name, server = false) {
  if (!(c.usual > 4)) return [invalid(`${name} walked at ${c.usual.toFixed(1)} units a tic`)];
  if (!c.passed) {
    const f = `${name} never got past the barrel's place`;
    return [server ? invalid(f) : f];
  }
  return (c.held && !server) ? [`${name} was held up on ${c.held} of ${c.steps} tics through the `
    + "barrel's place"] : [];
}

// [Kaori-Chani] Whether the client held the barrel's mirror to the end of its crossing, from its
// reads of the barrel and of itself: without it the walk shows nothing.
export function heldThrough(reads, player) {
  const seen = reads.map(({ replies: [r] }) => ({
    barrel: (r?.actors || []).some((a) => a.c === BARREL),
    y: (r?.actors || []).find((a) => (a.player === player) && !a.mirror)?.y }));
  const over = seen.filter((s) => (s.y > BARREL_Y - REACH) && (s.y < BARREL_Y));
  return (over.length > 0) && over.every((s) => s.barrel);
}

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  const logFrom = [set.server, player].map((m) => readEngineLog(m.inst).length);
  await cap.send(sc, `puke ${KILL_SCRIPT}`);
  await cap.send(player.c, `puke ${SEE_SCRIPT}`);
  await cap.send(player.c, "+forward");
  const reads = await repliesEachTic(player.c, SEE_TICS - 40, [["world.actors",
    { limit: 100000, all: true }]]);
  await cap.exec(player.c, "-forward", { quietMs: 60 });
  await cap.waitTics(sc, 50);
  const [server, client] = [set.server, player].map((m, i) =>
    crossingOf(walkOf(readEngineLog(m.inst).slice(logFrom[i]))));
  const faults = [...numberFaults(player), ...walkFaults(server, "the server's player", true),
    ...walkFaults(client, "the player's own client")];
  const held = heldThrough(reads, player.player);
  if (atLevel3(config) && !held)
    faults.push(invalid("the client's barrel was gone before the player got there"));
  const r = result(label, faults, "the client's player walks through the barrel's place");
  const text = (c) => `${c.usual.toFixed(1)} units a tic, held up on ${c.held} of ${c.steps}`;
  return { ...r, line: `${r.line}; the server's player: ${text(server)}; the client's: `
    + `${text(client)}, the record ${held ? "" : "not "}held through it` };
}

const seats = { players: 1, observers: 1, lag: `${WALK_PING},${SLOW_PING}`,
  clientCvars: { cl_run: 0 } };
export const CONFIGS = [
  { name: "legacy", ...seats, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", ...seats, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netgonewalk", wad: buildGoneWalkPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
