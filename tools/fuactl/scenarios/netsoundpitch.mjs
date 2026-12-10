// [Kaori-Chani] A sound's pitch reaches every client: A_PlaySound's one-shot and loop and
// A_StartSound, each with a pitch, play on each client at the pitch the server sent.
//
// usage:  node scenarios/netsoundpitch.mjs
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const EMITTER_TID = 31, SOUND_SECONDS = 2, REPEAT_TICS = 35;
export const MUTED = { snd_sfxvolume: 0 };
// [Kaori-Chani] Each emitter's sound, lump, rate and call; the rates keep every pitch apart and
// off 128, and each sound has its own lump, as sounds sharing one link to the first loaded and a
// later play is listed under that one's name.
export const EMITTERS = [
  { cls: "ZxPitchShot", ed: 20491, spot: [256, 256], sound: "fua/pitchshot", lump: "fpshot",
    rate: 0.75,
    call: (r) => `A_PlaySound("fua/pitchshot", CHAN_BODY, 1.0, false, ATTN_NORM, false, ${r})` },
  { cls: "ZxPitchLoop", ed: 20492, spot: [256, 320], sound: "fua/pitchloop", lump: "fploop",
    rate: 1.25, loop: true,
    call: (r) => `A_PlaySound("fua/pitchloop", CHAN_BODY, 1.0, true, ATTN_NORM, false, ${r})` },
  { cls: "ZxPitchStart", ed: 20493, spot: [320, 256], sound: "fua/pitchstart", lump: "fpstart",
    rate: 0.625,
    call: (r) => `A_StartSound("fua/pitchstart", CHAN_BODY, 0, 1.0, ATTN_NORM, ${r})` },
];

// [Kaori-Chani] The pitch the server sends for a rate, as ComputeChannelPitch makes it.
export const wirePitch = (rate) => Math.min(Math.max(Math.trunc(rate * 128), 1), 32767);

// [Kaori-Chani] A one-shot repeats while its sound still plays, so a listing always finds it; a
// loop starts once.
const emitterDef = (e) => `
Actor ${e.cls} : SwitchableDecoration ${e.ed}
{
  +NOINTERACTION
  RenderStyle None
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  Active:
${e.loop ? `    TNT1 A 0 ${e.call(e.rate)}\n    TNT1 A -1\n    Stop`
    : `    TNT1 A ${REPEAT_TICS} ${e.call(e.rate)}\n    Loop`}
  }
}
`;
export const DECORATE = EMITTERS.map(emitterDef).join("");

// [Kaori-Chani] Doom's last $pitchshiftrange carries into a later SNDINFO, so this one clears it
// and no client draws a random pitch of its own.
export const SNDINFO = ["$pitchshiftrange 0", ...EMITTERS.map((e) => `${e.sound} ${e.lump}`), ""]
  .join("\n");

// [Kaori-Chani] Puked on the server once every client is in: the three emitters start together.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [EMITTER_TID]), PCD.TERMINATE] },
];

// [Kaori-Chani] One room, the emitters at its middle and every start well inside earshot.
export function buildPitchMap() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[128, 384], [384, 128]]);
  for (const e of EMITTERS)
    m.thing({ x: e.spot[0], y: e.spot[1], angle: 0, type: e.ed, id: EMITTER_TID });
  return m;
}

export function buildPitchPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildPitchMap(), { behavior })) },
    ...EMITTERS.map((e) => ({ name: `sounds/${e.lump}.wav`, data: silentWav(SOUND_SECONDS) })),
    { name: "SNDINFO", data: Buffer.from(SNDINFO, "latin1") },
    { name: "DECORATE", data: Buffer.from(DECORATE, "latin1") },
  ]);
}

// [Kaori-Chani] The pitches listsoundchannels prints for each emitter's sound, one per copy.
export function soundPitches(text) {
  const got = new Map(EMITTERS.map((e) => [e.sound, []]));
  for (const m of String(text).matchAll(/^(fua\/pitch\w+) at .*?, pitch (-?\d+),/gm))
    got.get(m[1])?.push(Number(m[2]));
  return got;
}

// [Kaori-Chani] A client's faults: an emitter's sound it plays no copy of, or a copy at any pitch
// but the one the server sent.
export function pitchFaults(name, got) {
  return EMITTERS.flatMap((e) => {
    const want = wirePitch(e.rate), heard = got.get(e.sound) || [];
    if (!heard.length) return [`${name} plays no ${e.sound}`];
    const off = heard.filter((p) => p !== want);
    return off.length ? [`${name} plays ${e.sound} at pitch ${off.join(", ")}, not the server's `
      + `${want}`] : [];
  });
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  // [Kaori-Chani] A second first, so a snapshot client believes in the emitters and has answered
  // the sound table.
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, 20);
  const faults = [];
  for (const m of set.clients) {
    const listed = await cap.exec(m.c, "listsoundchannels", { quietMs: 400 });
    faults.push(...pitchFaults(who(m), soundPitches(listed)));
  }
  return result(label, faults, "each client plays every emitter's sound at the pitch the server "
    + `sent (${EMITTERS.map((e) => `${e.sound} ${wirePitch(e.rate)}`).join(", ")})`);
}

// [Kaori-Chani] Legacy, whose SoundActor carries the pitch, and level 3, where a matched client
// gets each sound by index.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, clientCvars: MUTED,
    serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, clientCvars: MUTED,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsoundpitch", wad: buildPitchPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
