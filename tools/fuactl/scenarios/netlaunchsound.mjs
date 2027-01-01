// [rc4l] A rocket fired across a room online: exit 0 when the player's client and an observer each play its launch sound once a shot, and its explosion cuts it as it does offline.
// [rc4l] Before, at the level every server runs by default, the server left the sound to the client and the client left it to the server, so nobody heard it.
//
// usage:  node scenarios/netlaunchsound.mjs [--config lan,ping100,shooter,level2,level2ping100,level2shooter]
import { UdmfMap, wad, doomMapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addPlayerStarts, onSnapshots, result, who } from "../src/netacs.mjs";
import { DEATH_SOUNDS, SHOTS, pollShots } from "./netdeathsound.mjs";

// [rc4l] Player 1 faces the west wall from across the room, some 30 tics of a rocket's flight.
export const START = { x: 640, y: 256, angle: 180 };
export const KINDS = { launch: ["weapons/rocklf"], death: DEATH_SOUNDS };
// [rc4l] Polls of each client's channels after a shot, enough to see the rocket land.
export const POLLS = 14;

export function buildRoomMap() {
  const m = new UdmfMap();
  m.room(0, 0, 704, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: START.x, y: START.y, angle: START.angle, type: 1 });
  addPlayerStarts(m, [[600, 100], [600, 400]]);
  return m;
}

export const buildRoomWad = () => wad(doomMapLumps("MAP01", buildRoomMap()));

// [MGOOOOOO] The same room with a rocket that makes its launch sound on its shooter, as Heretic's powered elven wand and Hexen's wand do: at snapshot level 3 the server told nobody of it.
export const buildShooterPk3 = () => pk3([{ name: "maps/MAP01.wad", data: buildRoomWad() }, { name: "decorate.txt", data: "ACTOR ZxShooterRocket : Rocket replaces Rocket { +SPAWNSOUNDSOURCE }\n" }]);

// [rc4l] Each client's faults over its shots' polls: a launch unheard, heard twice at once, or still heard once the rocket has exploded.
// [MGOOOOOO] The explosion leaves a sound made on the shooter alone.
export function judgeLaunches(members, heard, onShooter = false) {
  const faults = [];
  members.forEach((m, i) => {
    const polls = heard[i].flat(), launched = heard[i].filter((shot) => shot.some((p) => p.launch > 0)).length;
    if (launched < heard[i].length) faults.push(`${who(m)} heard ${launched} of ${heard[i].length} launches`);
    if (polls.some((p) => p.launch > 1)) faults.push(`${who(m)} played the launch sound twice at once`);
    if (!polls.some((p) => p.death > 0)) faults.push(`${who(m)} never heard a rocket explode`);
    if (!onShooter && polls.some((p) => p.launch > 0 && p.death > 0)) faults.push(`${who(m)} still played the launch sound over the explosion`);
  });
  return faults;
}

export async function judgeNetplay(set, label, { config, ...deps } = {}) {
  const heard = await pollShots(set, KINDS, { polls: POLLS, ...deps }), onShooter = !!config?.onShooter;
  return result(label, judgeLaunches(set.clients, heard, onShooter), `each client played each of ${SHOTS} rockets' launch sound once${onShooter ? "" : ", until it exploded"}`);
}

const level2 = { fua_snap_nolegacy: 2 };
const shooter = { players: 1, observers: 1, onShooter: true, wad: buildShooterPk3() };
export const CONFIGS = onSnapshots([{ name: "shooter", ...shooter }, { name: "level2shooter", ...shooter, serverCvars: level2 }, { name: "lan", players: 1, observers: 1 }, { name: "ping100", players: 1, observers: 1, lag: "100,100" },
  { name: "level2", players: 1, observers: 1, serverCvars: level2 }, { name: "level2ping100", players: 1, observers: 1, lag: "100,100", serverCvars: level2 }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netlaunchsound", wad: buildRoomWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
