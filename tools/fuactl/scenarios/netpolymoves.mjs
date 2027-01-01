// [MGOOOOOO] The ways a script moves a polyobject, by a distance, to a place and to a thing, each judged by where the client holds it once it is there: exit 0 when every client's stands where the server's does,
// a client that joined while it was on its way included, and when a door that slides as that client joins isn't heard to start again by those already there.
// A move cut short, by a script, by a move that overrides it or by a map reset, leaves it on every client where it leaves it on the server.
//
// usage:  node scenarios/netpolymoves.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who } from "../src/netacs.mjs";
import { addClient, LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { silentWav } from "./netmusic.mjs";
import { listen, heard } from "./netsoundonce.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const wall = () => ({ side: { texturemiddle: "STARTAN2" } }), MOVE_TO_SPOT = 86, STOP = 87, MOVE_TO = 88, OR_MOVE_TO = 89, OR_MOVE = 92, MAP_SPOT = 9001, SPOT_TID = 60, DOOR_SLIDE = 8, DOOR_SEQ = 21, RATE = 11025, DOOR_SECONDS = 3;
// [MGOOOOOO] Each polyobject's column, how it is told to go 256 north, and how long that takes at 8 units a tic; the last goes at 1 unit, so a client can join on the way.
export const MOVES = [
  { poly: 1, x: 256, name: "by a distance (Polyobj_Move)", code: callSpecial(SPECIAL.Polyobj_Move, [1, 64, 64, 256]) },
  { poly: 2, x: 512, name: "to a place (Polyobj_MoveTo)", code: callSpecial(MOVE_TO, [2, 64, 512, 512]) },
  { poly: 3, x: 768, name: "to a thing (Polyobj_MoveToSpot)", code: callSpecial(MOVE_TO_SPOT, [3, 64, SPOT_TID]) },
  { poly: 4, x: 1024, name: "to a place, with a client joining on the way", code: callSpecial(MOVE_TO, [4, 8, 1024, 512]), slow: true },
];
// [MGOOOOOO] The door slides half a unit a tic, so it is still at it 400 tics on, when the new client has long joined.
const DOOR = { poly: 5, x: 96, code: callSpecial(DOOR_SLIDE, [5, 4, 64, 200, 255]) }, JOIN_TICS = 385;
// [MGOOOOOO] Slow moves north that are cut short or overridden on the way: a client's ends or goes on as the server's does, at 1 unit a tic for those still `going`, so within LAG units of it.
const START = 256, NORTH = 64, LAG = 32, after = (tics, code) => [PCD.DELAYDIRECT, tics, ...code];
const CUTS = [
  { poly: 6, x: 1152, name: "to a place and stopped (Polyobj_Stop)", code: [...callSpecial(MOVE_TO, [6, 32, 1152, 704]), ...after(10, callSpecial(STOP, [6]))] },
  { poly: 7, x: 1280, name: "to a place, with a faster move over it that ends first (Polyobj_OR_MoveTo)", code: [...callSpecial(MOVE_TO, [7, 8, 1280, 704]), ...after(10, callSpecial(OR_MOVE_TO, [7, 64, 1280, 352]))], going: true },
  { poly: 8, x: 1408, name: "to a place, with a move by a distance over it that ends first (Polyobj_OR_Move)", code: [...callSpecial(MOVE_TO, [8, 8, 1408, 704]), ...after(10, callSpecial(OR_MOVE, [8, 64, NORTH, 96]))], going: true },
  { poly: 9, x: 1536, name: "to a place and put back by a map reset", code: callSpecial(MOVE_TO, [9, 32, 1536, 704]), reset: true },
  { poly: 10, x: 1664, name: "to a place, with a move by a distance over it, and put back by a map reset", code: [...callSpecial(MOVE_TO, [10, 8, 1664, 704]), ...after(10, callSpecial(OR_MOVE, [10, 8, NORTH, 96]))], reset: true },
  { poly: 11, x: 1792, name: "as a door, with a move by a distance over it, and put back by a map reset", code: [...callSpecial(DOOR_SLIDE, [11, 8, NORTH, 200, 255]), ...after(10, callSpecial(OR_MOVE, [11, 8, NORTH, 96]))], reset: true },
];
// [MGOOOOOO] Two moves at once, a quarter and an eighth of a unit a tic, both at it as the new client joins; the second then ends at 458 tics, which must not end the first on any client.
const BOTH = { poly: 12, x: 1920, name: "to a place, with a move by a distance over it, that one ending after a client joined", code: [...callSpecial(MOVE_TO, [12, 2, 1920, 704]), ...after(10, callSpecial(OR_MOVE, [12, 1, NORTH, 56]))] }, BOTH_SLACK = 12;
// [MGOOOOOO] How far both have it on the way as the second ends, which the new client has to be there before.
const BOTH_ENDS = START + 458 * 0.375;
const ALL = [...MOVES, DOOR, ...CUTS, BOTH];

export function buildPolysPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 768, ROOM, wall);
  [1, 2, 3, 4].forEach((type) => m.thing({ x: 96 + 64 * type, y: 64, angle: 90, type }));
  m.thing({ x: 768, y: 512, angle: 0, type: MAP_SPOT, id: SPOT_TID });
  for (const { poly, x } of ALL) {
    // [MGOOOOOO] Its shape, a 64 by 8 box walked so that every face points out, in a room of its own.
    const [bx, by] = [2048 + poly * 256, 128], tpl = m.room(bx - 96, 0, bx + 96, 256, ROOM, wall), side = { texturemiddle: "BIGDOOR1" };
    [[bx - 32, by - 4, bx + 32, by - 4], [bx + 32, by - 4, bx + 32, by + 4], [bx + 32, by + 4, bx - 32, by + 4], [bx - 32, by + 4, bx - 32, by - 4]]
      .forEach(([x1, y1, x2, y2], i) => m.wall(x1, y1, x2, y2, tpl, side, i ? undefined : { special: SPECIAL.Polyobj_StartLine, arg0: poly, arg2: poly === DOOR.poly ? DOOR_SEQ : 0 }));
    m.thing({ x: bx, y: by, angle: poly, type: ENGINE_THING.PolyAnchor });
    m.thing({ x, y: START, angle: poly, type: ENGINE_THING.PolySpawn });
  }
  const behavior = acsScripts(ALL.map(({ poly, code }) => ({ number: poly, type: SCRIPT.CLOSED, code: [...code, PCD.TERMINATE] })), []);
  return pk3([{ name: "SNDSEQ", data: `:ZxDoorSeq\n  playuntildone zx/doorgo\n  door ${DOOR_SEQ}\nend\n` }, { name: "SNDINFO", data: "zx/doorgo ZXDOOR\n" }, { name: "sounds/ZXDOOR.wav", data: silentWav(DOOR_SECONDS, RATE) }, { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }]);
}

const placeOf = async (c, poly) => {
  const [, x, y] = (await cap.exec(c, `fua_snap_polycheck ${poly}`, { quietMs: 60 })).match(/spot (-?\d+),(-?\d+)/) || [];
  return x === undefined ? "nowhere" : `${Math.round(x / 65536)},${Math.round(y / 65536)}`;
};

// [MGOOOOOO] What is wrong with where a cut move left the polyobject on a client, or null: `there` and `here` are "x,y" as placeOf gives them.
function cutFault(there, here, slack) {
  const [[tx, ty], [hx, hy]] = [there, here].map((s) => s.split(",").map(Number));
  return Math.abs(tx - hx) <= slack && Math.abs(ty - hy) <= slack ? null : `at ${here}, not within ${slack} units of the server's ${there}`;
}

// [MGOOOOOO] 200 tics after the second move ended, a client that ended the wrong one is 25 or 50 units behind.
async function judgeBoth(set, label) {
  await cap.waitTics(set.server.c, 200);
  const [there, ...held] = await Promise.all([set.server, ...set.clients].map((m) => placeOf(m.c, BOTH.poly))), y = Number(there.split(",")[1]);
  return [`${y > START && y < 704 ? "PASS" : "FAIL"} ${label} a polyobject moved ${BOTH.name} is at ${there} on the server`,
    ...held.map((here, i) => [who(set.clients[i]), cutFault(there, here, BOTH_SLACK), here]).map(([m, fault, here]) => `${fault ? "FAIL" : "PASS"} ${label} a polyobject moved ${BOTH.name}: ${m} holds it ${fault || `at ${here}`}`)];
}

async function judgeCut(set, label, { poly, x, name, going, reset }) {
  const sc = set.server.c, what = `${label} a polyobject moved ${name}`;
  await cap.exec(sc, `puke ${poly}`, { quietMs: 20 });
  if (reset) {
    await cap.waitTics(sc, 20);
    const y = Number((await placeOf(sc, poly)).split(",")[1]);
    if (!(y > START)) return [`FAIL ${what} stood at y ${y} on the server as the reset came, not past ${START}, so nothing was cut short`];
    await cap.exec(sc, "resetmap", { quietMs: 20 });
  }
  await cap.waitTics(sc, 70);
  const [there, ...held] = await Promise.all([sc, ...set.clients.map((m) => m.c)].map((c) => placeOf(c, poly)));
  const y = Number(there.split(",")[1]), right = there.startsWith(`${x},`) && (reset ? y === START : y > START && y < 704);
  return [`${right ? "PASS" : "FAIL"} ${what} is at ${there} on the server${right ? "" : `, not at ${x},${reset ? START : "somewhere short of 704"}`}`,
    ...held.map((here, i) => [set.clients[i], cutFault(there, here, going ? LAG : 0), here]).map(([m, fault, here]) => `${fault ? "FAIL" : "PASS"} ${what}: ${who(m)} holds it ${fault || `at ${here}`}`)];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [];
  for (const { poly, x, name, slow } of MOVES) {
    const ears = slow ? listen({ clients: set.clients.slice(0, 1) }, JOIN_TICS) : null;
    await cap.exec(sc, `puke ${poly}${slow ? `; puke ${DOOR.poly}; puke ${BOTH.poly}` : ""}`, { quietMs: 20 });
    if (slow) await addClient(set, { role: "observer" });
    if (slow) {
      const y = Number((await placeOf(sc, BOTH.poly)).split(",")[1]);
      if (!(y < BOTH_ENDS)) lines.push(`FAIL ${label} the fixture is invalid: the new client came as the polyobject of two moves was at y ${y}, not short of ${BOTH_ENDS}, so there was no second move to tell it of`);
    }
    if (slow) {
      const { starts } = heard((await ears)[0], "zx/doorgo", RATE);
      lines.push(`${starts === 1 ? "PASS" : "FAIL"} ${label} a door sliding as a client joins: ${who(set.clients[0])}, there before, hears it start ${starts} times`);
    }
    await cap.waitTics(sc, 70);
    const there = await placeOf(sc, poly);
    lines.push(`${there === `${x},512` ? "PASS" : "FAIL"} ${label} a polyobject moved ${name} is at ${there} on the server`);
    for (const m of set.clients) {
      const here = await placeOf(m.c, poly);
      lines.push(`${here === there ? "PASS" : "FAIL"} ${label} a polyobject moved ${name}: ${who(m)} holds it at ${here}`);
    }
  }
  lines.push(...await judgeBoth(set, label));
  for (const cut of CUTS) lines.push(...await judgeCut(set, label, cut));
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

// [MGOOOOOO] Survival, which map resets need, with a countdown that outlasts the run, so only resetmap resets the map.
const seats = { players: 1, observers: 0, clientCvars: { snd_sfxvolume: 0 } }, RESETS = { survival: 1, sv_survivalcountdowntime: 600 };
export const CONFIGS = [
  { name: "level2", ...seats, serverCvars: { ...LEVEL2_SNAP_CVARS, ...RESETS } },
  { name: "legacy", ...seats, serverCvars: { ...LEGACY_SERVER_CVARS, ...RESETS } },
  { name: "snap3", ...seats, serverCvars: { ...SNAP_SERVER_CVARS, ...RESETS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netpolymoves", wad: buildPolysPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
