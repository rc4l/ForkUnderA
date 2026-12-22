// [Doruk-Aksoy] The level precache takes what the map's ACS strings name: exit 0 when by default it precaches exactly the sound a script names, and at fua_caching_acs_names 2 also the named class's sound and sprite, more than with it off.
// [Doruk-Aksoy] Scripts give, spawn and play these by name, so before this they loaded on first use, a weapon's sounds and sprites mid-fight (DnD's ACS-given minigun).
//
// usage:  node scenarios/acsprecache.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acs0, PCD } from "../src/acs.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] The script's strings: a sound, a class, a sound inside a message (not a name), and a name nothing defines.
export const STRINGS = ["zxacs/ping", "ZXAcsOnly", "zxacs/pong\nis a message", "zxacs/nothing"];
// [Doruk-Aksoy] How many more sounds and textures the names bring: the ping alone by default, and with the classes also the class's see sound and its one sprite.
export const EXPECTED = { sounds: { sounds: 1, textures: 0 }, classes: { sounds: 2, textures: 1 } };

// [Doruk-Aksoy] A short tone, so each sound is a real lump to load.
export function toneWav(rate = 11025, frames = 512) {
  const data = Buffer.alloc(frames * 2);
  for (let i = 0; i < frames; i++) data.writeInt16LE(Math.round(Math.sin((2 * Math.PI * 440 * i) / rate) * 2000), i * 2);
  const head = Buffer.alloc(44);
  head.write("RIFF", 0, "latin1");
  head.writeUInt32LE(36 + data.length, 4);
  head.write("WAVEfmt ", 8, "latin1");
  head.writeUInt32LE(16, 16);
  head.writeUInt16LE(1, 20);
  head.writeUInt16LE(1, 22);
  head.writeUInt32LE(rate, 24);
  head.writeUInt32LE(rate * 2, 28);
  head.writeUInt16LE(2, 32);
  head.writeUInt16LE(16, 34);
  head.write("data", 36, "latin1");
  head.writeUInt32LE(data.length, 40);
  return Buffer.concat([head, data]);
}

const SNDINFO = "zxacs/ping ZXPING\nzxacs/pong ZXPONG\nzxacs/see ZXSEE\n";
// [Doruk-Aksoy] Placed nowhere and named by no other class, so only the script's string reaches it.
const DECORATE = "actor ZXAcsOnly\n{\n  SeeSound \"zxacs/see\"\n  States\n  {\n  Spawn:\n    ZXAO A -1\n    Stop\n  }\n}\n";

export function buildAcsPrecacheWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  const sprite = Buffer.alloc(16 * 16 * 3, 200);
  return wad([
    { name: "SNDINFO", data: SNDINFO },
    { name: "DECORATE", data: DECORATE },
    { name: "ZXPING", data: toneWav() },
    { name: "ZXPONG", data: toneWav() },
    { name: "ZXSEE", data: toneWav() },
    { name: "S_START", data: "" },
    { name: "ZXAOA0", data: encodePNG(16, 16, sprite) },
    { name: "S_END", data: "" },
    ...mapLumps("MAP01", m, { behavior: acs0([PCD.TERMINATE], STRINGS) }),
  ]);
}

// [Doruk-Aksoy] Each level load's precache counts in the log's order: textures marked and sounds precached.
export function parsePrecacheCounts(text) {
  const textures = [...String(text).matchAll(/FUA caching: (\d+) textures \(/g)].map((m) => Number(m[1]));
  const sounds = [...String(text).matchAll(/FUA caching: (\d+) sounds precached/g)].map((m) => Number(m[1]));
  const n = Math.min(textures.length, sounds.length);
  return Array.from({ length: n }, (_, i) => ({ textures: textures[i], sounds: sounds[i] }));
}

// [Doruk-Aksoy] The verdict: names on must precache exactly the expected counts more than names off.
export function judgeAcsPrecache(label, on, off, expected) {
  if (!on || !off) return { line: `FAIL ${label}: the log holds ${on ? "one" : "no"} precache count, two level loads expected`, failed: 1 };
  const sounds = on.sounds - off.sounds, textures = on.textures - off.textures;
  const what = `${sounds} more sounds and ${textures} more textures with the ACS names (${on.sounds}/${on.textures} against ${off.sounds}/${off.textures}), ${expected.sounds} and ${expected.textures} expected`;
  return sounds === expected.sounds && textures === expected.textures ? { line: `PASS ${label}: ${what}`, failed: 0 } : { line: `FAIL ${label}: ${what}`, failed: 1 };
}

export async function judgeLaunch(c, inst, label, { side }) {
  await cap.waitTics(c, 10);
  await cap.exec(c, "fua_caching_acs_names 0");
  await cap.exec(c, "map MAP01");
  // [Doruk-Aksoy] The bridge does not answer during the load, so the log says when the second precache is done.
  const deadline = Date.now() + 60000;
  let counts = parsePrecacheCounts(readEngineLog(inst));
  while (counts.length < 2 && Date.now() < deadline) {
    await cap.sleep(250);
    counts = parsePrecacheCounts(readEngineLog(inst));
  }
  return judgeAcsPrecache(label, counts[0], counts[1], side.expected);
}

// [Doruk-Aksoy] The default level unset, so a changed default fails, and the dev level with the classes; each carries its counts, which an API run's renamed copy keeps.
export const SIDES = [
  { name: "sounds", expected: EXPECTED.sounds, launchCvars: { cl_fua_caching: 2 } },
  { name: "classes", expected: EXPECTED.classes, launchCvars: { cl_fua_caching: 2, fua_caching_acs_names: 2 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "acsprecache", wad: buildAcsPrecacheWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }),
  compareEachLaunch);
