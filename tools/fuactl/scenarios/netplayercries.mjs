// [MGOOOOOO] Every sound a player's own body makes is heard once by the player and once by another client: hurt, killed, gibbed, frozen, falling, landing, jumping, trying a wall, taunting, diving, running out of air, and those of a class that plays its own in its first states; and one who watches that player from their eyes hears a dive, a rise and a gasp once too; exit 0 when both hear each.
//
// usage:  node scenarios/netplayercries.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";
import { heard, listen } from "./netsoundonce.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";

const RATE = 11025, SECONDS = 0.9, HEIGHT = 1600, ICE = 24, AIR = 6, AIRLESS = AIR * 35 + 25;
// [MGOOOOOO] The voices of the classes, one of a class's own and the ice's, each a silent file of its own, as the engine takes sounds of one file for one sound.
const VOICES = ["pain100", "pain75", "pain50", "pain25", "death", "xdeath", "gibbed", "grunt", "land", "jump", "usefail", "taunt", "falling", "dive", "surface", "gasp"];
const NAMES = [...VOICES.map((v) => `zx/${v}`), "zx/own", "misc/freeze"];
const SNDINFO = [`$rolloff * ${2 * HEIGHT} ${6 * HEIGHT}`, ...NAMES.flatMap((n, k) => [`${n} zxs${k}`, `$limit ${n} 0`]),
  ...["male", "female", "other"].flatMap((g) => VOICES.map((v) => `$playeralias player ${g} *${v} zx/${v}`))].join("\n");
// [MGOOOOOO] Drowning hurts nobody, as its pain would cut the gasp whenever the two met.
const DECORATE = ['ACTOR ZxMarine : DoomPlayer { DamageFactor "Drowning", 0 Player.DisplayName "Marine" }', 'ACTOR ZxOwner : DoomPlayer { Player.DisplayName "Owner" States {',
  "Pain: PLAY G 4 A_Pain | PLAY G 4 | Goto Spawn", 'Death: PLAY H 10 A_PlayerScream | PLAY I 10 A_PlaySound("zx/own", CHAN_BODY) | PLAY J 10 A_NoBlocking | PLAY N -1 | Stop', "} }"].join("\n").replaceAll(" | ", "\n").replaceAll(": PLAY", ":\nPLAY");

// [MGOOOOOO] Where the second player goes for each thing it does: the open floor, before the north wall they face, high up, into the pool, and on either side of its south edge.
const SPOTS = { floor: [512, 384, 0], wall: [512, 990, 0], high: [512, 384, HEIGHT - 128], pool: [832, 832, 0], shore: [832, 676, 0], shallows: [832, 732, 0] };
const POOL = [704, 704, 960, 960], POOL_TAG = 9, GO = 10, HURT = 20;
const HURTS = { scratch: [30, 0], kill: [110, 0], gib: [400, 0], freeze: [110, ICE] };
const goTo = (spot) => `puke ${GO + Object.keys(SPOTS).indexOf(spot)}`, hurt = (how) => `puke ${HURT + Object.keys(HURTS).indexOf(how)}`;

// [MGOOOOOO] The watched player's cries go first, on foot, so the watching client's own copy of them steps over the water's edge as well.
const WATCHED = [
  { what: "walks under water", at: "shore", way: "forward", hears: "dive" },
  { what: "walks out again", at: "shallows", way: "back", hears: "surface" },
  { what: "walks out, out of air", at: "shallows", way: "back", under: AIRLESS, hears: "gasp" }];
// [MGOOOOOO] One thing after the other: where the player stands for it and for how many tics, what makes it happen on the server or by the player's own console, and what both must hear of it.
const LIVES = [
  { life: "a marine", steps: [
    { what: "taunts", at: "floor", own: ["taunt"], hears: ["taunt"] },
    { what: "jumps", at: "floor", own: ["+jump", "-jump"], hears: ["jump"] },
    { what: "tries a wall", at: "wall", own: ["+use", "-use"], hears: ["usefail"] },
    { what: "falls far", at: "floor", server: goTo("high"), tics: 130, hears: ["falling", "grunt", "land"] },
    { what: "goes under water", at: "floor", server: goTo("pool"), hears: ["dive"] },
    { what: "comes up again", at: "pool", server: goTo("floor"), hears: ["surface"] },
    { what: "comes up out of air", at: "pool", under: AIRLESS, server: goTo("floor"), hears: ["gasp"] },
    { what: "is hurt", at: "floor", server: hurt("scratch"), hears: ["pain75"] },
    { what: "is killed", at: "floor", server: hurt("kill"), hears: ["death"] }] },
  { life: "a gibbed marine", steps: [{ what: "is gibbed", at: "floor", server: hurt("gib"), hears: ["gibbed"] }] },
  { life: "a frozen marine", steps: [{ what: "is frozen", at: "floor", server: hurt("freeze"), hears: ["misc/freeze"] }], next: "Owner" },
  { life: "a class with its own", steps: [
    { what: "is hurt", at: "floor", server: hurt("scratch"), hears: ["pain75"] },
    { what: "is killed", at: "floor", server: hurt("kill"), hears: ["death", "zx/own"] }] },
];

export function buildCriesPk3() {
  const m = new UdmfMap(), look = { heightfloor: 0, heightceiling: HEIGHT, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, wall = { side: { texturemiddle: "STARTAN2" } };
  const room = m.room(0, 0, 1024, 1024, look, () => wall);
  m.block(...POOL, { ...look, id: POOL_TAG }, room);
  m.room(2000, 2000, 2064, 2064, { ...look, heightceiling: 128 }, (edge) => (edge === "south" ? { ...wall, line: { special: SPECIAL.Sector_Set3DFloor, arg0: POOL_TAG, arg1: 2, arg2: 0, arg3: 255 } } : wall));
  m.thing({ x: 128, y: 128, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 256], [128, 384]]);
  const num = (v) => [PCD.PUSHNUMBER, v], second = PLAYER_TID + 1;
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) }, { number: 2, type: SCRIPT.RESPAWN, code: nameByNumber(PLAYER_TID) },
    ...Object.values(SPOTS).map((at, k) => ({ number: GO + k, type: SCRIPT.CLOSED, code: [...num(second), ...at.flatMap((v) => num(v * 65536)), ...num(0), PCD.SETACTORPOSITION, PCD.DROP, PCD.TERMINATE] })),
    ...Object.values(HURTS).map(([by, how], k) => ({ number: HURT + k, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Damage, [second, by, how]), PCD.TERMINATE] }))];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts) })) }, { name: "decorate.txt", data: DECORATE }, { name: "sndinfo.txt", data: SNDINFO },
    { name: "mapinfo.txt", data: `gameinfo\n{\n  playerclasses = "ZxMarine", "ZxOwner"\n}\nmap MAP01 "Cries"\n{\n  airsupply = ${AIR}\n}\n` }, ...NAMES.map((_, k) => ({ name: `sounds/zxs${k}.wav`, data: silentWav(SECONDS, RATE) }))]);
}

// [MGOOOOOO] How often a sound began in a client's many listsoundchannels: anew at an earlier sample, or by the other side's word (CHAN_TOLD); sample 0 is no place, as an ended one lists it too.
export function startsIn(text, name, told = 0x200000) {
  let was = null, starts = 0;
  for (const read of String(text).split(/^\d+ sounds playing/m)) {
    const m = [...read.matchAll(/^(\S+) at \(.*, flags 0x([0-9a-f]+),.*sample (\d+)\s*$/gm)].find((c) => c[1] === name);
    if (!m) { was = null; continue; }
    const now = { told: (parseInt(m[2], 16) & told) !== 0, at: Number(m[3]) };
    if (!was || now.told !== was.told || (now.at > 0 && now.at < was.at)) starts++;
    was = { told: now.told, at: now.at || (was?.told === now.told ? was.at : 0) };
  }
  return starts;
}

// [MGOOOOOO] The two starts of one cry are a tic apart, so the watcher's channels are read every frame.
async function judgeWatched(sc, eye, player, label) {
  const lines = [], spy = async () => { await cap.exec(eye, "spynext"); await cap.waitTics(sc, 20); };
  await spy();
  for (const { what, at, way, under = 45, hears } of WATCHED) {
    await cap.exec(sc, goTo(at));
    await cap.waitTics(sc, under);
    const listed = cap.listen(eye);
    await cap.send(player, `+${way};wait 14;-${way}`);
    for (const end = Date.now() + 1400; Date.now() < end;) { await cap.send(eye, "listsoundchannels"); await cap.sleep(5); }
    await cap.sleep(120);
    listed.off();
    const starts = startsIn(listed.text(), `zx/${hears}`);
    lines.push(`${starts === 1 ? "PASS" : "FAIL"} ${label} a player ${what}, by the one who watches them: ${hears} starts ${starts === 1 ? "once" : `${starts} times, not once`}`);
  }
  await spy();
  return lines;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, second = set.clients.find((c) => c.player === 1), lines = [];
  const full = (name) => (name.includes("/") ? name : `zx/${name}`);
  await cap.waitTics(sc, 70);
  // [MGOOOOOO] The old netcode sends no cries and leaves them to that copy, which it can set down past the edge.
  if (!label.endsWith("legacy")) lines.push(...await judgeWatched(sc, set.clients.find((c) => c !== second).c, second.c, label));
  for (const { life, steps, next } of LIVES) {
    for (const { what, at, under = 45, own = [], server, tics = 45, hears } of steps) {
      await cap.exec(sc, goTo(at));
      await cap.waitTics(sc, under);
      const listening = listen(set, tics + 10);
      await cap.sleep(120);
      if (server) await cap.send(sc, server);
      for (const text of own) { await cap.send(second.c, text); await cap.sleep(150); }
      const reads = await listening;
      set.clients.forEach((seen, i) => {
        const count = (name) => heard(reads[i], full(name), RATE).starts, wrong = hears.filter((name) => count(name) !== 1);
        const others = NAMES.filter((n) => !hears.map(full).includes(n) && count(n) > 0);
        lines.push(`${wrong.length ? "FAIL" : "PASS"} ${label} ${life} ${what}, ${seen === second ? "by themself" : "by another player"}: ${hears.map((n) => `${n} ${count(n)}`).join(", ")}${others.length ? ` (also ${others.map((n) => `${n} ${count(n)}`).join(", ")})` : ""}`);
      });
    }
    if (next) await cap.exec(second.c, `playerclass ${next}`);
    await cap.waitTics(sc, 40);
    await cap.exec(second.c, "+use");
    await cap.waitTics(sc, 15);
    await cap.exec(second.c, "-use");
    await cap.waitTics(sc, 40);
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const link = { players: 1, observers: 1, lag: "50,50", clientCvars: { playerclass: "Marine" } };
export const CONFIGS = [
  { name: "level2", ...link, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...link, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...link, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netplayercries", wad: buildCriesPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
