// [Doruk-Aksoy] A teleport fog with a SeeSound of its own, at snapshot level 3: exit 0 when no client hears that SeeSound, as offline and UZDoom never play one (uzdoom@30acb7200 dropped it), where the server once sent it as a positional sound no channel cut.
//
// usage:  node scenarios/netfogsound.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, addPlayerStarts } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const SEE_SOUND = "zx/fogsee", JUMPER_TID = 50, DEST_TID = 51, JUMPER_ED = 30470;
// [Doruk-Aksoy] A fog of TeleportFog's own kind with a SeeSound, and an actor that arrives in it and leaves it behind.
export const DECORATE = `actor FuaSeeFog : TeleportFog { SeeSound "${SEE_SOUND}" }
actor FuaJumper ${JUMPER_ED}
{
  Radius 16
  Height 56
  TeleFogSourceType "FuaSeeFog"
  TeleFogDestType "FuaSeeFog"
  States
  {
  Spawn:
    PLAY A -1
    Stop
  }
}
`;
// [Doruk-Aksoy] Three seconds long, so a SeeSound that did start is still on its channel when the client is read.
export const SNDINFO = `${SEE_SOUND} zxfogsee\n`;

// [Doruk-Aksoy] Puked on the server: script 1 teleports the jumper to its destination, with fog.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.TeleportOther, [JUMPER_TID, DEST_TID, 1]), PCD.TERMINATE] },
];

export function buildFogMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[64, 64], [64, 448], [160, 448]]);
  m.thing({ x: 480, y: 128, angle: 90, type: JUMPER_ED, id: JUMPER_TID });
  m.thing({ x: 480, y: 384, angle: 90, type: THING.TeleportDest, id: DEST_TID });
  return m;
}

export function buildFogPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildFogMap(), { behavior: acsScripts(SCRIPTS, []) })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "sndinfo.txt", data: SNDINFO },
    { name: "sounds/zxfogsee.wav", data: silentWav(3) },
  ]);
}

// [Doruk-Aksoy] How many of a machine's channels play a sound, by its listsoundchannels.
export const playing = (text, sound) => [...String(text).matchAll(new RegExp(`^${sound.replace("/", "\\/")} at \\(`, "gm"))].length;

// [Doruk-Aksoy] A client's faults once the jumper has teleported: TeleportFog's misc/teleport playing, so the teleport happened, and the fog's SeeSound not.
export function fogFaults(seeSound, teleport) {
  const faults = teleport > 0 ? [] : ["no misc/teleport plays, so the jumper never teleported"];
  if (seeSound > 0) faults.push(`${SEE_SOUND} plays on ${seeSound} channel(s), which offline and UZDoom never start`);
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, 10);
  const faults = [], heard = [];
  for (const m of set.clients) {
    const text = await cap.exec(m.c, "listsoundchannels", { quietMs: 300 });
    const teleport = playing(text, "misc/teleport");
    heard.push(`${who(m)} ${teleport}`);
    faults.push(...fogFaults(playing(text, SEE_SOUND), teleport).map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, `no client hears ${SEE_SOUND}, and misc/teleport plays (${heard.join(", ")})`);
}

// [Doruk-Aksoy] Level 3, where the SeeSound reached clients as a positional sound.
export const CONFIGS = [
  { name: "snap3", players: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netfogsound", wad: buildFogPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
