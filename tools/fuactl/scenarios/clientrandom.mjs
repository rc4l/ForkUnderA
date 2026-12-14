// [Doruk-Aksoy] The engine's effect streams kept off the game's (uzdoom@3ea5be1ea7): exit 0 when no stream sim.rngdump lists moves while the game is held
// and frames go on drawing a quake's shake and a flat whose frames last a random time, both of which drew from the game's own streams before.
//
// usage:  node scenarios/clientrandom.mjs
import { crc32 } from "node:zlib";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { actorDef } from "../src/decoratechecks.mjs";

export const QUAKER_NUM = 20400;
// [Doruk-Aksoy] A quake long and wide enough to shake the player's view for the whole check.
export const DECORATE = actorDef("ZxQuaker", ["+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 1", "TNT1 A 1 A_Quake(4, 10000, 0, 4096)", "TNT1 A -1", "Stop"], QUAKER_NUM);
// [Doruk-Aksoy] The floor's two frames each last 2 to 6 tics, so every switch draws a random length.
export const ANIMDEFS = "flat FLOOR4_8\n\tpic FLOOR4_8 rand 2 6\n\tpic FLOOR5_1 rand 2 6\n";

export function buildClientRandomWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 256, angle: 90, type: 1 });
  m.thing({ x: 512, y: 640, angle: 270, type: QUAKER_NUM });
  return wad([{ name: "DECORATE", data: DECORATE }, { name: "ANIMDEFS", data: ANIMDEFS }, ...mapLumps("MAP01", m)]);
}

// [Doruk-Aksoy] The names a moved stream is told by, the ones UZDoom made client streams and the two the traces still leave out.
export const STREAM_NAMES = ["TorchFlicker", "AnimatePics", "RandSound", "SndSeq", "SoundPitch", "Quake", "Flicker", "LightFlash", "StrobeFlash",
  "FireFlicker", "AnimSwitch", "Decal", "DecalChoice", "RailTrail", "RandomSpeech", "ClientsideStateTics", "SpawnClientsideActor", "ProjDecal", "MugShot"];
const NAME_OF = new Map(STREAM_NAMES.map((n) => [crc32(n), n]));

// [Doruk-Aksoy] What is wrong with two dumps of one held tic: a level time that moved means the hold failed, and a stream that moved means a frame drew from the game's list.
export function judgeHeldStreams(first, last) {
  if (first.leveltime !== last.leveltime) return [`the level time moved while held (${first.leveltime} to ${last.leveltime}), so the check proves nothing`];
  const key = (r, i) => (r.c ? `c${r.c}` : `n${i}`);
  const before = new Map(first.rngs.map((r, i) => [key(r, i), r]));
  const moved = last.rngs.filter((r, i) => { const b = before.get(key(r, i)); return b && (b.i !== r.i || b.u !== r.u); })
    .map((r) => NAME_OF.get(r.c >>> 0) || (r.c ? `crc ${r.c >>> 0}` : "a nameless stream"));
  return moved.length ? [`${moved.join(", ")} moved while the game was held, so drawing frames draws from the game's random streams`] : [];
}

const dump = async (c) => { const r = await c.rpc("sim.rngdump", {}); return r.result || r; };

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 20);
  await cap.exec(c, "fua_debug_holdtics 1");
  let first, last;
  try {
    await cap.sleep(300);
    first = await dump(c);
    await cap.sleep(1500);
    last = await dump(c);
  } finally {
    await cap.exec(c, "fua_debug_holdtics 0");
  }
  const faults = judgeHeldStreams(first, last);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: none of the game's ${last.rngs.length} random streams moved over 1.5 s of a held tic while the quake shook the view and the floor animated`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: MUTE }];

runScenarioIfMain(import.meta.url, () => ({ name: "clientrandom", wad: buildClientRandomWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
