// [MGOOOOOO] A player's death cry that a mod ties to a sound of its own ($playeralias) plays at the $volume the mod gave that sound, one turned down and one $fua_allow_amplify lets past 1, and a gibbed player's at full volume as on 3.2.1, whose rule is for A_PlayerScream alone: alone, and in a netgame to the player and to another.
//
// usage:  node scenarios/playerdeathvolume.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareOfflineAndOnline } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { ensureCheat, CHEATS } from "../src/play.mjs";
import { who, result, addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";

// [MGOOOOOO] Each cry: whose, its name, how hard the blow is, the lump it plays, the volume its mod set and the one it is heard at.
export const CRIES = [
  { gender: "male", name: "*death", blow: 110, sound: "zx/quiet", lump: "zxquiet", volume: 0.3, heard: 0.3 },
  { gender: "female", name: "*death", blow: 110, sound: "zx/loud", lump: "zxloud", volume: 1.5, heard: 1.5 },
  { gender: "male", name: "*gibbed", blow: 1000, sound: "zx/gib", lump: "zxgib", volume: 0.4, heard: 1 },
];
const KILL = 10;
const SNDINFO = `$fua_allow_amplify 1\n${CRIES.map(({ gender, name, sound, lump, volume }) => `${sound} ${lump}\n$limit ${sound} 0\n$volume ${sound} ${volume}\n$playeralias player ${gender} ${name} ${sound}\n`).join("")}`;

export function buildDeathPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 320]]);
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) }, { number: 2, type: SCRIPT.RESPAWN, code: nameByNumber(PLAYER_TID) },
    ...CRIES.map(({ blow }, i) => ({ number: KILL + i, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Damage, [PLAYER_TID, blow, 0]), PCD.TERMINATE] }))];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts) })) }, { name: "sndinfo.txt", data: SNDINFO },
    ...CRIES.map(({ lump }) => ({ name: `sounds/${lump}.wav`, data: silentWav(3) }))]);
}

// [MGOOOOOO] The volumes listsoundchannels gives a sound, one for each copy playing.
export const volumesOf = (text, sound) => [...String(text).matchAll(/^(\S+) at \(.*?, volume (\d+\.\d+)/gm)].filter(([, name]) => name === sound).map(([, , volume]) => Number(volume));

// [MGOOOOOO] The player dies each death, killed from `sc`, and each machine that hears is asked how loud the cry is.
async function deaths(sc, player, hearers) {
  const faults = [];
  for (const [i, { gender, name: cry, sound, heard }] of CRIES.entries()) {
    await cap.exec(player, `gender ${gender}`, { quietMs: 60 });
    await cap.waitTics(sc, 35);
    await cap.exec(sc, `puke ${KILL + i}`, { quietMs: 60 });
    await cap.waitTics(sc, 30);
    for (const [name, c] of hearers) {
      const got = volumesOf(await cap.exec(c, "listsoundchannels", { quietMs: 200 }), sound);
      if (got.length !== 1 || got[0] !== heard) faults.push(`${name} hears a ${gender} player's ${cry} at volume ${got.join(" and ") || "none"}, not ${heard}`);
    }
    await cap.waitTics(sc, 35);
    await cap.exec(player, "+use", { quietMs: 60 });
    await cap.waitTics(sc, 15);
    await cap.exec(player, "-use", { quietMs: 60 });
    await cap.waitTics(sc, 20);
  }
  return faults;
}

const PASSED = `a player's cries play at ${CRIES.map((c) => `${c.heard} (${c.name})`).join(", ")}`;
export async function judgeLaunch(c, inst, label) {
  // [MGOOOOOO] A launch alone comes with god mode on.
  await ensureCheat(c, CHEATS.find((ch) => ch.command === "god"), cap, false);
  return result(label, await deaths(c, c, [["the player", c]]), PASSED);
}
export const judgeNetplay = async (set, label) => result(label, await deaths(set.server.c, set.clients.find((m) => m.role === "player").c, set.clients.map((m) => [who(m), m.c])), PASSED);

const seats = { players: 1, observers: 1 };
export const CONFIGS = [
  { name: "level2", ...seats, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...seats, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...seats, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "playerdeathvolume", wad: buildDeathPk3(), maps: ["MAP01"], sides: [{ name: "alone" }], configs: CONFIGS, judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
