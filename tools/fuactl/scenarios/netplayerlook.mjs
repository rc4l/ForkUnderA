// [MGOOOOOO] How a player looks to everybody else, hosted with an observer and a late joiner: exit 0 when each draws a player held in a pose its class inherits from 101 parents up, and in one whose shared states only keep the picture its class set in no time, as MM8BDM's pain does both, in those frames, and draws it turned over while +REVERSEGRAVITY hangs it from the ceiling and upright before and after, on snapshot levels 2 and 3.
//
// usage:  node scenarios/netplayerlook.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient } from "../src/netplay.mjs";
import { addPlayerStarts, onSnapshots, who } from "../src/netacs.mjs";
import { drawnRow } from "./netrunanim.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [MGOOOOOO] The class, the empty slots between it and the class whose states it shares, MM8BDM's count, and the frames of its rest, the shared pose and the kept picture.
export const CLASS = "ZxDeepPlayer", SLOTS = 100, FRAMES = { rest: "A", pose: "GH", kept: "E" };
// [MGOOOOOO] The scripts that hold the player in the pose or the kept picture, let it go, and turn its gravity over and back.
export const POSE = 1, KEPT = 2, REST = 3, FLIP = 4, UNFLIP = 5;
const STRINGS = ["ZxPose", "ZxHurt", "Spawn", "REVERSEGRAVITY"];
// [MGOOOOOO] The tics a look is read over, ten passes of the pose's two frames, and those a turned player takes to reach its ground.
export const LOOK_TICS = 80, SETTLE_TICS = 70;

// [MGOOOOOO] The shared states loop, so a client told no state, or one that keeps its picture and not the picture, would show another frame however long it looks.
export function decorate(slots = SLOTS) {
  const shared = `actor ZxSharedLook : DoomPlayer\n{\n  States\n  {\n  ZxPose:\n    PLAY G 4\n    PLAY H 4\n    Loop\n  ZxKeep:\n    "----" A 4\n    "----" B 4\n    Loop\n  }\n}\n`;
  const empty = Array.from({ length: slots }, (_, i) => `actor ZxSlot${i + 1} : ${i ? `ZxSlot${i}` : "ZxSharedLook"} {}\n`).join("");
  return `${shared}${empty}actor ${CLASS} : ZxSlot${slots}\n{\n  Player.DisplayName "${CLASS}"\n  States\n  {\n  Spawn:\n    PLAY A -1\n    Loop\n  ZxHurt:\n    PLAY ${FRAMES.kept} 0\n    Goto ZxKeep\n  }\n}\n`;
}
export const KEYCONF = `clearplayerclasses\naddplayerclass ${CLASS}\n`;

export function buildScripts() {
  const state = (label) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, label, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE];
  const gravity = (on) => [...callFunc(ACSF.SetActorFlag, [0, 3, on]), PCD.DROP, PCD.TERMINATE];
  return [[POSE, state(0)], [KEPT, state(1)], [REST, state(2)], [FLIP, gravity(1)], [UNFLIP, gravity(0)]]
    .map(([number, code]) => ({ number, type: SCRIPT.CLOSED, flags: SCRIPTF.NET, code }));
}

export function buildPlayerLookPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 640, angle: 270, type: 1 });
  addPlayerStarts(m, [[256, 256], [768, 256]]);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(buildScripts(), STRINGS) })) },
    { name: "decorate.txt", data: decorate() },
    { name: "keyconf.txt", data: KEYCONF },
    { name: "mapinfo.txt", data: `map MAP01 "Look room"\n{\n}\n` },
  ]);
}

// [MGOOOOOO] What is wrong with the looks a machine drew the player in, each { frame, turned }: the wanted frames and no other, each look turned over or upright as wanted.
export function judgeLooks(looks, wanted, turned) {
  if (looks.length < LOOK_TICS / 8) return [`drew the player in only ${looks.length} looks`];
  const frames = [...new Set(looks.map((l) => l.frame))].sort().join("");
  const wrong = looks.filter((l) => l.turned !== turned).length;
  return [
    ...(frames !== wanted ? [`drew frames ${frames}, not ${wanted}`] : []),
    ...(wrong ? [`drew it ${turned ? "upright" : "turned over"} in ${wrong} of ${looks.length} looks`] : []),
  ];
}

// [MGOOOOOO] The looks a machine draws the player in over LOOK_TICS of its tics.
export async function readLooks(c, player) {
  const looks = [];
  for (let from = null, tic = null; from === null || tic - from < LOOK_TICS;) {
    const res = await c.rpc("world.actors", { players: true, mirrors: true });
    const row = drawnRow(res?.actors, player);
    if (row && res.tic !== tic) looks.push({ frame: row.sprite.slice(4, 5), turned: Boolean(row.turned) });
    tic = res.tic;
    from ??= tic;
    await cap.waitTics(c, 2);
  }
  return looks;
}

export async function judgeNetplay(set, label) {
  const player = set.clients.find((c) => c.role === "player");
  const machines = [{ c: set.server.c, role: "server" }, ...set.clients.filter((c) => c !== player)];
  const faults = [];
  const step = async (name, scripts, frames, turned, on = machines) => {
    for (const s of scripts) await cap.exec(player.c, `puke ${s}`, { quietMs: 60 });
    await cap.waitTics(set.server.c, SETTLE_TICS);
    const looks = await Promise.all(on.map((m) => readLooks(m.c, player.player)));
    looks.forEach((l, i) => faults.push(...judgeLooks(l, frames, turned).map((f) => `${name}, ${who(on[i])} ${f}`)));
  };
  await step("at rest", [], FRAMES.rest, false);
  await step("in the pose", [POSE], FRAMES.pose, false);
  await step("in the kept picture on the ceiling", [KEPT, FLIP], FRAMES.kept, true);
  const late = await addClient(set, { role: "latejoin" });
  await step("in the kept picture on the ceiling", [], FRAMES.kept, true, [late]);
  machines.push(late);
  await step("in the pose on the ceiling", [POSE], FRAMES.pose, true);
  await step("back at rest on the floor", [REST, UNFLIP], FRAMES.rest, false);
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")}`
    : `PASS ${label}: the server, the observer and the late joiner drew the inherited pose and the kept picture, and the player turned over only on the ceiling`], failed: faults.length ? 1 : 0 };
}

export const CONFIGS = onSnapshots([{ name: "snap2", players: 1, observers: 1 }, { name: "snap3ping100", players: 1, observers: 1, lag: "100,100", serverCvars: { fua_snap_nolegacy: 3 } }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netplayerlook", wad: buildPlayerLookPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
