// [Doruk-Aksoy] DSDHacked sounds the UZDoom way: exit 0 when a DeHackEd thing's sound number past the table, named before the patch's [SOUNDS]
// block, reaches a placeholder sound that block then gives its lump, and a [SOUNDS] line for a vanilla number swaps that sound's own lump,
// read by ACS and the sound list offline and on a server and its clients; MAP02 names a SNDINFO of its own, which must not wipe them.
// The thing's frame runs MBF21's A_WeaponSound every second, which every instance that plays sounds must hear (it clones A_PlaySound's parameters).
//
// usage:  node scenarios/mbfdehsounds.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, checksScript, counterValue, judgeChecksCounter, ACSF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const COUNTER_CVAR = "zx_dehsounds";
// [Doruk-Aksoy] Sound 1000 lies past DEHSUPP's 699, whose last 200 are DEHEXTRA's, so only a placeholder can hold it.
export const PLACEHOLDER = "~dsdhacked/#999";
export const STRINGS = [COUNTER_CVAR, PLACEHOLDER];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const THING_TID = 40, APROP_SEESOUND = 5;

export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  "Thing 156", "ID # = 20395", "Bits = SOLID", "Alert sound = 1000", "Initial frame = 1140", "",
  "Frame 1140", "Duration = 1", "Next frame = 1141", "",
  "Frame 1141", "Duration = 35", "Next frame = 1141", "Args1 = 1", "",
  "[CODEPTR]", "FRAME 1141 = WeaponSound", "",
  "[SOUNDS]", "1000 = ZXSND", "1 = ZXPIS", "",
].join("\n");

// [Doruk-Aksoy] A short silent DMX sound (format 3, 11025 Hz), so the lumps are real sounds.
export function dmxSound(samples = 40) {
  const b = Buffer.alloc(8 + samples, 128);
  b.writeUInt16LE(3, 0);
  b.writeUInt16LE(11025, 2);
  b.writeUInt32LE(samples, 4);
  return b;
}

export const READ = { seesound: ([tid, name]) => callFunc(ACSF.CheckActorProperty, [tid, APROP_SEESOUND, S[name]]) };
export const CHECKS = [["a thing's sound 1000, named before [SOUNDS], is the placeholder", "seesound", [THING_TID, PLACEHOLDER], 1]];
// [Doruk-Aksoy] The sound list's lines for the two records [SOUNDS] gave lumps.
export const LISTED = [`${PLACEHOLDER} (DSZXSND)`, "weapons/pistol (DSZXPIS)"];

export function buildDehSoundsMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  m.thing({ x: 512, y: 640, angle: 0, type: 20395, id: THING_TID });
  return m;
}

// [Doruk-Aksoy] MAP02 names a SNDINFO of its own, whose reparse on entry would lose the patch's sounds (uzdoom@2fe0a7c60 locks it out).
export const MAPS = ["MAP01", "MAP02"];
export const MAPINFO = 'map MAP01 "MAP01"\n{\n}\n\nmap MAP02 "MAP02"\n{\n  soundinfo = "zxlocal.txt"\n}\n';
export const LOCAL_SNDINFO = "zx/localsound dspistol\n";

export function buildDehSoundsPk3() {
  return pk3([
    ...MAPS.map((name) => ({ name: `maps/${name}.wad`,
      data: wad(mapLumps(name, buildDehSoundsMap(), { behavior: acsScripts([{ code: checksScript(CHECKS, READ), open: false, number: 1 }], STRINGS) })) })),
    { name: "dehacked.txt", data: DEHACKED },
    { name: "mapinfo.txt", data: MAPINFO },
    { name: "zxlocal.txt", data: LOCAL_SNDINFO },
    { name: "sounds/dszxsnd.lmp", data: dmxSound() },
    // [Doruk-Aksoy] Four seconds, so the pistol A_WeaponSound restarts each second is always playing.
    { name: "sounds/dszxpis.lmp", data: dmxSound(4 * 11025) },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
  ]);
}

// [Doruk-Aksoy] Which of the expected sound list lines an instance's soundlist lacks.
export function missingListed(text) {
  return LISTED.filter((line) => !text.includes(line)).map((line) => `its sound list lacks "${line}"`);
}

// [Doruk-Aksoy] What is wrong with an instance's listsoundchannels: the pistol A_WeaponSound plays missing, or null.
export function weaponSoundFault(text) {
  return /^weapons\/pistol at /m.test(String(text)) ? null : "A_WeaponSound's pistol is not playing";
}

async function heard(c, exec) {
  const fault = weaponSoundFault(await exec(c, "listsoundchannels"));
  return fault ? [fault] : [];
}

async function judgeOne(c, deps) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  await waitTics(c, 5);
  await exec(c, "puke 1");
  await waitTics(c, 3);
  return [...judgeChecksCounter(CHECKS, counterValue(await exec(c, COUNTER_CVAR), COUNTER_CVAR)), ...missingListed(await exec(c, "soundlist"))];
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  const faults = [...await judgeOne(c, deps), ...await heard(c, exec)];
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the placeholder sound took its lump and the thing named it, the pistol's sound took its new lump, and A_WeaponSound plays it`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const { exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  const faults = (await judgeOne(set.server.c, deps)).map((f) => `the server: ${f}`);
  for (const m of set.clients) {
    faults.push(...missingListed(await exec(m.c, "soundlist")).map((f) => `${who(m)}: ${f}`));
    faults.push(...(await heard(m.c, exec)).map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, "the server's thing named the placeholder, every instance's sound list holds both lumps, and every client hears A_WeaponSound");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfdehsounds", wad: buildDehSoundsPk3(), maps: MAPS, sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
