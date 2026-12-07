// [Doruk-Aksoy] A walking player whose class runs See once into Spawn's final frame, as ZDoom Wars' classes do, PlayRunning entering See again on the server each pass: exit 0 when every client draws the player cycling its run frames while it walks, as the server does, on the legacy netcode and on snapshot levels 2 and 3.
//
// usage:  node scenarios/netrunanim.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
export const CLASS = "ZxRunOnce";

// [Doruk-Aksoy] Spawn's rest as ZDoom Wars writes it, looping back on itself, or ending in Stop, which leaves the rest no successor.
export const RESTS = { loop: "    PLAY A 0\n    PLAY A -1\n    Goto Spawn", stop: "    PLAY A -1\n    Stop" };

// [Doruk-Aksoy] See does not loop: it ends in Spawn's final frame, and only the player's movement code enters it again.
export const decorate = (rest = "loop") => `actor ${CLASS} : DoomPlayer
{
  Player.DisplayName "${CLASS}"
  States
  {
  Spawn:
${RESTS[rest]}
  See:
    PLAY A 6
    PLAY B 6
    PLAY C 6
    PLAY D 6
    Goto Spawn
  }
}
`;
export const KEYCONF = `clearplayerclasses\naddplayerclass ${CLASS}\n`;

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 2048, ROOM, () => ({ side: WALL }));
  for (const [type, x] of [[1, 1024], [2, 1280], [3, 1536]]) m.thing({ x, y: 1024, angle: 90, type });
  return m;
}

export function buildRunAnimPk3(rest = "loop") {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
    { name: "decorate.txt", data: decorate(rest) },
    { name: "keyconf.txt", data: KEYCONF },
    { name: "mapinfo.txt", data: `map MAP01 "Run room"\n{\n}\n` },
  ]);
}

// [Doruk-Aksoy] Samples an instance draws over a walk, each at a tic of its own.
export const SAMPLES = 40;
// [Doruk-Aksoy] The share of samples a cycling A-B-C-D run may spend on A, with room for a sample landing twice in one frame.
export const MAX_A_SHARE = 0.6;

// [Doruk-Aksoy] The row an instance draws for a player: its mirror where it holds one, else its own copy.
export function drawnRow(actors, player) {
  const rows = (actors || []).filter((a) => a.player === player);
  return rows.find((a) => a.mirror) || rows[0] || null;
}

// [Doruk-Aksoy] What is wrong with the frames an instance drew the walking player in, one sample per tic.
export function judgeFrames(frames) {
  if (frames.length < SAMPLES / 2) return [`drew the player in only ${frames.length} samples`];
  const seen = new Set(frames);
  const aShare = frames.filter((f) => f === "A").length / frames.length;
  const faults = [];
  if (seen.size < 3) faults.push(`drew only frame${seen.size === 1 ? "" : "s"} ${[...seen].join("")} while it walked`);
  if (aShare > MAX_A_SHARE) faults.push(`held frame A in ${Math.round(aShare * 100)}% of samples`);
  return faults;
}

// [Doruk-Aksoy] The walking player's frames an instance draws, one sample per tic it reaches.
export async function sampleFrames(c, player) {
  const frames = [];
  let lastTic = -1;
  for (let k = 0; k < SAMPLES * 4 && frames.length < SAMPLES; k++) {
    const res = await c.rpc("world.actors", { players: true, mirrors: true });
    if (res && res.tic !== lastTic) {
      lastTic = res.tic;
      const row = drawnRow(res.actors, player);
      if (row) frames.push(row.sprite.slice(4, 5));
    }
    await cap.waitTics(c, 2);
  }
  return frames;
}

export async function judgeNetplay(set, label) {
  const lines = [];
  let failed = 0;
  const walker = set.clients.find((c) => c.role === "player");
  await cap.exec(walker.c, "+forward");
  await cap.exec(walker.c, "+left");
  await cap.waitTics(set.server.c, 35);
  // [Doruk-Aksoy] The server first, which cycles the run itself, then every client.
  for (const inst of [{ c: set.server.c, role: "server", player: -1 }, ...set.clients]) {
    const faults = judgeFrames(await sampleFrames(inst.c, walker.player));
    const name = `${label} ${inst.role}${inst.player >= 0 ? ` player ${inst.player}` : ""}`;
    lines.push(faults.length ? `FAIL ${name}: ${faults.join("; ")}` : `PASS ${name}: draws player ${walker.player}'s run cycling`);
    if (faults.length) failed++;
  }
  await cap.exec(walker.c, "-forward");
  await cap.exec(walker.c, "-left");
  return { lines, failed };
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: { fua_snap: 0 } },
  ...onSnapshots([{ name: "snap2", players: 1, observers: 1 }, { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } }]),
  // [Doruk-Aksoy] The rest ending in Stop, where the server sat in the rest itself before PlayRunning entered See again.
  ...onSnapshots([{ name: "snap2stop", players: 1, observers: 1, wad: buildRunAnimPk3("stop") },
    { name: "snap3stop", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 }, wad: buildRunAnimPk3("stop") }]),
];

runScenarioIfMain(import.meta.url, () => ({ name: "netrunanim", wad: buildRunAnimPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
