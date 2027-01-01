// [MGOOOOOO] What clients see of things that move the map where the snapshots alone carry it (fua_snap_nolegacy 3), against the server and against level 2: a lift that prints nothing, a floor that drops at once with what a client keeps
// on it, a slow crusher that stays in step, stairs that wait to go back down, a lift told to stay down for good, a polyobject turning since before anyone came, a sound thing a script switches on, and more movers at once than there are slots for.
//
// usage:  node scenarios/netlevel3movers.mjs [port] [--config snap3|snap3bad|level2|legacy]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows, repliesEachTic } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";
import { changeMap } from "../src/netacs.mjs";
import { listen, heard } from "./netsoundonce.mjs";

const PLAT_DOWNWAITUPSTAY = 62, FLOOR_LOWERINSTANT = 66, GENERIC_CRUSHER = 205, STAIRS_BUILDUPDOOM = 217, THING_ACTIVATE = 130, SOUNDSEQUENCE_ED = 14066;
const TAG = { lift: 1, drop: 2, crusher: 3, stay: 5, grid: 6, stairs: 20 }, RUN = { lift: 1, drop: 2, crusher: 3, stair: 4, stay: 5, hum: 6, grid: 7 };
const PROP_ED = 14350, DUMMY_ED = 14351, HUM_TID = 40, ENV = 20, TURN = 50, RATE = 11025;
// [MGOOOOOO] The crusher's room is low so a stroke is short: down 3 units a tic, an eighth of a unit through the dummy.
export const CRUSH_TOP = 96, DUMMY_HEIGHT = 8, STAIR_HEIGHT = 16, STAIRS = 14, GRID = 34;
const FLAT = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const wall = () => ({ side: { texturemiddle: "STARTAN2" } }), trim = () => ({ texturetop: "STONE2", texturebottom: "STONE2" });
const DECORATE = `ACTOR ZxProp ${PROP_ED}
{
  Radius 8
  Height 16
  +CLIENTSIDEONLY
  States
  {
  Spawn:
    BON1 A -1
    Stop
  }
}
ACTOR ZxDummy ${DUMMY_ED}
{
  Radius 16
  Height ${DUMMY_HEIGHT}
  Health 1000000
  +SOLID
  +SHOOTABLE
  +NOBLOOD
  States
  {
  Spawn:
    BAR1 A -1
    Stop
  }
}
`;
const SNDSEQ = `:ZxHumSeq\n  playloop zx/hum2 35\n  environment ${ENV}\nend\n:ZxTurnSeq\n  playloop zx/turn 35\n  door ${TURN}\nend\n`;

export function buildMoversPk3() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1536, 1024, FLAT, wall);
  [1, 2, 3, 4].forEach((type) => m.thing({ x: 128 * type, y: 128, angle: 90, type }));
  const block = (i, props) => m.block(64 + 192 * i, 512, 160 + 192 * i, 608, { ...FLAT, texturefloor: "FLAT23", ...props }, room, trim, trim);
  block(0, { heightfloor: 64, id: TAG.lift });
  block(1, { heightfloor: 64, id: TAG.drop });
  block(2, { heightceiling: CRUSH_TOP, id: TAG.crusher });
  block(3, { heightfloor: 64, id: TAG.stay });
  for (let i = 0; i < STAIRS; i++) m.block(64 + 96 * i, 768, 128 + 96 * i, 832, { ...FLAT, texturefloor: "FLAT20", id: TAG.stairs + i }, room, trim, trim);
  m.thing({ x: 304, y: 560, angle: 0, type: PROP_ED });
  m.thing({ x: 496, y: 560, angle: 0, type: DUMMY_ED });
  m.thing({ x: 1100, y: 300, angle: 0, type: SOUNDSEQUENCE_ED, id: HUM_TID, arg0: ENV, dormant: true });
  // [MGOOOOOO] A polyobject that an OPEN script turns, so it turns before any client is there.
  const tpl = m.room(2048, 0, 2304, 256, FLAT, wall), side = { texturemiddle: "BIGDOOR1" };
  [[2112, 124, 2240, 124], [2240, 124, 2240, 132], [2240, 132, 2112, 132], [2112, 132, 2112, 124]].forEach(([x1, y1, x2, y2], i) =>
    m.wall(x1, y1, x2, y2, tpl, side, i === 0 ? { special: SPECIAL.Polyobj_StartLine, arg0: 1, arg2: TURN } : undefined));
  m.thing({ x: 2176, y: 128, angle: 1, type: ENGINE_THING.PolyAnchor });
  m.thing({ x: 600, y: 300, angle: 1, type: ENGINE_THING.PolySpawn });
  const run = (number, special, args) => ({ number, type: SCRIPT.CLOSED, code: [...callSpecial(special, args), PCD.TERMINATE] });
  const behavior = acsScripts([
    { number: 100, type: SCRIPT.OPEN, code: [PCD.DELAYDIRECT, 10, ...callSpecial(SPECIAL.Polyobj_RotateLeft, [1, 16, 255]), PCD.TERMINATE] },
    run(RUN.lift, PLAT_DOWNWAITUPSTAY, [TAG.lift, 32, 35]), run(RUN.drop, FLOOR_LOWERINSTANT, [TAG.drop, 0, 8]),
    run(RUN.crusher, GENERIC_CRUSHER, [TAG.crusher, 24, 24, 0, 10]), // [MGOOOOOO] Each stair is one step, up in 8 tics and down again 350 tics after it began, the next one 9 tics later.
    { number: RUN.stair, type: SCRIPT.CLOSED, code: [...Array.from({ length: STAIRS }, (_, i) => [...callSpecial(STAIRS_BUILDUPDOOM, [TAG.stairs + i, 16, STAIR_HEIGHT, 0, 350]), PCD.DELAYDIRECT, 9]).flat(), PCD.TERMINATE] },
    // [MGOOOOOO] A wait past sixteen bits, which cut to them would be 70 tics.
    run(RUN.stay, PLAT_DOWNWAITUPSTAY, [TAG.stay, 64, 65536 + 70]), run(RUN.hum, THING_ACTIVATE, [HUM_TID]),
  ]);
  // [MGOOOOOO] The second map's floors, more than the snapshots have slots for movers.
  const g = new UdmfMap(), side2 = 24 * GRID + 256, hall = g.room(0, 0, side2, side2, FLAT, wall);
  [1, 2, 3, 4].forEach((type) => g.thing({ x: 32 * type, y: 48, angle: 90, type }));
  for (let i = 0; i < GRID; i++) for (let j = 0; j < GRID; j++)
    g.block(128 + 24 * i, 128 + 24 * j, 144 + 24 * i, 144 + 24 * j, { ...FLAT, heightfloor: 64, id: TAG.grid }, hall, trim, trim);
  const gridRun = acsScripts([run(RUN.grid, SPECIAL.Floor_LowerByValue, [TAG.grid, 8, 64])]);
  return pk3([{ name: "decorate.txt", data: DECORATE }, { name: "SNDSEQ", data: SNDSEQ }, { name: "SNDINFO", data: "zx/hum2 ZXHUM2\nzx/turn ZXTURN\n" },
    { name: "sounds/ZXHUM2.wav", data: silentWav(1, RATE) }, { name: "sounds/ZXTURN.wav", data: silentWav(1, RATE) },
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", g, { behavior: gridRun })) }]);
}

// [MGOOOOOO] The sectors of the first map in the order they were made: the room, then its blocks.
const SECTOR = { lift: 1, drop: 2, crusher: 3, stay: 4, stairs: 5 };
const sectorOf = async (c, i) => (await c.rpc("world.sectorstate", { first: i, count: 1 })).sectors[0];

// [MGOOOOOO] The tics at which a crusher's ceiling turned, at the bottom and at the top, each reading { tic, ceiling }.
export function turnsOf(reads) {
  const turns = [];
  let way = 0, was = null;
  for (const { tic, ceiling } of reads) {
    if (was !== null && ceiling !== was) {
      const now = Math.sign(ceiling - was);
      if (way !== 0 && now !== way) turns.push({ tic, way: now });
      way = now;
    }
    was = ceiling;
  }
  return turns;
}

// [MGOOOOOO] The share of a client's tics in which its ceiling stands more than `far` units from where the server's stood, at the one delay between their clocks, near that of their first readings, taken at the same moment, that suits it best.
export const DELAY = 20;
export function apartShare(ours, theirs, far = 16) {
  const at = new Map(theirs.map((r) => [r.tic, r.ceiling]));
  const first = ours[0].tic - theirs[0].tic;
  let best = 1;
  for (let off = first - DELAY; off <= first + DELAY; off++) {
    const both = ours.filter((r) => at.has(r.tic - off));
    if (both.length >= ours.length / 2) best = Math.min(best, both.filter((r) => Math.abs(r.ceiling - at.get(r.tic - off)) > far).length / both.length);
  }
  return best;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [];
  const say = (ok, text) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${text}`);
  const puke = (n) => cap.exec(sc, `puke ${n}`, { quietMs: 20 });
  await cap.waitTics(sc, 70);
  const wanted = (await cap.exec(sc, "fua_snap_polycheck 1", { quietMs: 60 })).match(/sequence (\w+)/)?.[1];
  for (const m of set.clients) {
    const got = (await cap.exec(m.c, "fua_snap_polycheck 1", { quietMs: 60 })).match(/sequence (\w+)/)?.[1];
    say(got === "playing", `a polyobject turning since before they came: its sound is ${got} for ${who(m)} (server: ${wanted})`);
  }
  await Promise.all([puke(RUN.lift), puke(RUN.drop), puke(RUN.stay), puke(RUN.hum)]);
  await cap.waitTics(sc, 175);
  for (const m of set.clients) {
    const said = readEngineLog(m.inst).split("\n").filter((l) => l.startsWith("[mover]"));
    say(said.length === 0, `a lift starting prints ${said.length} lines to ${who(m)}${said.length ? `: "${said[0].slice(0, 40)}..."` : ""}`);
    const prop = (await actorRows(m.c, { all: true })).find((r) => r.c === "ZxProp"), floor = (await sectorOf(m.c, SECTOR.drop)).floor;
    say(!!prop && Math.abs(prop.z - floor) < 1, `a floor dropped at once: ${who(m)}'s own prop stands at ${prop?.z}, the floor at ${floor}`);
    const [ours, theirs] = [(await sectorOf(m.c, SECTOR.stay)).floor, (await sectorOf(sc, SECTOR.stay)).floor];
    say(Math.abs(ours - theirs) < 1, `a lift told to stay down: at ${ours} for ${who(m)}, the server's at ${theirs}`);
  }
  const hums = await listen(set, 70);
  hums.forEach((r, i) => say(heard(r, "zx/hum2").most === 1, `a sound thing switched on: ${who(set.clients[i])} hears ${heard(r, "zx/hum2").most} at once`));
  await puke(RUN.stair);
  // [MGOOOOOO] All of them up, none on its way down yet.
  await cap.waitTics(sc, 9 * STAIRS + 70);
  for (const m of set.clients) {
    const { sectors } = await m.c.rpc("world.sectorstate", { first: SECTOR.stairs, count: STAIRS });
    const short = Math.max(...sectors.map((s) => Math.abs(STAIR_HEIGHT - s.floor)));
    say(short < 0.5, `${STAIRS} stairs waiting to go down again: up to ${short} units off for ${who(m)}`);
  }
  await puke(RUN.crusher);
  const crush = [["world.sectorstate", { first: SECTOR.crusher, count: 1 }]];
  const reads = await Promise.all([sc, ...set.clients.map((m) => m.c)].map((c) => repliesEachTic(c, 1400, crush, { timeoutMs: 90000 })));
  const heights = reads.map((r) => r.map(({ tic, replies: [s] }) => ({ tic, ceiling: s.sectors[0].ceiling }))), turns = heights.map(turnsOf);
  set.clients.forEach((m, i) => {
    // [MGOOOOOO] A packet lost or late puts a crusher out for a moment; one that then stays out crushes players under a ceiling they see up.
    const share = apartShare(heights[i + 1], heights[0]);
    say(turns[0].length >= 10 && share <= 0.1, `a slow crusher: ${who(m)}'s ceiling stands far from the server's in ${Math.round(100 * share)}% of the tics (${turns[0].length} turns, ${turns[i + 1].length} here)`);
  });
  await changeMap(set, "MAP02");
  await cap.waitTics(sc, 70);
  await puke(RUN.grid);
  await cap.waitTics(sc, 175);
  for (const m of set.clients) {
    const { sectors } = await m.c.rpc("world.sectorstate", { first: 1, count: GRID * GRID });
    const up = sectors.filter((s) => s.floor > 1).length;
    say(up === 0, `${GRID * GRID} floors lowered at once: ${up} still up for ${who(m)}`);
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

// [MGOOOOOO] The second player's line has a ping and some jitter, a bad one's more of it and packets lost.
const seats = { players: 2, observers: 0, lag: "0,100", jitter: "0,20" }, bad = { ...seats, jitter: "0,60", loss: "0,10" };
// [MGOOOOOO] The bad line at level 3 only: below it the old commands move the map and come late together, which isn't this scenario's subject.
export const CONFIGS = [
  { name: "snap3", ...seats, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3bad", ...bad, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "level2", ...seats, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...seats, serverCvars: { ...LEGACY_SERVER_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netlevel3movers", wad: buildMoversPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
