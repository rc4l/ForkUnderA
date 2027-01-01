// [MGOOOOOO] What map things do on a client, which acts them out by itself: a jump pad made of a sector action, felt as the player steps on it, a loop stopped just after it started, a loop started partway in, the song of the sector a
// player starts in and of one they walk into, a marker on the automap, a spark a script sets off, a zone's reverb, and a sound sequence a script switches on and off again.
//
// usage:  node scenarios/netlevel3things.mjs [port] [--config snap3|level2|legacy]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, callFunc, PCD, SCRIPT, ACSF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { decodePNG, solidPNG } from "../src/pngcore.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { who, repliesEachTic, changeMap } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav, parseHeard } from "./netmusic.mjs";
import { listen, heard } from "./netsoundonce.mjs";

const THRUST_THING_Z = 128, THING_ACTIVATE = 130, THING_DEACTIVATE = 131, SECACT_ENTER = 9998, SPARK = 9026, MAP_MARKER_ED = 14361, MUSIC_CHANGER = 14101, SOUND_SEQUENCE = 14066, SOUND_ENVIRONMENT = 9048, CAVE = 8, ENV = 20, SPARK_TID = 41, HUM_TID = 42, RATE = 11025;
const RUN = { sounds: 1, spark: 2, hum: 3, hush: 4 };
// [MGOOOOOO] The pad lifts 20 units a tic, far more than a view bobs, and begins 192 units from the starts.
export const PAD_AT = 320, LIFT = 20;
const FLAT = { heightfloor: 0, heightceiling: 512, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const wall = () => ({ side: { texturemiddle: "STARTAN2" } }), trim = () => ({ texturetop: "STONE2", texturebottom: "STONE2" });
const DECORATE = `ACTOR ZxStopper
{
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 0
    TNT1 A 5 A_PlaySoundEx("zx/stopped", "SoundSlot5", 1)
    TNT1 A -1 A_StopSoundEx("SoundSlot5")
    Stop
  }
}
ACTOR ZxPartway
{
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 0
    TNT1 A -1 A_StartSound("zx/partway", CHAN_BODY, CHANF_LOOPING, 1.0, ATTN_NORM, 0.0, 1.0)
    Stop
  }
}
ACTOR ZxMarker : MapMarker ${MAP_MARKER_ED}
{
  States
  {
  Spawn:
    ZXMK A -1
    Stop
  }
}
`;
const SONGS = ["ZXSONG1", "ZXSONG2", "ZXSONG3"], MAPS = ["MAP01", "MAP02"];

export function buildThingsPk3() {
  const m = new UdmfMap(), room = m.room(0, 0, 1536, 1024, FLAT, wall);
  [1, 2, 3, 4].forEach((type) => m.thing({ x: 128, y: 128 * type, angle: 0, type }));
  m.block(PAD_AT, 64, PAD_AT + 1088, 576, { ...FLAT, texturefloor: "FLAT23" }, room, trim, trim);
  m.thing({ x: PAD_AT + 128, y: 320, angle: 0, type: SECACT_ENTER, special: THRUST_THING_Z, arg0: 0, arg1: LIFT * 4 });
  m.thing({ x: 256, y: 320, angle: 0, type: MAP_MARKER_ED });
  m.thing({ x: 256, y: 896, angle: 0, type: SPARK, id: SPARK_TID });
  m.thing({ x: 64, y: 64, angle: 0, type: MUSIC_CHANGER });
  m.thing({ x: PAD_AT + 128, y: 256, angle: 0, type: MUSIC_CHANGER + 1 });
  m.thing({ x: 192, y: 192, angle: 0, type: SOUND_SEQUENCE, id: HUM_TID, arg0: ENV });
  m.thing({ x: 64, y: 960, angle: 0, type: SOUND_ENVIRONMENT, arg0: CAVE });
  const spawn = (name, tid) => [...callFunc(ACSF.SpawnForced, [name, 200 * 65536, 640 * 65536, 32 * 65536, tid, 0]), PCD.DROP];
  const behavior = acsScripts([
    { number: RUN.sounds, type: SCRIPT.CLOSED, code: [...spawn(0, 50), ...spawn(1, 51), PCD.TERMINATE] },
    { number: RUN.spark, type: SCRIPT.CLOSED, code: [...callSpecial(THING_ACTIVATE, [SPARK_TID]), PCD.TERMINATE] },
    { number: RUN.hum, type: SCRIPT.CLOSED, code: [...callSpecial(THING_ACTIVATE, [HUM_TID]), PCD.TERMINATE] },
    { number: RUN.hush, type: SCRIPT.CLOSED, code: [...callSpecial(THING_DEACTIVATE, [HUM_TID]), PCD.TERMINATE] },
  ], ["ZxStopper", "ZxPartway"]);
  return pk3([{ name: "decorate.txt", data: DECORATE }, { name: "SNDINFO", data: "zx/stopped ZXSTOP\nzx/partway ZXPART\nzx/hum3 ZXHUM3\n" },
    { name: "SNDSEQ", data: `:ZxHumSeq\n  playloop zx/hum3 70\n  environment ${ENV}\nend\n` }, { name: "MUSINFO", data: MAPS.map((n) => `${n}\n1 ${SONGS[1]}\n2 ${SONGS[2]}\n`).join("") },
    { name: "mapinfo.txt", data: MAPS.map((n) => `map ${n} "Things"\n{\n\tmusic = "${SONGS[0]}"\n}\n`).join("") }, ...SONGS.map((s) => ({ name: `music/${s.toLowerCase()}.wav`, data: silentWav() })),
    { name: "sounds/ZXSTOP.wav", data: silentWav(2, RATE) }, { name: "sounds/ZXPART.wav", data: silentWav(2, RATE) }, { name: "sounds/ZXHUM3.wav", data: silentWav(2, RATE) },
    { name: "sprites/ZXMKA0.png", data: solidPNG([0, 255, 0], 32) }, ...MAPS.map((n) => ({ name: `maps/${n}.wad`, data: wad(mapLumps(n, m, { behavior })) }))]);
}

// [MGOOOOOO] How many tics after a player's own view crossed onto the pad it was thrown up, from one read a tic of { x, viewz }; null where it never crossed or never rose.
export function padDelay(reads, edge = PAD_AT, rise = LIFT * 0.6) {
  const on = reads.findIndex((r) => r.x >= edge);
  if (on < 1) return null;
  const up = reads.findIndex((r, i) => i >= on && r.z - reads[i - 1].z >= rise);
  return up < 0 ? null : reads[up].tic - reads[on].tic;
}

// [MGOOOOOO] The pixels of a picture in the marker's own green.
const greens = (file) => {
  const { w, h, channels, data } = decodePNG(file);
  let n = 0;
  for (let i = 0; i < w * h * channels; i += channels) if (data[i + 1] > 200 && data[i] < 60 && data[i + 2] < 60) n++;
  return n;
};

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [], work = tempDir("netlevel3things");
  const say = (ok, text) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${text}`);
  const songOf = async (m) => parseHeard(await cap.exec(m.c, "changemus", { quietMs: 60 }), "").split(" @")[0];
  // [MGOOOOOO] On the second map, as a player who joins a running game enters its start sector unseen in any engine.
  const missing = await changeMap(set, "MAP02");
  if (missing.length) say(false, `the next map: ${missing.join(", ")}`);
  await cap.waitTics(sc, 70);
  for (const m of set.clients) {
    const song = await songOf(m);
    say(song === SONGS[1], `the song of the sector they start in: ${who(m)} hears ${song} of ${SONGS[1]}`);
    const reverb = (await m.c.rpc("world.sectorstate", { first: 0, count: 1 })).sectors[0].reverb;
    say(reverb === CAVE << 8, `the reverb of a zone: ${who(m)} hears number ${reverb} of ${CAVE << 8}`);
  }
  for (const [puke, most, what] of [[RUN.hum, 1, "switched on"], [RUN.hush, 0, "switched off again"]]) {
    await cap.exec(sc, `puke ${puke}`, { quietMs: 20 });
    await cap.waitTics(sc, 20);
    (await listen(set, 20)).forEach((r, i) => say(heard(r, "zx/hum3").most === most, `a sound sequence ${what}: ${who(set.clients[i])} hears ${heard(r, "zx/hum3").most} at once`));
  }
  for (const m of set.clients) {
    await cap.exec(m.c, "togglemap", { quietMs: 40 });
    await cap.waitTics(m.c, 20);
    const file = `${work}/marker-${set.clients.indexOf(m)}.png`;
    await captureVulkan(m.c, file);
    const n = greens(file);
    await cap.exec(m.c, "togglemap", { quietMs: 40 });
    say(n > 20, `a marker on the automap: ${n} of its pixels drawn for ${who(m)}`);
  }
  const before = await Promise.all(set.clients.map(async (m) => (await m.c.rpc("world.particles", {})).particles.length));
  const watch = Promise.all(set.clients.map((m) => repliesEachTic(m.c, 40, [["world.particles", {}]])));
  await cap.exec(sc, `puke ${RUN.spark}`, { quietMs: 20 });
  (await watch).forEach((reads, i) => {
    const most = Math.max(...reads.map((r) => r.replies[0].particles.length)) - before[i];
    say(most >= 16, `a spark set off by a script: ${most} particles for ${who(set.clients[i])}`);
  });
  await cap.exec(sc, `puke ${RUN.sounds}`, { quietMs: 20 });
  await cap.waitTics(sc, 70);
  const reads = await listen(set, 35);
  reads.forEach((r, i) => {
    const [stopped, partway] = ["zx/stopped", "zx/partway"].map((n) => heard(r, n).most);
    say(stopped === 0, `a loop stopped 5 tics after it began: ${stopped} still playing for ${who(set.clients[i])}`);
    say(partway === 1, `a loop started a second in: ${partway} playing for ${who(set.clients[i])}`);
  });
  for (const m of set.clients) {
    const steps = repliesEachTic(m.c, 90, [["player.camera", {}]]);
    await cap.waitTics(m.c, 5);
    await cap.exec(m.c, "+forward", { quietMs: 0 });
    // [MGOOOOOO] The throw carries them on, so they let go once in the air, not to land beyond the pad.
    await cap.waitTics(m.c, 25);
    await cap.exec(m.c, "-forward", { quietMs: 0 });
    const seen = (await steps).map(({ tic, replies: [r] }) => ({ tic, x: r.x, z: r.z }));
    const late = padDelay(seen);
    const song = await songOf(m);
    say(song === SONGS[2], `the song of a sector they walk into: ${who(m)} hears ${song} of ${SONGS[2]}`);
    say(late !== null && late <= 2, `a jump pad made of a sector action throws ${who(m)} up ${late === null ? "never" : `${late} tics after they step on it`}`);
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

// [MGOOOOOO] The second player has a round trip of 200 ms, so what waits for the server's word shows in tics.
const seats = { players: 2, observers: 0, lag: "0,200", clientCvars: { snd_musicvolume: 0.001, snd_sfxvolume: 0, am_overlay: 0 } };
export const CONFIGS = [
  { name: "snap3", ...seats, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "level2", ...seats, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...seats, serverCvars: { ...LEGACY_SERVER_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netlevel3things", wad: buildThingsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
