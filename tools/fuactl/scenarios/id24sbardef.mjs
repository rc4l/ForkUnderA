// [Doruk-Aksoy] ID24 SBARDEF status bars (features/id24-sbardef), ours only since UZDoom has none: exit 0 when the status bar draws each of its
// elements where the lump and its alignment put them, a number in its font's glyphs and a percent with its sign, children from their parent's
// place, an animation stepping through its frames, and each element only while its conditions hold (an item, a weapon owned and selected, the
// selected weapon's ammo, ID24's fuel by its own number, the session, the feature level and the HUD mode); when the fullscreen HUD draws the second bar in the 320x200 screen
// and no HUD the empty third; when a client of a netgame draws its own bar as a cooperative one; when a later SBARINFO keeps its own bar; and
// when a lump the spec calls an error says why and leaves the game's bar. The build before knows no SBARDEF.
//
// usage:  node scenarios/id24sbardef.mjs
import { UdmfMap, wad, mapLumps, pk3, doomPicture } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, compareEachLaunch, MUTE } from "../src/template.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { addPlayerStarts, result, who } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import * as ui from "../src/ui.mjs";
import { resolveEngine } from "../src/launch.mjs";
import { decodePNG, px } from "../src/pngcore.mjs";
import { iwadPalette } from "./acsranges.mjs";

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });

// [Doruk-Aksoy] The pictures the bars draw, each of its own size so a corner says which alignment placed it: ZXGUN's offsets of 2 and 1 apply
// where it is not centred. The number font's 0 is 6 wide and its 1 only 4, so the mono font steps by 6 and the proportional one does not.
export const PATCHES = {
  ZXBAR: [320, 32], ZXKEY: [5, 7], ZXGUN: [10, 6, 2, 1], ZXCHILD: [3, 3], ZXANIA: [4, 4], ZXANIB: [4, 4], ZXSOLO: [4, 4], ZXCOOP: [4, 4],
  ZXHUD: [4, 4], ZXDEH: [4, 4], ZXNODEH: [4, 4], ZXFUEL: [4, 4], ZXFULL: [20, 10], ZXMINUS: [6, 8], ZXPRCNT: [8, 8],
  ...Object.fromEntries([...Array(10).keys()].map((d) => [`ZXNUM${d}`, [d === 1 ? 4 : 6, 8]])),
};

// [Doruk-Aksoy] Palette indices: the bar blue and the fullscreen mark green, so a picture can find each; the rest red.
export const COLOURS = { ZXBAR: 200, ZXFULL: 112 };

// [Doruk-Aksoy] ID24's DeHackEd number for its fuel, 0x90000000, which id24res.wad's bar asks for.
export const ID24_FUEL = 0x90000000 | 0;

const el = (type, body) => ({ [type]: { x: 0, y: 0, alignment: 0, tranmap: null, translation: null, conditions: null, children: null, ...body } });
const when = (condition, param) => [{ condition, param }];

export const SBARDEF = {
  type: "statusbar", version: "1.0.0", metadata: null,
  data: {
    numberfonts: [{ name: "Mono", type: 0, stem: "ZX" }, { name: "Prop", type: 2, stem: "ZX" }],
    statusbars: [
      { height: 32, fullscreenrender: false, fillflat: null, children: [
        el("graphic", { x: 160, alignment: 1, patch: "ZXBAR" }),
        el("number", { x: 90, y: 3, alignment: 2, font: "Mono", type: 0, param: 0, maxlength: 3 }),
        el("percent", { x: 200, y: 3, font: "Prop", type: 1, param: 0, maxlength: 3 }),
        el("graphic", { x: 239, y: 3, patch: "ZXKEY", conditions: when(10, 1) }),
        el("graphic", { x: 250, y: 10, patch: "ZXGUN", conditions: when(0, 2) }),
        el("graphic", { x: 280, y: 10, alignment: 5, patch: "ZXGUN", conditions: when(8, 3) }),
        el("number", { x: 40, y: 20, alignment: 2, font: "Mono", type: 4, param: 0, maxlength: 3, conditions: when(4, 0) }),
        el("number", { x: 60, y: 20, font: "Mono", type: 3, param: 1, maxlength: 3 }),
        el("canvas", { x: 10, y: 5, children: [el("graphic", { x: 3, y: 2, patch: "ZXCHILD" })] }),
        el("animation", { x: 300, y: 20, frames: [{ lump: "ZXANIA", duration: 0.1 }, { lump: "ZXANIB", duration: 0.1 }] }),
        el("graphic", { x: 100, y: 20, patch: "ZXSOLO", conditions: when(14, 0) }),
        el("graphic", { x: 110, y: 20, patch: "ZXCOOP", conditions: when(14, 1) }),
        { component: { x: 0, y: 0, alignment: 0, type: "fps_counter" } },
        el("graphic", { x: 140, y: 20, patch: "ZXHUD", conditions: when(18, 0) }),
        el("graphic", { x: 150, y: 20, patch: "ZXDEH", conditions: when(12, 7) }),
        el("graphic", { x: 160, y: 20, patch: "ZXNODEH", conditions: when(13, 7) }),
        el("graphic", { x: 170, y: 20, patch: "ZXFUEL", conditions: when(5, ID24_FUEL) }),
        el("number", { x: 120, y: 3, font: "Mono", type: 3, param: ID24_FUEL, maxlength: 3 }),
        el("facebackground", { x: 143, y: 1, conditions: when(15, 0) }),
        el("face", { x: 143 }),
      ] },
      { height: 0, fullscreenrender: true, fillflat: null, children: [
        el("graphic", { x: 300, y: 190, alignment: 10, patch: "ZXFULL" }),
        el("number", { x: 10, y: 190, alignment: 8, font: "Mono", type: 0, param: 0, maxlength: 3 }),
      ] },
      { height: 0, fullscreenrender: true, fillflat: null, children: null },
    ],
  },
};

// [Doruk-Aksoy] The patches a fresh offline player's bar 0 draws: the bar, 100 health right-aligned at 90, 0% armor, the pistol's 50 bullets,
// no shells, the canvas's child, and the single-player, standard-HUD and feature-level marks.
export const START = [
  ["ZXBAR", 0, 168], ["ZXNUM1", 72, 171], ["ZXNUM0", 78, 171], ["ZXNUM0", 84, 171], ["ZXNUM0", 200, 171], ["ZXPRCNT", 206, 171],
  ["ZXNUM5", 28, 188], ["ZXNUM0", 34, 188], ["ZXNUM0", 60, 188], ["ZXCHILD", 13, 175], ["ZXSOLO", 100, 188], ["ZXHUD", 140, 188], ["ZXDEH", 150, 188],
];
export const START_ABSENT = ["ZXKEY", "ZXGUN", "ZXCOOP", "ZXNODEH", "ZXFUEL", "STFBANY", "ZXFULL"];

// [Doruk-Aksoy] A pistol on ID24's fuel, so the selected weapon's ammo is fuel without the Incinerator's sprites.
export const FUEL_GUN = "ACTOR ZXFuelGun : Pistol\n{\n\tWeapon.AmmoType \"ID24Fuel\"\n\tWeapon.AmmoGive 0\n}\n";
export const FUEL = 25;

// [Doruk-Aksoy] After a blue card, green armor and a shotgun taken up: the key, 100% armor in the proportional font, and both shotgun marks.
export const GEARED = [["ZXKEY", 239, 171], ["ZXNUM1", 200, 171], ["ZXNUM0", 204, 171], ["ZXNUM0", 210, 171], ["ZXPRCNT", 216, 171], ["ZXGUN", 248, 177], ["ZXGUN", 275, 175]];

// [Doruk-Aksoy] The fullscreen bar: ZXFULL's bottom-right corner at 300,190 and the health with its bottom on 190.
export const FULLSCREEN = [["ZXFULL", 280, 180], ["ZXNUM1", 10, 182], ["ZXNUM0", 16, 182], ["ZXNUM0", 22, 182]];

export const SBARINFO = "base Doom;\n";

const json = (o) => JSON.stringify(o, null, 2);

// [Doruk-Aksoy] MAP01, a room with starts for a netgame, the pictures, and the SBARDEF; sbarinfo adds an SBARINFO, which sorts after it.
export function buildSbarDefPk3({ sbardef = SBARDEF, sbarinfo = false } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, WALL);
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[128, 64], [384, 64], [256, 192]]);
  const pictures = Object.entries(PATCHES).map(([name, [w, h, left = 0, top = 0]]) => ({ name: `graphics/${name.toLowerCase()}.lmp`, data: doomPicture(w, h, COLOURS[name] ?? 176, { left, top }) }));
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    ...pictures,
    { name: "sbardef.json", data: json(sbardef) },
    { name: "decorate.txt", data: FUEL_GUN },
    ...(sbarinfo ? [{ name: "sbarinfo.txt", data: SBARINFO }] : []),
  ]);
}

// [Doruk-Aksoy] The spec's own error condition: an empty conditions array.
export const BROKEN = { ...SBARDEF, data: { ...SBARDEF.data, statusbars: [{ height: 32, fullscreenrender: false, fillflat: null, children: [el("face", { conditions: [] })] }] } };

// [Doruk-Aksoy] fua_sbardef's report: whether a lump was read and its bar is up, the last frame's bar and facts, and each patch drawn.
export function parseSbarDef(text) {
  const t = String(text);
  const h = /sbardef bars (\d+) fonts (\d+) active (\d)/.exec(t);
  const f = /sbardef bar (-?\d+) session (-?\d+) mode (-?\d+) hud (-?\d+) weapon (-?\d+) slot (-?\d+) ammotype (-?\d+) health (-?\d+) armor (-?\d+)/.exec(t);
  const n = (i) => Number(f[i]);
  return {
    none: /sbardef none/.test(t),
    bars: h ? Number(h[1]) : null, active: h ? h[3] === "1" : null,
    facts: f ? { bar: n(1), session: n(2), mode: n(3), hud: n(4), weapon: n(5), slot: n(6), ammotype: n(7), health: n(8), armor: n(9) } : null,
    draws: [...t.matchAll(/sbardef draw "([^"]*)" (-?\d+) (-?\d+)/g)].map((m) => [m[1], Number(m[2]), Number(m[3])]),
  };
}

// [Doruk-Aksoy] What is wrong with a read against the bar it should show, the patches it should draw where, and the ones it should not.
export function judgeDraws(r, { bar, want = [], absent = [], only = false, what }) {
  if (r.active !== true || !r.facts) return [`${what}: ${r.none ? "no SBARDEF was read" : r.active === false ? "the SBARDEF bar is not up" : "fua_sbardef gave no report"}`];
  const faults = [];
  if (r.facts.bar !== bar) faults.push(`${what}: bar ${r.facts.bar} is up, not ${bar}`);
  const key = ([n, x, y]) => `${n}@${x},${y}`;
  const drawn = r.draws.map(key);
  const missing = want.filter((d) => !drawn.includes(key(d)));
  if (missing.length) faults.push(`${what}: ${missing.map(key).join(" ")} not drawn (drew ${drawn.join(" ") || "nothing"})`);
  const stray = r.draws.filter(([n]) => absent.includes(n));
  if (stray.length) faults.push(`${what}: ${stray.map(key).join(" ")} drawn where its condition fails`);
  if (only && r.draws.length !== want.length) faults.push(`${what}: drew ${drawn.join(" ") || "nothing"}, not only ${want.map(key).join(" ") || "nothing"}`);
  return faults;
}

// [Doruk-Aksoy] The glyphs a number at row top drew from x0 on, left to right, as their names.
export function glyphsAt(r, x0, x1, top) {
  return r.draws.filter(([n, x, y]) => /^ZXNUM\d$/.test(n) && y === top && x >= x0 && x < x1).sort((a, b) => a[1] - b[1]).map(([n]) => n);
}

const report = async (c) => parseSbarDef(await cap.exec(c, "fua_sbardef", { quietMs: 250 }));

// [Doruk-Aksoy] The share of the bottom rows in a colour, where bar 0's ZXBAR lies, and how many pixels anywhere are in another, ZXFULL's.
export function pictureCounts(img, barRgb, fullRgb, { tolerance = 3, bottom = 0.08 } = {}) {
  const near = (a, b) => Math.abs(a[0] - b[0]) <= tolerance && Math.abs(a[1] - b[1]) <= tolerance && Math.abs(a[2] - b[2]) <= tolerance;
  const top = Math.floor(img.h * (1 - bottom));
  let band = 0, bar = 0, full = 0;
  for (let y = 0; y < img.h; y++) for (let x = 0; x < img.w; x++) {
    const p = px(img, x, y);
    if (near(p, fullRgb)) full++;
    if (y >= top) {
      band++;
      if (near(p, barRgb)) bar++;
    }
  }
  return { barShare: band ? bar / band : 0, fullCount: full };
}

// [Doruk-Aksoy] What is wrong with a picture's counts against their [low, high] bounds.
export function judgePictureCounts(counts, { barShare, fullCount, what }) {
  const faults = [];
  if (counts.barShare < barShare[0] || counts.barShare > barShare[1]) faults.push(`${what}: ${(counts.barShare * 100).toFixed(1)}% of the bottom rows are the bar's colour, not ${barShare[0] * 100}-${barShare[1] * 100}%`);
  if (counts.fullCount < fullCount[0] || counts.fullCount > fullCount[1]) faults.push(`${what}: ${counts.fullCount} pixels are the fullscreen mark's colour, not ${fullCount[0]}-${fullCount[1]}`);
  return faults;
}

// [Doruk-Aksoy] Each renderer's run shoots under its own name, since the jobs side by side share one sweep/ folder.
async function picture(c, label) {
  await cap.waitTics(c, 3);
  const shot = await ui.screenshot(c, resolveEngine(), ui.shotName("id24sbardef", label));
  const palette = iwadPalette();
  return pictureCounts(decodePNG(shot.path), palette[COLOURS.ZXBAR], palette[COLOURS.ZXFULL]);
}


// [Doruk-Aksoy] The animation read on each of ten tics in turn, held between them, since reads several tics apart could each land on its first frame.
async function judgeAnimation(c) {
  const seen = new Set();
  await cap.exec(c, "fua_debug_holdtics 1");
  try {
    for (let i = 0; i < 10; i++) {
      for (const [n, x, y] of (await report(c)).draws) if (x === 300 && y === 188) seen.add(n);
      await cap.stepTic(c);
    }
  } finally {
    await cap.exec(c, "fua_debug_holdtics 0");
  }
  return seen.has("ZXANIA") && seen.has("ZXANIB") ? [] : [`the animation at 300,188 showed ${[...seen].join(",") || "nothing"}, not both ZXANIA and ZXANIB`];
}

// [Doruk-Aksoy] With ID24's fuel taken up and a weapon on it selected: its icon, its number as the selected ammo type, and its count.
async function judgeFuel(c) {
  for (const cmd of [`give ID24Fuel ${FUEL}`, "give ZXFuelGun", "use ZXFuelGun"]) await cap.exec(c, cmd);
  await cap.waitTics(c, 60);
  const r = await report(c);
  const what = "with ID24's fuel selected";
  const faults = judgeDraws(r, { bar: 0, want: [["ZXFUEL", 170, 188]], what });
  if (r.facts && r.facts.ammotype !== ID24_FUEL) faults.push(`${what}: ammo type ${r.facts.ammotype}, not ${ID24_FUEL}`);
  const count = glyphsAt(r, 120, 140, 171).map((n) => n.slice(-1)).join("");
  if (count !== String(FUEL)) faults.push(`${what}: the fuel count reads ${count || "nothing"}, not ${FUEL}`);
  return faults;
}

async function judgeOffline(c, label) {
  await cap.exec(c, "screenblocks 10");
  await cap.waitTics(c, 5);
  const start = await report(c);
  const faults = judgeDraws(start, { bar: 0, want: START, absent: START_ABSENT, what: "a fresh player" });
  if (start.facts && (start.facts.session !== 0 || start.facts.hud !== 0 || start.facts.mode !== 2)) faults.push(`a fresh player: session ${start.facts.session} hud ${start.facts.hud} mode ${start.facts.mode}, not 0, 0 and 2`);
  if (!start.draws.some(([n, , y]) => /^STF/.test(n) && y >= 160)) faults.push("no face was drawn");
  faults.push(...judgePictureCounts(await picture(c, label), { barShare: [0.4, 1], fullCount: [0, 50], what: "the status bar's picture" }));
  faults.push(...await judgeAnimation(c));
  for (const cmd of ["give BlueCard", "give GreenArmor", "give Shotgun", "use Shotgun"]) await cap.exec(c, cmd);
  await cap.waitTics(c, 60);
  const geared = await report(c);
  faults.push(...judgeDraws(geared, { bar: 0, want: GEARED, what: "with a blue card, green armor and the shotgun up" }));
  if (geared.facts && (geared.facts.weapon !== 2 || geared.facts.slot !== 3 || geared.facts.ammotype !== 1)) faults.push(`with the shotgun up: weapon ${geared.facts.weapon} slot ${geared.facts.slot} ammo ${geared.facts.ammotype}, not 2, 3 and 1`);
  const selected = glyphsAt(geared, 0, 41, 188), shells = glyphsAt(geared, 60, 80, 188);
  if (!shells.length || selected.join() !== shells.join()) faults.push(`the selected weapon's ammo reads ${selected.join("") || "nothing"} where the shells read ${shells.join("") || "nothing"}`);
  faults.push(...await judgeFuel(c));
  await cap.exec(c, "screenblocks 11");
  await cap.waitTics(c, 5);
  faults.push(...judgeDraws(await report(c), { bar: 1, want: FULLSCREEN, only: true, what: "the fullscreen HUD" }));
  faults.push(...judgePictureCounts(await picture(c, label), { barShare: [0, 0.05], fullCount: [300, Infinity], what: "the fullscreen HUD's picture" }));
  await cap.exec(c, "screenblocks 12");
  await cap.waitTics(c, 5);
  faults.push(...judgeDraws(await report(c), { bar: 2, only: true, what: "no HUD" }));
  await cap.exec(c, "screenblocks 10");
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  return result(label, await judgeOffline(c, label), "each element draws where its alignment puts it while its conditions hold, the fullscreen bar and the empty one in their HUD states");
}

// [Doruk-Aksoy] A player client draws its own bar as a cooperative one: its colour behind the face, the coop mark, and the key it took up.
export async function judgeNetplay(set, label) {
  const faults = [];
  for (const m of set.clients.filter((x) => x.role === "player")) {
    await cap.exec(m.c, "screenblocks 10");
    await cap.exec(m.c, "give BlueCard");
    await cap.waitTics(m.c, 20);
    const r = await report(m.c);
    faults.push(...judgeDraws(r, { bar: 0, want: [["ZXCOOP", 110, 188], ["ZXKEY", 239, 171], ["ZXBAR", 0, 168]], absent: ["ZXSOLO"], what: who(m) }));
    if (!r.draws.some(([n]) => n === "STFBANY")) faults.push(`${who(m)}: no face background in a netgame`);
    if (r.facts && r.facts.session !== 1) faults.push(`${who(m)}: session ${r.facts.session}, not 1`);
  }
  return result(label, faults, "each player client draws its bar as a cooperative one with the key it took up");
}

export async function judgeSbarinfoWins(c, inst, label) {
  await cap.waitTics(c, 10);
  const r = await report(c);
  return result(label, r.active === false ? [] : [`the SBARDEF bar is ${r.active ? "up" : "unread"} where the later SBARINFO should keep its own`], "a later SBARINFO keeps its own bar");
}

export async function judgeBrokenLump(c, inst, label) {
  await cap.waitTics(c, 10);
  const r = await report(c);
  const faults = r.none ? [] : ["the broken SBARDEF was taken"];
  if (!/SBARDEF: conditions is an empty array or no array/.test(readEngineLog(inst))) faults.push("nothing says why the SBARDEF was refused");
  return result(label, faults, "a lump with an empty conditions array is refused with its reason");
}

export const SIDES = [{ name: "vk", launchCvars: MUTE }];
export const CONFIGS = [
  { name: "lan", players: 1, observers: 1, maps: ["MAP01"] },
  { name: "snap", players: 1, observers: 1, maps: ["MAP01"], serverCvars: SNAP_SERVER_CVARS },
];

// [Doruk-Aksoy] The main pk3 offline and online, then one launch each of the pk3 with a later SBARINFO and of the broken lump.
export async function compareSbarDef(opts) {
  const main = await compareOfflineAndOnline(opts);
  const sbarinfo = await compareEachLaunch({ ...opts, name: `${opts.name}-sbarinfo`, wad: buildSbarDefPk3({ sbarinfo: true }), judgeLaunch: (c, inst, label) => judgeSbarinfoWins(c, inst, `${label} sbarinfo`) });
  const broken = await compareEachLaunch({ ...opts, name: `${opts.name}-broken`, wad: buildSbarDefPk3({ sbardef: BROKEN }), judgeLaunch: (c, inst, label) => judgeBrokenLump(c, inst, `${label} broken`) });
  return { lines: [...main.lines, ...sbarinfo.lines, ...broken.lines], failed: main.failed + sbarinfo.failed + broken.failed };
}
compareSbarDef.judgedAlone = true;

runScenarioIfMain(import.meta.url, () => ({ name: "id24sbardef", wad: buildSbarDefPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareSbarDef);
