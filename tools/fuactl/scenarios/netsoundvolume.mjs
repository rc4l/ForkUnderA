// [Doruk-Aksoy] ACS SoundVolume reaches clients (features/acs-parity), which Zandronum never sent: a server script loops a sound on an emitter, then sets its body
// [Doruk-Aksoy] channel to a quarter and every channel to a half; the player hears each, and a late joiner, sent the server's looping record, hears the last.
// [Doruk-Aksoy] `--side lan --cvar fua_debug_netdrop=232/103` leaves SVC2_FUASOUNDVOLUME unsent and fails the player's reads.
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";
import * as cap from "../src/capture.mjs";

const EMITTER_TID = 10, EMITTER_EDNUM = 20410, CHAN_BODY = 4, SOUND_VOLUME = 70;
export const STRINGS = ["fua/hum"];
export const MUTED = { snd_sfxvolume: 0 };

// [Doruk-Aksoy] Script 1 starts the loop, 2 sets the body channel to a quarter, 3 every channel (-1) to a half.
export const STEPS = [
  { script: 2, volume: 0.25 },
  { script: 3, volume: 0.5 },
];

// [Doruk-Aksoy] The volume a client holds after the wire's byte (ComputeSoundVolumeToWire), to the two places listsoundchannels prints.
export const heardVolume = (v) => (Math.trunc(v * 127) / 127).toFixed(2);

export const DECORATE = `Actor ZxHum ${EMITTER_EDNUM}\n{\n\t+NOINTERACTION\n\t+NOGRAVITY\n\tRenderStyle None\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n`;

export function buildPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 0, type: 1 });
  m.thing({ x: 128, y: 320, angle: 0, type: 2 });
  m.thing({ x: 192, y: 128, angle: 0, type: EMITTER_EDNUM, id: EMITTER_TID });
  const scripts = [
    { code: [...callFunc(ACSF.PlaySound, [EMITTER_TID, 0, CHAN_BODY, 65536, 1]), PCD.DROP, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 1 },
    { code: [...callFunc(SOUND_VOLUME, [EMITTER_TID, CHAN_BODY, 16384]), PCD.DROP, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 },
    { code: [...callFunc(SOUND_VOLUME, [EMITTER_TID, -1, 32768]), PCD.DROP, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 3 },
  ];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "sounds/fuahum.wav", data: silentWav(2) }, { name: "SNDINFO", data: Buffer.from("fua/hum fuahum\n", "latin1") },
    { name: "DECORATE", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] The volumes listsoundchannels prints for the hum, one per copy playing.
export function humVolumes(text) {
  return [...String(text).matchAll(/^fua\/hum at .*?volume (\d+\.\d+)/gm)].map((m) => m[1]);
}

// [Doruk-Aksoy] What is wrong with each machine's reads: one copy of the hum at each step's volume.
export function judgeReads(label, rows) {
  const faults = rows.flatMap(({ who, step, got }) => {
    const want = heardVolume(step.volume);
    if (got.length !== 1) return [`${who} after script ${step.script} plays ${got.length} copies of the hum, not 1`];
    return got[0] === want ? [] : [`${who} after script ${step.script} hears the hum at ${got[0]}, not ${want}`];
  });
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the player hears each SoundVolume and a late joiner the last`, failed: faults.length ? 1 : 0 };
}

const listed = async (c) => humVolumes(await cap.exec(c, "listsoundchannels", { quietMs: 400 }));

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const [player] = set.clients;
  // [Doruk-Aksoy] A second first, so a snapshot client believes in the emitter and the loop arrives attached.
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 1");
  await cap.waitTics(sc, 35);
  const rows = [];
  for (const step of STEPS) {
    await cap.exec(sc, `puke ${step.script}`);
    await cap.waitTics(sc, 20);
    rows.push({ who: "the player", step, got: await listed(player.c) });
  }
  const late = await addClient(set, { role: "latejoin", cvars: config.clientCvars });
  await cap.waitTics(late.c, 35);
  rows.push({ who: "the late joiner", step: STEPS.at(-1), got: await listed(late.c) });
  return judgeReads(label, rows);
}

// [Kaori-Chani] snap3 runs level 3, where the late joiner's full update replays the loop before
// the emitter's mirror enters.
export const CONFIGS = [
  { name: "lan", players: 1, clientCvars: MUTED },
  { name: "snap", players: 1, clientCvars: MUTED, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, clientCvars: MUTED,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsoundvolume", wad: buildPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
