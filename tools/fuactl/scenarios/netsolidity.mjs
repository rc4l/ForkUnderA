// [MGOOOOOO] A client's own player meets what its server does where a thing's states made it solid or let it go: a gate opened by A_UnsetSolid and a player whose own states let go let them run through at once, and a block A_SetSolid closed, a monster and a player frozen by ice and one a ChangeFlag closed hold them off; exit 0 when their own screen neither catches them at the open one nor runs them into the closed ones.
//
// usage:  node scenarios/netsolidity.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { solidPNG } from "../src/pngcore.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { actorRows, addPlayerStarts, repliesEachTic } from "../src/netacs.mjs";
import { atLevel3, LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";

// [MGOOOOOO] Lanes the width of what stands in them, a player's start and the thing's place along them, and the special that kills by ice (24).
const LANE = 64, GAP = 64, START = 96, AT = 512, LENGTH = 1024, ICE = 24, FROZEN_TID = 60, HOME = 10, STAND = 30, FREEZE = 9, LET_GO = 8, FREEZE_PLAYER = 7;
const READS = 60, PING = 100;
// [MGOOOOOO] Where a runner's middle comes to rest against a thing, whose half width is a player's own at a player.
const front = (lane) => AT - (lane.second ? 16 : 32) - 16;
// [MGOOOOOO] A frozen player may break after 75 tics, so the run at one starts nearer and is read for less.
const NEAR = 300, FEW = 30;
// [MGOOOOOO] How far into a closed thing a client's own body may show, and the least and most units a tic it may move through an open one at a run's 16.
const DEEP = 4, LEAST = 8, MOST = 24;
export const LANES = [
  { what: "the gate A_UnsetSolid opened", type: 30550, open: true },
  { what: "the block A_SetSolid closed", type: 30551, open: false },
  { what: "the monster ice froze", type: 30552, open: false, id: FROZEN_TID, before: FREEZE },
  { what: "the block A_ChangeFlag closed", type: 30553, open: false },
  { what: "the other player's body whose states let go", second: true, open: true, before: LET_GO },
  { what: "the other player ice froze", second: true, open: false, before: FREEZE_PLAYER, from: NEAR, reads: FEW },
];
const laneX = (k) => k * (LANE + GAP) + LANE / 2;

const DECORATE = [
  "ACTOR ZxGate 30550 { Radius 32 Height 64 +SOLID | States { Spawn: ZXST A 70 | ZXST A -1 A_UnsetSolid | Stop } }",
  "ACTOR ZxShut 30551 { Radius 32 Height 64 | States { Spawn: ZXST A 70 | ZXST A -1 A_SetSolid | Stop } }",
  "ACTOR ZxCold 30552 { Monster Radius 32 Height 64 Health 100 PushFactor 0 | States { Spawn: ZXST A -1 | Stop | Death: ZXST A -1 A_NoBlocking | Stop } }",
  'ACTOR ZxTold 30553 { Radius 32 Height 64 | States { Spawn: ZXST A 70 | ZXST A -1 A_ChangeFlag("SOLID", TRUE) | Stop } }',
  "ACTOR ZxBody : DoomPlayer { PushFactor 0 | States { LetGo: PLAY A 10 | PLAY A -1 A_UnsetSolid | Stop } }",
].join("\n").replaceAll(" | ", "\n");
const MAPINFO = 'gameinfo { playerclasses = "ZxBody" }\n';

const num = (v) => [PCD.PUSHNUMBER, v];
const put = (tid, k, y) => [...num(tid), ...num(laneX(k) * 65536), ...num(y * 65536), ...num(0), ...num(0), PCD.SETACTORPOSITION, PCD.DROP, PCD.TERMINATE];

export function buildSolidityPk3() {
  const m = new UdmfMap();
  const flats = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  LANES.forEach((lane, k) => {
    m.room(laneX(k) - LANE / 2, 0, laneX(k) + LANE / 2, LENGTH, flats, () => ({ side: { texturemiddle: "STARTAN2" } }));
    if (lane.type) m.thing({ x: laneX(k), y: AT, angle: 270, type: lane.type, ...(lane.id ? { id: lane.id } : {}) });
  });
  m.thing({ x: laneX(0), y: START, angle: 90, type: 1 });
  addPlayerStarts(m, [[laneX(LANES.length - 1), START]]);
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
    { number: FREEZE, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Damage, [FROZEN_TID, 1000, ICE]), PCD.TERMINATE] },
    { number: FREEZE_PLAYER, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Damage, [PLAYER_TID + 1, 1000, ICE]), PCD.TERMINATE] },
    { number: LET_GO, type: SCRIPT.CLOSED, code: [...num(PLAYER_TID + 1), ...num(0), ...num(1), PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE] },
    ...LANES.flatMap((lane, k) => [{ number: HOME + k, type: SCRIPT.CLOSED, code: put(PLAYER_TID, k, lane.from ?? START) },
      ...(lane.second ? [{ number: STAND + k, type: SCRIPT.CLOSED, code: put(PLAYER_TID + 1, k, AT) }] : [])])];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, ["LetGo"]) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: MAPINFO }, { name: "sprites/ZXSTA0.png", data: solidPNG([0, 200, 255]) }]);
}

// [MGOOOOOO] The least and the most units a tic a body running at an open thing moved, from a step before its front to a run's length past its back.
export function stepsPast(ys, from) {
  const steps = ys.slice(1).map((y, k) => y - ys[k]).filter((_, k) => ys[k] > from - 24 && ys[k] < AT + 160);
  return steps.length ? [Math.min(...steps), Math.max(...steps)] : [NaN, NaN];
}

// [MGOOOOOO] At level 3 a client has no copy of a thing but its mirror, whose solidity is its class's (docs/net-snapshot/design.md A6), so only the other player's body is judged there.
export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c, me = set.clients.find((c) => c.player === 0), lines = [];
  await cap.waitTics(sc, 90);
  for (const [k, lane] of LANES.entries()) {
    if (atLevel3(config) && !lane.second) continue;
    const reads = lane.reads ?? READS;
    await cap.exec(me.c, "-forward", { quietMs: 60 });
    if (lane.second) await cap.exec(sc, `puke ${STAND + k}`, { quietMs: 60 });
    if (lane.second) await cap.waitTics(sc, 10);
    if (lane.before) await cap.exec(sc, `puke ${lane.before}`, { quietMs: 60 });
    await cap.exec(sc, `puke ${HOME + k}`, { quietMs: 60 });
    await cap.waitTics(sc, 25);
    const reading = repliesEachTic(me.c, reads, [["player.camera", {}]]);
    await cap.send(me.c, "+forward");
    const ys = (await reading).map(({ replies: [r] }) => r?.y).filter((y) => typeof y === "number");
    const mine = (await actorRows(sc, { all: true })).find((r) => r.player === me.player);
    if (process.env.ZX_CHANGES_LOG) console.log(`${label} ${lane.what}: ${ys.map((y) => Math.round(y)).join(" ")} | the server's ${Math.round(mine?.y)}`);
    const passed = mine.y > AT + 48, [least, most] = stepsPast(ys, front(lane)), deep = Math.max(...ys) - front(lane);
    const right = passed === lane.open;
    const ok = right && ys.length > reads / 2 && (lane.open ? least >= LEAST && most <= MOST : deep <= DEEP);
    lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${lane.what}: ${right ? "" : `the server had them at ${mine.y.toFixed(0)}, so the fixture is invalid; `}${lane.open ? `on their own screen they moved ${least.toFixed(1)} to ${most.toFixed(1)} units a tic there (${LEAST} to ${MOST})` : `on their own screen they got ${deep.toFixed(1)} units into it (at most ${DEEP})`}`);
  }
  await cap.exec(me.c, "-forward", { quietMs: 60 });
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const link = { players: 2, observers: 0, lag: `${PING},${PING},${PING},${PING}`, clientCvars: { playerclass: "ZxBody" } };
export const CONFIGS = [
  { name: "level2", ...link, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...link, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...link, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsolidity", wad: buildSolidityPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
