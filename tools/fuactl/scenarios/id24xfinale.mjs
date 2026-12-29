// [Doruk-Aksoy] ID24 finale lumps (UMAPINFO endfinale, features/id24-finale), ours only since UZDoom has none: exit 0 when a cast call walks each member on
// with its greeting, loops its alive frames, dies on a key with its death sounds and starts over after the last; when a bunny scroller hands on to
// its overlay pictures and, with donextmap, to the next map; when an art screen follows the exit text and goes on to the next map; when the secret
// exit or CHANGELEVEL_NOFINALE skips the finale; and when an unreadable lump says why and falls back to the end picture. On a server and its clients a donextmap finale
// plays nowhere and the game goes on to the next map. The build before knows no endfinale.
//
// usage:  node scenarios/id24xfinale.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acsScripts, PCD, SCRIPT, callSpecial } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import { addPlayerStarts, result, who } from "../src/netacs.mjs";
import { dmxSound } from "./mbfdehsounds.mjs";
import { judgeMusic } from "./id24interlevel.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });

// [Doruk-Aksoy] Sound 1000 lies past DEHSUPP's table, so only the patch's [SOUNDS] line makes it, as Legacy of Rust's 705 and up are.
export const PLACEHOLDER = "~dsdhacked/#999";
export const DEHACKED = ["Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "", "[SOUNDS]", "1000 = ZXSND", ""].join("\n");

const frame = (lump, duration, sound = 0, flipped = false) => ({ lump, duration, sound, flipped });

// [Doruk-Aksoy] A zombieman named by the pk3's LANGUAGE string, greeting with sound 1000, and a member whose name no string has, shown as given.
export const LANGUAGE = '[enu default]\nZX_CC_TROOPER = "ZX TROOPER";\n';
export const CAST = {
  type: "finale", version: "1.0.0", metadata: {},
  data: {
    type: 2, music: "D_READ_M", background: "BOSSBACK", donextmap: false, bunny: null,
    castrollcall: {
      castanims: [
        { name: "ZX_CC_TROOPER", alertsound: 1000, aliveframes: [frame("POSSA1", 0.2), frame("POSSB1", 0.2, 0, true)], deathframes: [frame("POSSH0", 0.1, 1), frame("POSSL0", 0.3)] },
        { name: "ZX_NOSUCHNAME", alertsound: 0, aliveframes: [frame("SPOSA1", 0.2)], deathframes: [frame("SPOSH0", 0.1), frame("SPOSL0", 0.3)] },
      ],
    },
  },
};

// [Doruk-Aksoy] TITLEPIC scrolls off onto INTERPIC, then STTNUM0 to STTNUM2 play over it with the pistol, and the next map follows a key.
export const BUNNY = {
  type: "finale", version: "1.0.0", metadata: {},
  data: { type: 1, music: "D_EVIL", background: "INTERPIC", donextmap: true, castrollcall: null,
    bunny: { stitchimage: "TITLEPIC", overlay: "STTNUM%d", overlaycount: 3, overlaysound: 1, overlayx: 108, overlayy: 68 } },
};

export const ART = { type: "finale", version: "1.0.0", metadata: {}, data: { type: 0, music: "D_DM2INT", background: "CREDIT", donextmap: true, bunny: null, castrollcall: null } };

// [Doruk-Aksoy] An art screen with a bunny scroller, which the spec calls an error.
export const BAD = { type: "finale", version: "1.0.0", metadata: {}, data: { type: 0, music: "D_DM2INT", background: "CREDIT", bunny: { stitchimage: "TITLEPIC" } } };

export const UMAPINFO = `map MAP01 { levelname = "Cast" nointermission = true endfinale = "ZXCAST" }
map MAP02 { levelname = "Bunny" nointermission = true next = "MAP05" endfinale = "ZXBUNNY" }
map MAP03 { levelname = "Art" nointermission = true next = "MAP05" intertext = "ZX TEXT" endfinale = "ZXART" }
map MAP04 { levelname = "Broken" nointermission = true endpic = "CREDIT" endfinale = "ZXBAD" }
map MAP05 { levelname = "After" }
map MAP06 { levelname = "Secret" }
map MAP07 { levelname = "Secret Exit" nointermission = true next = "MAP05" nextsecret = "MAP06" endfinale = "ZXART" }
map MAP08 { levelname = "Script Exit" nointermission = true next = "MAP05" endfinale = "ZXART" }
`;

export const MAPS = ["MAP01", "MAP02", "MAP03", "MAP04", "MAP05", "MAP06", "MAP07", "MAP08"];
const NOFINALE = 0x40000000;	// CHANGELEVEL_NOFINALE

// [Doruk-Aksoy] Each map a room whose closed script 2 takes its normal exit, 3 its secret one, and 4 goes to MAP05 by ChangeLevel with the flags given.
export function buildFinalePk3() {
  const files = MAPS.map((name) => {
    const m = new UdmfMap();
    m.room(0, 0, 512, 512, ROOM, WALL);
    m.thing({ x: 256, y: 64, angle: 90, type: 1 });
    addPlayerStarts(m, [[128, 64], [384, 64], [256, 192]]);
    const scripts = [
      { code: [...callSpecial(SPECIAL.Exit_Normal, [0]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 },
      { code: [...callSpecial(SPECIAL.Exit_Secret, [0]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 3 },
      { code: [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, -1, PCD.CHANGELEVEL, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 4, args: 1 },
    ];
    return { name: `maps/${name}.wad`, data: wad(mapLumps(name, m, { behavior: acsScripts(scripts, ["MAP05"]) })) };
  });
  const json = (o) => JSON.stringify(o, null, 2);
  return pk3([
    ...files,
    { name: "umapinfo.txt", data: UMAPINFO },
    { name: "dehacked.txt", data: DEHACKED },
    { name: "language.txt", data: LANGUAGE },
    { name: "sounds/dszxsnd.lmp", data: dmxSound() },
    { name: "zxcast.json", data: json(CAST) },
    { name: "zxbunny.json", data: json(BUNNY) },
    { name: "zxart.json", data: json(ART) },
    { name: "zxbad.json", data: json(BAD) },
  ]);
}

// [Doruk-Aksoy] fua_finale's report: the game state and map, the screen and its background, a cast member or overlay, and the last sound.
export function parseFinale(text) {
  const t = String(text);
  const g = /finale gamestate (\d+) map (\S+)/.exec(t);
  const s = /finale screen (\S+) tic (-?\d+) background "([^"]*)"/.exec(t);
  const c = /finale cast "([^"]*)" "([^"]*)" (alive|dying|done) frame "([^"]*)" found (\d) flipped (\d)/.exec(t);
  const o = /finale overlay "([^"]*)" found (\d)/.exec(t);
  const n = /finale sounds (\d+) last (-?\d+) "([^"]*)"/.exec(t);
  return {
    gamestate: g ? Number(g[1]) : null, map: g ? g[2] : null, none: /finale none/.test(t),
    screen: s ? s[1] : null, background: s ? s[3] : null,
    cast: c ? { name: c[1], shown: c[2], state: c[3], lump: c[4], found: c[5] === "1", flipped: c[6] === "1" } : null,
    overlay: o ? { name: o[1], found: o[2] === "1" } : null,
    sounds: n ? { count: Number(n[1]), last: Number(n[2]), name: n[3] } : null,
  };
}

// [Doruk-Aksoy] What is wrong with a read of a cast member against what it should be: its screen and background, name, state and a frame of its own.
export function judgeMember(r, want) {
  if (r.screen !== "IntermissionScreenXCast" || !r.cast) return [`${want.what}: the screen is ${r.screen ?? (r.none ? "no finale" : "unknown")}, not the cast call`];
  const faults = [];
  if (r.background !== "BOSSBACK") faults.push(`${want.what}: the background is "${r.background}", not BOSSBACK`);
  if (r.cast.name !== want.name) faults.push(`${want.what}: the member is ${r.cast.name}, not ${want.name}`);
  if (r.cast.shown !== want.shown) faults.push(`${want.what}: ${want.name}'s name reads "${r.cast.shown}", not "${want.shown}"`);
  if (r.cast.state !== want.state) faults.push(`${want.what}: ${want.name} is ${r.cast.state}, not ${want.state}`);
  if (!want.frames.includes(r.cast.lump)) faults.push(`${want.what}: ${want.name} shows ${r.cast.lump}, not one of ${want.frames.join(", ")}`);
  else if (!r.cast.found) faults.push(`${want.what}: ${r.cast.lump} is no sprite`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with the last sound a read reports.
export function judgeSound(r, number, name, what) {
  if (!r.sounds) return [`${what}: fua_finale reported no sounds`];
  return r.sounds.last === number && r.sounds.name === name ? [] : [`${what}: the last sound was ${r.sounds.last} "${r.sounds.name}", not ${number} "${name}"`];
}

// [Doruk-Aksoy] What is wrong with a read taken once a finale should have handed on to a map.
export function judgeInMap(r, map, what) {
  if (r.map === map && r.none && r.gamestate === 0) return [];
  return [`${what}: the game is on ${r.map} in state ${r.gamestate} ${r.none ? "with no finale" : `showing ${r.screen}`}, not playing ${map}`];
}

export const finaleReport = async (c) => parseFinale(await cap.exec(c, "fua_finale", { quietMs: 250 }));
const music = (c) => cap.exec(c, "fua_music", { quietMs: 250 });

// [Doruk-Aksoy] A key pressed and let go, as a player's press reaches the finale.
export async function press(c) {
  await c.rpc("input.event", { evtype: 1, data1: 57 });
  await c.rpc("input.event", { evtype: 2, data1: 57 });
  await cap.waitTics(c, 3);
}

// [Doruk-Aksoy] Reads every 2 tics until done(read) holds or tics have passed, returning the last read.
export async function readUntil(c, done, tics) {
  let r = await finaleReport(c);
  for (let waited = 0; !done(r) && waited < tics; waited += 2) {
    await cap.waitTics(c, 2);
    r = await finaleReport(c);
  }
  return r;
}

async function judgeCast(c) {
  await cap.exec(c, "puke 2");
  await cap.waitTics(c, 10);
  const zombie = { name: "ZX_CC_TROOPER", shown: "ZX TROOPER", state: "alive", frames: ["POSSA1", "POSSB1"] };
  const first = await finaleReport(c);
  const faults = judgeMember(first, { ...zombie, what: "the first member" });
  faults.push(...judgeSound(first, 1000, PLACEHOLDER, "the first member's greeting"));
  faults.push(...judgeMusic(await music(c), "D_READ_M"));
  // [Doruk-Aksoy] Each alive frame lasts 7 tics, so 30 tics show both, the second mirrored.
  const seen = new Map();
  for (let i = 0; i < 15; i++) {
    const r = await finaleReport(c);
    if (r.cast) seen.set(r.cast.lump, r.cast.flipped);
    await cap.waitTics(c, 2);
  }
  if (!(seen.has("POSSA1") && seen.has("POSSB1"))) faults.push(`the zombieman's alive frames showed ${[...seen.keys()].join(",")}, not both POSSA1 and POSSB1`);
  else if (seen.get("POSSA1") || !seen.get("POSSB1")) faults.push("the zombieman's POSSB1 is not the one mirrored");
  await press(c);
  const dying = await finaleReport(c);
  faults.push(...judgeMember(dying, { ...zombie, state: "dying", frames: ["POSSH0", "POSSL0"], what: "after a key" }));
  faults.push(...judgeSound(dying, 1, "weapons/pistol", "the zombieman's death"));
  const second = await readUntil(c, (r) => r.cast?.name === "ZX_NOSUCHNAME", 40);
  faults.push(...judgeMember(second, { name: "ZX_NOSUCHNAME", shown: "", state: "alive", frames: ["SPOSA1"], what: "once the zombieman has died" }));
  await press(c);
  const again = await readUntil(c, (r) => r.cast?.name === "ZX_CC_TROOPER", 40);
  faults.push(...judgeMember(again, { ...zombie, what: "after the last member's death" }));
  return faults;
}

async function judgeBunny(c) {
  await cap.exec(c, "puke 2");
  await cap.waitTics(c, 10);
  const scroll = await finaleReport(c);
  const faults = [];
  if (scroll.screen !== "IntermissionScreenScroller" || scroll.background !== "TITLEPIC")
    faults.push(`the bunny opens on ${scroll.screen ?? "no screen"} with "${scroll.background}", not the scroller on TITLEPIC`);
  faults.push(...judgeMusic(await music(c), "D_EVIL"));
  await press(c);
  const first = await finaleReport(c);
  if (first.overlay?.name !== "STTNUM0" || !first.overlay.found || first.background !== "INTERPIC")
    faults.push(`after the scroll the bunny shows ${first.overlay ? `"${first.overlay.name}"` : "no overlay"} on "${first.background}", not STTNUM0 on INTERPIC`);
  const last = await readUntil(c, (r) => r.overlay?.name === "STTNUM2", 80);
  if (last.overlay?.name !== "STTNUM2") faults.push(`the overlays stopped at ${last.overlay ? `"${last.overlay.name}"` : "no overlay"}, not STTNUM2`);
  faults.push(...judgeSound(last, 1, "weapons/pistol", "the overlays"));
  await cap.waitTics(c, 20);
  const held = await finaleReport(c);
  if (held.overlay?.name !== "STTNUM2") faults.push("the last overlay did not wait for a key before the next map");
  await press(c);
  faults.push(...judgeInMap(await readUntil(c, (r) => r.map === "MAP05", 60), "MAP05", "after the bunny"));
  return faults;
}

async function judgeArt(c) {
  await cap.exec(c, "puke 2");
  await cap.waitTics(c, 10);
  const faults = [];
  const text = await finaleReport(c);
  if (text.screen !== "IntermissionScreenText") faults.push(`the exit opens on ${text.screen ?? "no screen"}, not the exit text`);
  let art = text;
  for (let i = 0; i < 6 && art.screen !== "IntermissionScreen"; i++) {
    await press(c);
    await cap.waitTics(c, 5);
    art = await finaleReport(c);
  }
  if (art.screen !== "IntermissionScreen" || art.background !== "CREDIT") faults.push(`after the text the finale shows ${art.screen ?? "no screen"} with "${art.background}", not the art screen on CREDIT`);
  faults.push(...judgeMusic(await music(c), "D_DM2INT"));
  await press(c);
  faults.push(...judgeInMap(await readUntil(c, (r) => r.map === "MAP05", 60), "MAP05", "after the art screen"));
  return faults;
}

async function judgeSecret(c) {
  await cap.exec(c, "puke 3");
  return judgeInMap(await readUntil(c, (r) => r.map === "MAP06", 60), "MAP06", "after the secret exit");
}

// [Doruk-Aksoy] ChangeLevel plays the finale before MAP05, and with CHANGELEVEL_NOFINALE goes straight there; one shown would wait for a key.
async function judgeNoFinale(c) {
  await cap.exec(c, "puke 4 0");
  const art = await readUntil(c, (r) => r.screen !== null, 60);
  const faults = art.screen === "IntermissionScreen" && art.background === "CREDIT" ? [] : [`ChangeLevel without the flag shows ${art.screen ?? "no screen"}, not the art screen on CREDIT`];
  await cap.exec(c, "map MAP08", cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  await cap.exec(c, `puke 4 ${NOFINALE}`);
  return [...faults, ...judgeInMap(await readUntil(c, (r) => r.map === "MAP05", 60), "MAP05", "after ChangeLevel with CHANGELEVEL_NOFINALE")];
}

// [Doruk-Aksoy] What is wrong after leaving MAP04, whose finale is refused: anything but its end picture, or no reason given.
export function judgeBroken(r, log) {
  const faults = r.screen === "IntermissionScreen" && r.background === "CREDIT" ? [] : [`MAP04's exit shows ${r.screen ?? "no screen"} with "${r.background}", not its end picture CREDIT`];
  if (!/UMAPINFO MAP04 endfinale: ZXBAD: .*bunny/.test(String(log))) faults.push("nothing says why ZXBAD was refused");
  return faults;
}

async function judgeRefused(c, inst) {
  await cap.exec(c, "puke 2");
  return judgeBroken(await readUntil(c, (r) => r.screen === "IntermissionScreen", 40), readEngineLog(inst));
}

const OFFLINE = {
  MAP01: [judgeCast, "the cast call walks each member on with its greeting, loops its alive frames, dies on a key with its sounds and starts over"],
  MAP02: [judgeBunny, "the bunny scrolls, plays its overlays with their sound and goes on to MAP05 on a key"],
  MAP03: [judgeArt, "the art screen follows the exit text with its music and goes on to MAP05"],
  MAP04: [judgeRefused, "an unreadable finale says why and falls back to the end picture"],
  MAP07: [judgeSecret, "the secret exit skips the finale"],
  MAP08: [judgeNoFinale, "ChangeLevel plays the finale, and with CHANGELEVEL_NOFINALE goes straight on to MAP05"],
};

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const [judge, what] = OFFLINE[label.split(" ")[0]];
  return result(label, await judge(c, inst), what);
}

// [Doruk-Aksoy] In a netgame a donextmap finale plays nowhere: the server leaves MAP02 for MAP05 and every client follows without one.
export async function judgeNetplay(set, label) {
  await cap.exec(set.server.c, "puke 2");
  const faults = judgeInMap(await readUntil(set.server.c, (r) => r.map === "MAP05", 140), "MAP05", "the server");
  for (const m of set.clients) faults.push(...judgeInMap(await readUntil(m.c, (r) => r.map === "MAP05", 140), "MAP05", who(m)));
  return result(label, faults, "the server and every client go on from MAP02 to MAP05 with no finale");
}

export const SIDES = [{ name: "vk", launchCvars: MUTE }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1, maps: ["MAP02"] }];

runScenarioIfMain(import.meta.url, () => ({ name: "id24xfinale", wad: buildFinalePk3(), maps: Object.keys(OFFLINE), sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
