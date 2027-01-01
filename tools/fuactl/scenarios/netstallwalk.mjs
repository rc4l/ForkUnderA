// [Kaori-Chani] A player runs at a solid monster while their client stands still for over a second,
// which then runs the tics it owes in one frame: exit 0 when none of those tics has them inside it.
//
// usage:  node scenarios/netstallwalk.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { result } from "../src/netacs.mjs";
import { readEngineLog, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { nameByNumber } from "./netpawnfollow.mjs";

// [Kaori-Chani] A frame this long owes more tics than a client runs at once, 34, in which a runner
// this fast passes the 512 units mirrors are solid in and the monster too.
export const STALL_MS = 1200, SPEED = 2;
export const RUNNER = "ZxStallRunner", POST = "ZxStallPost", PLAYER_TID = 200;
export const FROM_Y = 128, POST_Y = 2400, RADIUS = 32, STOP_Y = POST_Y - RADIUS - 16;
// [Kaori-Chani] Where the stall is to begin, the monster past the band and within its tics' run.
export const BAND = 512, STALL_FROM = [STOP_Y - 1000, POST_Y - BAND - 1], RUN_TICS = 52;
export const DECORATE = `
Actor ${RUNNER} : DoomPlayer\n{\n  Player.ForwardMove ${SPEED}, ${SPEED}\n}
Actor ${POST} 20640\n{\n  Radius ${RADIUS}\n  Height 128\n  +SOLID\n  States\n  {\n  Spawn:
    TROO A -1\n    Stop\n  }\n}\n`;
export const MAPINFO = `gameinfo\n{\n  playerclasses = "${RUNNER}"\n}\n`;

// [Kaori-Chani] Each tic the client runs, where that has its own player.
const walkScript = (at) => new AcsScript().label("tic").emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, 0,
  PCD.PRINTSTRING, PCD.PUSHNUMBER, PLAYER_TID, PCD.GETACTORY, PCD.PRINTNUMBER, PCD.ENDLOG,
  PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "tic").words(at);
export const SCRIPTS = [
  { number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
  { number: 2, type: SCRIPT.OPEN, flags: SCRIPTF.CLIENTSIDE, code: walkScript },
];

export function buildStallWalkPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 4096, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: FROM_Y, angle: 90, type: 1 });
  m.thing({ x: 256, y: POST_Y, angle: 270, type: 20640 });
  const behavior = acsScripts(SCRIPTS, ["zxwalk "]);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: MAPINFO }]);
}

// [Kaori-Chani] A log's places, a tic each.
export const placesOf = (text) => [...String(text ?? "").matchAll(/zxwalk (-?\d+)/g)]
  .map((r) => Number(r[1]) / 65536);

const invalid = (f) => `${f}, so the fixture is invalid`;

// [Kaori-Chani] What is wrong with a walk: `before` the stall it is outside the monster's band and
// near enough to reach it in the stall, and no place `after` is inside the monster.
export function walkFaults(before, after) {
  const from = before.at(-1) ?? NaN, top = Math.max(...after);
  if (!((from >= STALL_FROM[0]) && (from <= STALL_FROM[1])))
    return [invalid(`the stall began at ${from.toFixed(0)}, not in ${STALL_FROM.join(" to ")}`)];
  if (top < STOP_Y - 2) return [invalid(`the walk ended at ${top.toFixed(0)}, short of it`)];
  return top > STOP_Y + 1 ? [`the walk went ${(top - STOP_Y).toFixed(0)} units into it`] : [];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, [player] = set.clients;
  const from = readEngineLog(player.inst).length;
  await cap.send(player.c, "+forward");
  await cap.waitTics(sc, RUN_TICS);
  // [Kaori-Chani] Read where it was as the stall came, by the log's own order.
  await cap.exec(player.c, `echo zxstall; fua_debug_framestall_us ${STALL_MS * 1000}`,
    { quietMs: 60 });
  await cap.exec(player.c, "fua_debug_framestall_us 0", { quietMs: 60 });
  await cap.waitTics(sc, 70);
  await cap.exec(player.c, "-forward", { quietMs: 60 });
  const [before, after] = readEngineLog(player.inst).slice(from).split("zxstall").map(placesOf);
  return result(label, walkFaults(before, after ?? []), "no tic had the runner inside the monster");
}

const base = { players: 1, observers: 0 };
export const CONFIGS = [
  // [Kaori-Chani] Legacy's monsters are always solid.
  { name: "legacy", ...base, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...base, serverCvars: { ...SNAP_SERVER_CVARS } },
  { name: "snap3threaded", ...base, threaded: true, serverCvars: { ...SNAP_SERVER_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netstallwalk", wad: buildStallWalkPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
