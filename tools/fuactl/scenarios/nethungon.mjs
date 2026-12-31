// [MGOOOOOO] What a client's script hangs on a thing by its TID each tic stays on the body that client draws: on another player running, on a walking monster and on a missile; exit 0 when none trails further than the old netcode's.
//
// usage:  node scenarios/nethungon.mjs [port] [--config level2|level2inline|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { solidPNG } from "../src/pngcore.mjs";
import { ACSF, AcsScript, acsScripts, callFunc, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { repliesEachTic } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";
import { drawnBody } from "./netplayerseen.mjs";

const LENGTH = 4096, RUN = 2, SHOOT = 3, READS = 40, TICS = 150;
// [MGOOOOOO] Units a tic of the runner, the walker and the missile, and the TIDs of the last two; what is hung on each has the TID HUNG on.
const SPEED = { player: 16, monster: 12, missile: 20 }, MONSTER_TID = 142, MISSILE_TID = 143, SHOT_TID = 144, HUNG = 151;
// [MGOOOOOO] What is hung, the thing under it, and how many of that thing's steps it may be behind where the script ran before the frame's newest records came: at snapshot level 3, and at level 2 with the client's tics on the game thread; nowhere else any.
export const HANGS = [
  { on: "player", tid: PLAYER_TID, hung: "ZxOnPlayer", steps: 0 },
  { on: "monster", tid: MONSTER_TID, hung: "ZxOnMonster", steps: 1 },
  { on: "missile", tid: SHOT_TID, hung: "ZxOnMissile", steps: 1 },
];
const SLACK = 4;

const DECORATE = [
  ...HANGS.map(({ hung }) => `ACTOR ${hung} { +NOINTERACTION +NOBLOCKMAP | +CLIENTSIDEONLY | States { Spawn: ZXST A -1 | Stop } }`),
  `ACTOR ZxWalk 30540 { Monster Radius 16 Height 56 Speed ${SPEED.monster} +NOTARGETSWITCH | States { Spawn: ZXST A 1 A_Look | Loop | See: ZXST A 1 A_Chase("","") | Loop } }`,
  `ACTOR ZxShot { Projectile Radius 8 Height 8 Speed ${SPEED.missile} | States { Spawn: ZXST A -1 | Stop | Death: ZXST A 1 | Stop } }`,
].join("\n").replaceAll(" | ", "\n");

const num = (v) => [PCD.PUSHNUMBER, v];
const runCode = Array.from({ length: TICS }, () => [...callFunc(ACSF.SetActorVelocity, [PLAYER_TID, 0, SPEED.player * 65536, 0, 0, 0]), PCD.DROP, PCD.DELAYDIRECT, 1]).flat();
// [MGOOOOOO] Each client's own: a thing spawned for each hang, then set where its TID stands, every tic.
const hangCode = (start) => {
  const s = new AcsScript();
  HANGS.forEach((h, k) => s.emit(...callFunc(ACSF.SpawnForced, [k, 0, 0, 0, HUNG + k, 0]), PCD.DROP));
  s.label("tic");
  HANGS.forEach((h, k) => s.emit(...num(HUNG + k), ...num(h.tid), PCD.GETACTORX, ...num(h.tid), PCD.GETACTORY, ...num(h.tid), PCD.GETACTORZ, ...num(0), PCD.SETACTORPOSITION, PCD.DROP));
  return s.emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "tic").words(start);
};

export function buildHungPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, LENGTH, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 192, y: 128, angle: 90, type: 1 });
  // [MGOOOOOO] The viewer, near enough that no mirror here is a far one, which is visited one frame in eight.
  m.thing({ x: 576, y: 1800, angle: 270, type: 2 });
  // [MGOOOOOO] Woken by the run, so it is still on its way to the viewer while read.
  m.thing({ x: 576, y: 256, angle: 90, type: 30540, id: MONSTER_TID, dormant: true });
  m.thing({ x: 832, y: 256, angle: 90, type: 9001, id: 60 });
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
    { number: RUN, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Activate, [MONSTER_TID]), ...runCode, PCD.TERMINATE] },
    { number: SHOOT, type: SCRIPT.CLOSED, code: [...num(60), ...num(HANGS.length), ...num(64), ...num(SPEED.missile * 8), ...num(0), ...num(0), ...num(MISSILE_TID), PCD.SPAWNPROJECTILE, PCD.DELAYDIRECT, 1,
      // [MGOOOOOO] No netcode tells a client the TID a shot is given as it spawns, only one it is changed to.
      ...callSpecial(SPECIAL.Thing_ChangeTID, [MISSILE_TID, SHOT_TID]), PCD.TERMINATE] },
    { number: 4, type: SCRIPT.OPEN, flags: SCRIPTF.CLIENTSIDE, code: hangCode }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, [...HANGS.map((h) => h.hung), "ZxShot"]) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "sprites/ZXSTA0.png", data: solidPNG([0, 200, 255]) }]);
}

const middle = (list) => [...list].sort((a, b) => a - b)[Math.floor(list.length / 2)];
const drawn = (rows, c) => rows.find((r) => r.c === c && r.mirror) || rows.find((r) => r.c === c);

export async function judgeNetplay(set, label) {
  const sc = set.server.c, player = set.clients.find((c) => c.role === "player"), eye = set.clients.find((c) => c.role === "observer").c;
  await cap.waitTics(sc, 70);
  await cap.exec(sc, `puke ${RUN}; puke ${SHOOT}`);
  await cap.waitTics(sc, 30);
  const read = await repliesEachTic(eye, READS, [["world.actors", { limit: 100000, all: true, mirrors: true }]]);
  const bodyOf = { player: (rows) => drawnBody(rows, player.player), monster: (rows) => drawn(rows, "ZxWalk"), missile: (rows) => drawn(rows, "ZxShot") };
  const lines = HANGS.map(({ on, hung, steps }) => {
    const at = read.flatMap(({ replies: [r] }) => {
      const rows = r?.actors || [], body = bodyOf[on](rows), over = rows.find((a) => a.c === hung);
      // [MGOOOOOO] A tic no frame was drawn in leaves a mirror at its last end, which nobody saw beside this tic's hung thing.
      return body && over && body.y !== body.py ? [{ off: body.y - over.y, from: body.py, to: body.y, hung: over.y }] : [];
    });
    if (process.env.ZX_CHANGES_LOG) console.log(`${label} ${on}: ` + at.slice(8, 16).map((r) => [r.from, r.to, r.hung].map((v) => v.toFixed(1)).join(" ")).join(" | "));
    const off = middle(at.map((r) => r.off)), step = middle(at.slice(1).map((r, k) => Math.abs(r.to - at[k].to))), most = (/(snap3|level2)$/.test(label) ? steps : 0) * SPEED[on] + SLACK;
    const ok = at.length > READS / 4 && step > SPEED[on] / 2 && Math.abs(off) <= most;
    return `${ok ? "PASS" : "FAIL"} ${label} on a ${on}: ${at.length ? `${off.toFixed(1)} units behind the drawn body in the middle (${Math.min(...at.map((r) => r.off)).toFixed(1)} to ${Math.max(...at.map((r) => r.off)).toFixed(1)}, at most ${most}), which moves ${step.toFixed(1)} a tic, over ${at.length} tics` : "nothing read"}`;
  });
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

// [MGOOOOOO] A window that waits for the screen's refresh behind others misses whole tics.
const seats = { players: 1, observers: 1, clientCvars: { vid_vsync: 0 } };
export const CONFIGS = [
  { name: "level2", ...seats, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "level2inline", ...seats, serverCvars: { ...LEVEL2_SNAP_CVARS }, clientCvars: { ...seats.clientCvars, fua_client_gamethread: 0 } },
  { name: "legacy", ...seats, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...seats, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "nethungon", wad: buildHungPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
