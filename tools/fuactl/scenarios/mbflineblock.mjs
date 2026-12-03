// [Doruk-Aksoy] UZDoom's one line-blocking rule (P_IsBlockedByLine): exit 0 when, of two walkers chasing the player out of a zone ringed by
// player-blocking lines, the plain one leaves and the one flagged +BLOCKASPLAYER stays in, offline and on a server whose clients hold them where
// it does.
//
// usage:  node scenarios/mbflineblock.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const ZONE = { x0: 384, y0: 384, x1: 640, y1: 640 };
export const WALKERS = { free: "ZxFreeWalker", blocked: "ZxPlayerLineWalker" };
// [Doruk-Aksoy] Ten seconds of chasing, as A_Chase's random steps can leave a free walker in the zone after four.
export const CHASE_TICS = 350;

const walker = (name, ednum, flags) => [`actor ${name} ${ednum}`, "{", "\tHealth 1000", "\tRadius 16", "\tHeight 56", "\tSpeed 8", "\tMonster", ...flags,
  "\tStates", "\t{", "\tSpawn:", "\t\tPOSS A 4 A_Look", "\t\tLoop", "\tSee:", "\t\tPOSS AABBCCDD 3 A_Chase", "\t\tLoop", "\t}", "}"];
export const DECORATE = [...walker(WALKERS.free, 20400, []), ...walker(WALKERS.blocked, 20401, ["\t+BLOCKASPLAYER"]), ""].join("\n");

export function buildLineBlockMap() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  // [Doruk-Aksoy] The zone's floor matches the room's, so only its lines' blockplayers flag stands in a walker's way.
  m.block(ZONE.x0, ZONE.y0, ZONE.x1, ZONE.y1, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    room, () => ({}), () => ({}), () => ({ blockplayers: true }));
  m.thing({ x: 900, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[900, 640], [900, 384]]);
  m.thing({ x: 512, y: 448, angle: 0, type: 20400 });
  m.thing({ x: 512, y: 576, angle: 0, type: 20401 });
  return m;
}

export function buildLineBlockPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildLineBlockMap())) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

const inZone = (r) => r.x > ZONE.x0 && r.x < ZONE.x1 && r.y > ZONE.y0 && r.y < ZONE.y1;

// [Doruk-Aksoy] Where the walkers are not where the rule puts them on one instance: the plain one out of the zone, the flagged one in it.
export function judgeWalkers(rows, when) {
  const free = rows.find((r) => r.c === WALKERS.free), blocked = rows.find((r) => r.c === WALKERS.blocked);
  const faults = [];
  if (!free) faults.push(`${when}: no ${WALKERS.free}`);
  else if (inZone(free)) faults.push(`${when}: the plain walker never left the zone, so the lines blocked it (${free.x}, ${free.y})`);
  if (!blocked) faults.push(`${when}: no ${WALKERS.blocked}`);
  else if (!inZone(blocked)) faults.push(`${when}: the +BLOCKASPLAYER walker crossed a player-blocking line to (${blocked.x}, ${blocked.y})`);
  return faults;
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows } = deps;
  await waitTics(c, CHASE_TICS);
  const faults = judgeWalkers(await rows(c), "the game");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the plain walker left the zone and the +BLOCKASPLAYER one stayed in`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows } = deps;
  await waitTics(set.server.c, CHASE_TICS);
  const faults = judgeWalkers(await rows(set.server.c), "the server");
  for (const m of set.clients) faults.push(...judgeWalkers(await rows(m.c, { mirrors: 1 }), who(m)));
  return result(label, faults, "on the server and every client the plain walker left the zone and the +BLOCKASPLAYER one stayed in");
}

// [Doruk-Aksoy] Monsters kept, notarget toggled off (the launch turns it on), since the walkers must hear and chase the player.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 }, commands: ["notarget"] }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbflineblock", wad: buildLineBlockPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
