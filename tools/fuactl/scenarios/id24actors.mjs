// [Doruk-Aksoy] UZDoom's ID24 actors in DECORATE (uzdoom@54a100d975, uzdoom@987a07bcdf, uzdoom@fc7e4c768e): exit 0 when every ID24 editor number in a
// Doom-format map spawns its class, lights.pk3 names no missing actor, the Incinerator's flames fly, and the Calamity Blade fires 3 blades from a tap and 15
// from a full charge, offline and on a server whose player and observer see them; offline, give all gives one of each re-skinned weapon and a bar like
// Legacy of Rust's shows the Incinerator's fuel icon. The build before has no ID24 classes.
//
// usage:  node scenarios/id24actors.mjs
import fs from "node:fs";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, doomMapLumps, pk3, doomPicture } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { solidPNG } from "../src/pngcore.mjs";
import { addPlayerStarts, actorRows, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { parseSbarDef } from "./id24sbardef.mjs";

const DOOMITEMS = fileURLToPath(new URL("../../../src/zandronum/wadsrc/static/mapinfo/doomitems.txt", import.meta.url));
const ID24_ACTORS = fileURLToPath(new URL("../../../src/zandronum/wadsrc/static/actors/doom/id24/", import.meta.url));

// [Doruk-Aksoy] Every ID24 editor number DoomEdNums gives a class, read from the stock list so a new one is covered as it lands.
export function id24EdNums(text = fs.readFileSync(DOOMITEMS, "utf8")) {
  return [...String(text).matchAll(/^\s*(-?\d+)\s*=\s*(ID24\w+)/gm)].map((m) => ({ ednum: Number(m[1]), cls: m[2] }));
}

// [Doruk-Aksoy] Each sprite frame (XXXXA) the DECORATE's states name, since an actor whose sprite has no frames is removed at spawn and id24res.wad is id's to ship.
export function id24SpriteFrames(texts = fs.readdirSync(ID24_ACTORS).map((f) => fs.readFileSync(ID24_ACTORS + f, "utf8"))) {
  const frames = new Set();
  for (const text of texts) {
    for (const m of String(text).matchAll(/^\s*(?:[\w.]+:\s*)?"?([A-Z0-9_]{4})"?\s+"?([A-Z\[\]\\]+)"?\s+-?\d/gim)) {
      const sprite = m[1].toUpperCase();
      if (sprite !== "TNT1") for (const f of m[2].toUpperCase()) frames.add(sprite + f);
    }
  }
  return [...frames].sort();
}

export const PLAYER = { x: 128, y: 512 };
// [Doruk-Aksoy] The things stand in a room of their own, out of every player's sight and hearing, 128 units apart.
export const PEN = { x0: 2048, y0: 0, columns: 9, spacing: 128 };
export const GIVES = ["ID24Incinerator", "ID24CalamityBlade", "ID24Fuel"];
export const GIVE_SCRIPT = 2;
export const LIBRARY = "zxid24";
// [Doruk-Aksoy] Blades a tap fires (Hold0) and a full charge (Hold4).
export const BLADES = { tap: 3, charged: 15 };
// [Doruk-Aksoy] Legacy of Rust's re-skins: each stock item's thing number, editor number, the ID24 message its patch gives it and the class that replaces it.
export const RESKINS = [
  { thing: 77, ednum: 2004, message: "ID24_GOTINCINERATOR", cls: "ID24Incinerator", stock: "PlasmaRifle", weapon: true },
  { thing: 73, ednum: 2006, message: "ID24_GOTCALAMITYBLADE", cls: "ID24CalamityBlade", stock: "BFG9000", weapon: true },
  { thing: 68, ednum: 2047, message: "ID24_GOTFUELCAN", cls: "ID24Fuel", stock: "Cell" },
  { thing: 69, ednum: 17, message: "ID24_GOTFUELTANK", cls: "ID24FuelTank", stock: "CellPack" },
];
export function reskinDehacked(reskins = RESKINS) {
  return ["Patch File for DeHackEd v3.0", "Doom version = 2021", "Patch format = 6", "",
    ...reskins.flatMap((r) => [`Thing ${r.thing} (${r.stock})`, `Pickup message = ${r.message}`, ""])].join("\n");
}
// [Doruk-Aksoy] Every thing the map places: the ID24 editor numbers, then the re-skinned stock ones, each named by the class it must spawn.
export function mapThings(things = id24EdNums(), reskins = RESKINS) {
  return [...things, ...reskins.map((r) => ({ ednum: r.ednum, cls: r.cls }))];
}

// [Doruk-Aksoy] A bar like Legacy of Rust's, whose fuel icon shows while the selected weapon is on DeHackEd ammo 2, the cells its patch re-skins.
export const RESKIN_AMMO = 2;
export const LOR_BAR = {
  type: "statusbar", version: "1.0.0", metadata: null,
  data: {
    numberfonts: [{ name: "BigRed", type: 0, stem: "STT" }],
    statusbars: [{ height: 32, fullscreenrender: false, fillflat: null, children: [
      { graphic: { x: 0, y: 0, alignment: 0, patch: "ZXFUEL", tranmap: null, translation: null, conditions: [{ condition: 5, param: RESKIN_AMMO }], children: null } },
    ] }],
  },
};

export function buildId24Map(things = mapThings()) {
  const m = new UdmfMap();
  const props = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  m.room(0, 0, 1536, 1024, props, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const rows = Math.ceil(things.length / PEN.columns);
  m.room(PEN.x0, PEN.y0, PEN.x0 + PEN.spacing * (PEN.columns + 1), PEN.y0 + PEN.spacing * (rows + 1), props, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: PLAYER.x, y: PLAYER.y, angle: 0, type: 1 });
  addPlayerStarts(m, [[PLAYER.x, PLAYER.y + 128], [PLAYER.x, PLAYER.y - 128]]);
  // [Doruk-Aksoy] Stored as Doom's unsigned shorts, which the engine reads back signed.
  things.forEach((t, i) => m.thing({ x: PEN.x0 + PEN.spacing * (1 + (i % PEN.columns)), y: PEN.y0 + PEN.spacing * (1 + Math.floor(i / PEN.columns)), angle: 0, type: t.ednum & 0xffff }));
  return m;
}

// [Doruk-Aksoy] A library whose NET script 2 gives the weapons and fuel, since a client's give cheat hands it nothing, and a plain sprite for each frame.
export function buildId24Pk3(frames = id24SpriteFrames()) {
  const give = GIVES.flatMap((cls, i) => [PCD.PUSHNUMBER, i, PCD.PUSHNUMBER, cls === "ID24Fuel" ? 150 : 1, PCD.GIVEINVENTORY]);
  const sprite = solidPNG([200, 40, 200], 16);
  return pk3([
    ...frames.map((f) => ({ name: `sprites/${f}0.png`, data: sprite })),
    { name: "maps/MAP01.wad", data: wad(doomMapLumps("MAP01", buildId24Map())) },
    { name: `acs/${LIBRARY}.o`, data: acsScripts([{ code: [...give, PCD.TERMINATE], number: GIVE_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.NET }], GIVES) },
    { name: "loadacs.txt", data: `${LIBRARY}\n` },
    { name: "dehacked.txt", data: reskinDehacked() },
    { name: "sbardef.json", data: JSON.stringify(LOR_BAR) },
    { name: "graphics/zxfuel.lmp", data: doomPicture(4, 4, 176) },
  ]);
}

// [Doruk-Aksoy] Each ID24 class the rows lack, or hold some other number of than want gives for each thing of it (null: at least one).
export function missingClasses(rows, things, want = 1) {
  const count = (cls) => rows.filter((r) => r.c === cls).length;
  const wanted = (cls) => want * things.filter((t) => t.cls === cls).length;
  return things.filter((t) => (want === null ? count(t.cls) < 1 : count(t.cls) !== wanted(t.cls))).map((t) => `${t.cls} (${t.ednum}) ${count(t.cls)}`);
}

// [Doruk-Aksoy] Each stock item a re-skin should have given way to that the rows still hold, such as a second Incinerator from give all.
export function leftoverStock(rows, reskins = RESKINS) {
  return reskins.filter((r) => rows.some((row) => row.c === r.stock)).map((r) => `${r.stock} beside ${r.cls}`);
}

// [Doruk-Aksoy] What is wrong with the engine log: lights.pk3 unread, so nothing was checked, or a light on a class that does not exist.
export function judgeLog(log) {
  const faults = [];
  if (!/adding \S*lights\.pk3/i.test(String(log))) faults.push("lights.pk3 was not loaded, so its lights went unchecked");
  for (const m of String(log).matchAll(/dynamic lights? attached to non-existent actor (\S+)/gi)) faults.push(`lights.pk3 lights ${m[1]}, which does not exist`);
  return faults;
}

// [Doruk-Aksoy] The most of cls each member's rows held at once over `tics`, read every 2 tics.
async function mostSeen(members, ticker, cls, tics, { rows = actorRows, waitTics = cap.waitTics } = {}) {
  const most = members.map(() => 0);
  for (let t = 0; t < tics; t += 2) {
    for (let i = 0; i < members.length; i++) most[i] = Math.max(most[i], (await rows(members[i].c, members[i].extra)).filter((r) => r.c === cls).length);
    await waitTics(ticker, 2);
  }
  return most;
}

// [Doruk-Aksoy] The player's steps (on `by`, the console that holds the pawn) and what each member saw of them; members[0] is the one that judges exact counts.
async function fireWeapons(by, members, ticker, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics } = deps;
  const faults = [];
  const say = (m, text) => faults.push(`${m.name}: ${text}`);
  await exec(by, `puke ${GIVE_SCRIPT}`);
  await waitTics(ticker, 10);
  await exec(by, "use ID24Incinerator");
  await waitTics(ticker, 40);
  await exec(by, "+attack");
  const flames = await mostSeen(members, ticker, "ID24IncineratorFlame", 20, deps);
  await exec(by, "-attack");
  flames.forEach((n, i) => { if (n < 1) say(members[i], "saw no Incinerator flame"); });
  await waitTics(ticker, 40);
  await exec(by, "use ID24CalamityBlade");
  await waitTics(ticker, 40);
  for (const [shot, hold, want] of [["tap", 3, BLADES.tap], ["charged", 90, BLADES.charged]]) {
    await exec(by, `+attack;wait ${hold};-attack`);
    const blades = await mostSeen(members, ticker, "ID24IncineratorProjectile", hold + 50, deps);
    blades.forEach((n, i) => {
      if (i === 0 ? n !== want : n < 1) say(members[i], `a ${shot} Calamity Blade shot showed ${n} blades at once, not ${i === 0 ? want : "any"}`);
    });
    await waitTics(ticker, 90);
  }
  return faults;
}

// [Doruk-Aksoy] What is wrong with the bar's report with the Incinerator up: fuel is the cells the patch re-skins, so the bar shows its icon.
export function judgeReskinReport(r) {
  if (!r.facts) return ["fua_sbardef gave no report, so the bar's ammo went unchecked"];
  const faults = [];
  if (r.facts.ammotype !== RESKIN_AMMO) faults.push(`with the Incinerator up the bar reads ammo type ${r.facts.ammotype}, not the re-skinned cells' ${RESKIN_AMMO}`);
  if (!r.draws.some(([n]) => n === "ZXFUEL")) faults.push("with the Incinerator up the bar drew no fuel icon");
  return faults;
}

async function judgeReskinBar(c, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics } = deps;
  await exec(c, "use ID24Incinerator");
  await exec(c, "screenblocks 10");
  await waitTics(c, 40);
  return judgeReskinReport(parseSbarDef(await exec(c, "fua_sbardef", { quietMs: 250 })));
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  await cap.waitTics(c, 10);
  const things = mapThings();
  const faults = missingClasses(await actorRows(c, { all: true }), things).map((s) => `the map holds ${s}`);
  faults.push(...judgeLog(readEngineLog(inst)));
  faults.push(...(await fireWeapons(c, [{ c, name: "offline" }], c, deps)));
  await (deps.exec || cap.exec)(c, "give all");
  await (deps.waitTics || cap.waitTics)(c, 5);
  // [Doruk-Aksoy] Weapons only, as give all gives every ammo type, cells too.
  faults.push(...leftoverStock(await actorRows(c, { all: true, owned: 1 }), RESKINS.filter((r) => r.weapon)).map((s) => `give all gave ${s}`));
  faults.push(...(await judgeReskinBar(c, deps)));
  return result(label, faults, `${things.length} ID24 and re-skinned editor numbers spawn their classes, the Incinerator and Calamity Blade fire, give all gives one of each, and the bar shows the Incinerator's fuel`);
}

export async function judgeNetplay(set, label, deps = {}) {
  const sc = set.server.c;
  await cap.waitTics(sc, 35);
  const things = mapThings();
  const faults = missingClasses(await actorRows(sc, { all: true }), things).map((s) => `the server holds ${s}`);
  for (const m of set.clients) faults.push(...missingClasses(await actorRows(m.c, { all: true, mirrors: 1 }), things, null).map((s) => `the ${m.role}'s client holds ${s}`));
  const player = set.clients.find((m) => m.role === "player");
  const members = [{ c: sc, name: "the server" }, ...set.clients.map((m) => ({ c: m.c, name: `the ${m.role}'s client`, extra: { mirrors: 1 } }))];
  faults.push(...(await fireWeapons(player.c, members, sc, deps)));
  return result(label, faults, "the ID24 things reach every client and the weapons' shots reach the observer");
}

// [Doruk-Aksoy] Monsters on, which an offline launch turns off.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "id24actors", wad: buildId24Pk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
