// [Doruk-Aksoy] A missile that dies in the tic it spawns, a rocket fired point-blank into a wall: exit 0 when the player's client and an observer each play its death
// [Doruk-Aksoy] sound once a shot. Before, a snapshot server sent the sound as an event and the client's explosion played it as well, twice as loud.
//
// usage:  node scenarios/netdeathsound.mjs
import { UdmfMap, wad, doomMapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addPlayerStarts, onSnapshots, result, who } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Player 1 faces the west wall from 24 units, nearer than a rocket's spawn advance.
export const START = { x: 24, y: 256, angle: 180 };
export const SHOTS = 3;
// [Doruk-Aksoy] Every name a channel lists DSBAREXP under, as the Arch-vile's blast shares the rocket's lump.
export const DEATH_SOUNDS = ["weapons/rocklx", "vile/stop"];
// [Doruk-Aksoy] Polls of each client's channels after a shot, while one death sound still plays.
export const POLLS = 6;

export function buildWallMap() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: START.x, y: START.y, angle: START.angle, type: 1 });
  addPlayerStarts(m, [[400, 100], [400, 400]]);
  return m;
}

export const buildWallWad = () => wad(doomMapLumps("MAP01", buildWallMap()));

// [Doruk-Aksoy] How many channels listsoundchannels shows playing the death sound.
export function deathSoundsPlaying(text, names = DEATH_SOUNDS) {
  return String(text).split(/\r?\n/).filter((l) => names.some((n) => l.startsWith(`${n} at (`))).length;
}

// [Doruk-Aksoy] Each client's faults from its most death sounds at once and the shots it heard any of.
export function judgeHeard(members, most, heard, shots = SHOTS) {
  const faults = [];
  members.forEach((m, i) => {
    if (most[i] > 1) faults.push(`${who(m)} played the death sound ${most[i]} times at once`);
    if (heard[i] < shots) faults.push(`${who(m)} heard ${heard[i]} of ${shots} explosions`);
  });
  return faults;
}

// [rc4l] What each client plays through each of `shots` rockets: polls[client][shot] is one { kind: channels playing it } a poll, `kinds` naming each kind's sounds.
export async function pollShots(set, kinds, { exec = cap.exec, waitTics = cap.waitTics, shots = SHOTS, polls = POLLS } = {}) {
  const player = set.clients.find((m) => m.role === "player");
  for (const cmd of ["god", "give RocketLauncher", "give ammo", "use RocketLauncher"]) await exec(player.c, cmd);
  await waitTics(player.c, 50);
  const heard = set.clients.map(() => []);
  for (let shot = 0; shot < shots; shot++) {
    heard.forEach((h) => h.push([]));
    await exec(player.c, "+attack");
    await waitTics(player.c, 2);
    await exec(player.c, "-attack");
    for (let p = 0; p < polls; p++) {
      for (let i = 0; i < set.clients.length; i++) {
        const text = await exec(set.clients[i].c, "listsoundchannels", { quietMs: 60 });
        heard[i][shot].push(Object.fromEntries(Object.entries(kinds).map(([kind, names]) => [kind, deathSoundsPlaying(text, names)])));
      }
      await waitTics(player.c, 1);
    }
    await waitTics(player.c, 50);
  }
  return heard;
}

export async function judgeNetplay(set, label, deps = {}) {
  const polls = await pollShots(set, { death: DEATH_SOUNDS }, deps);
  const most = polls.map((shots) => Math.max(...shots.flat().map((p) => p.death)));
  const heard = polls.map((shots) => shots.filter((s) => s.some((p) => p.death > 0)).length);
  return result(label, judgeHeard(set.clients, most, heard), `each client played each of ${SHOTS} point-blank rockets' death sound once`);
}

// [rc4l] Level 2 is what a server runs by default, and where the client's own copy explodes: --config level2.
export const CONFIGS = onSnapshots([{ name: "lan", players: 1, observers: 1 }, { name: "ping100", players: 1, observers: 1, lag: "100,100" },
  { name: "level2", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 2 } }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netdeathsound", wad: buildWallWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
