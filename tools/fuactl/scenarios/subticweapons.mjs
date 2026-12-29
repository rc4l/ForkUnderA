// [Doruk-Aksoy] Sub-tic speeds on Doom's own Pistol and Shotgun (features/subtic): exit 0 when, stepped a tic at a time with fire held, each
// stretch fires, flashes and raises at the speed attached where it should be: a speed attached to the Shotgun alone (its Fire and Select) leaves
// the Pistol at stock speed, the player's own speed reaches the weapon it holds, and a Pistol subclass with fua_AnimSpeed "Fire", 2 fires twice
// as fast and, with no Select minimum, rises twice as fast, as does the Shotgun once ACS sets its Select minimum to 0. Shots are counted by the flash each one starts. A build without the feature fails to load the class.
//
// usage:  node scenarios/subticweapons.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const SET_ANIM_SPEED = 24120, GET_ANIM_SPEED = 24121, SET_MIN_ANIM_TICS = 24122, GET_MIN_ANIM_TICS = 24123;
export const STRINGS = ["Shotgun", "Shell", "Clip", "Fire", "Select", "ZxQuickPistol", "wg", " ", "Pistol", "wm"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
// [Doruk-Aksoy] A raised weapon rests at y 32.375, so anything under 33 is up.
const FLASH = 1000, WEAPON = 1, RAISED = 33;

// [Doruk-Aksoy] The stock refire cycles with fire held (A_ReFire's frame jumps at once, so its own time never shows), each flash's frames, and a
// raise's tics from the first tic the weapon shows, one A_Raise already done, to the top: 15 of its 16.
const PISTOL = { cycle: 14, flash: 7, raise: 15 };
const SHOTGUN = { cycle: 37, flash: 7, raise: 15 };

// [Doruk-Aksoy] The stretches, in order: the tic each starts, the console commands then, the weapon it fires, and what it must show.
export const STRETCHES = [
  { at: 0, run: [], weapon: "Pistol", cycle: PISTOL.cycle, flash: PISTOL.flash, why: "the stock Pistol" },
  { at: 300, run: ["use Shotgun"], weapon: "Shotgun", cycle: SHOTGUN.cycle, flash: SHOTGUN.flash, raise: SHOTGUN.raise, why: "the stock Shotgun" },
  { at: 600, run: ["puke 2", "use Pistol"], weapon: "Pistol", cycle: PISTOL.cycle, flash: PISTOL.flash, raise: PISTOL.raise, why: "the Pistol, with speeds attached to the Shotgun" },
  // [Doruk-Aksoy] Its Select is a one-tic A_Raise loop, which the one-tic minimum run keeps at stock speed.
  { at: 800, run: ["use Shotgun"], weapon: "Shotgun", cycle: SHOTGUN.cycle / 2, flash: SHOTGUN.flash / 2, raise: SHOTGUN.raise, why: "the Shotgun with its own Fire and Select at 2" },
  { at: 1100, run: ["puke 3", "use Pistol"], weapon: "Pistol", cycle: PISTOL.cycle / 2, flash: PISTOL.flash / 2, raise: PISTOL.raise, why: "the Pistol under the player's own Fire at 2" },
  // [Doruk-Aksoy] One A_Raise the tic it shows, then the other 15 at two a tic, the top on the 8th. Its layers name Pistol, whose states it keeps.
  { at: 1400, run: ["puke 4", "use ZxQuickPistol"], weapon: "Pistol", cycle: PISTOL.cycle / 2, flash: PISTOL.flash / 2, raise: Math.ceil(PISTOL.raise / 2), why: "a Pistol subclass with Fire and Select at 2 and no Select minimum" },
  { at: 1700, run: ["puke 5", "use Shotgun"], weapon: "Shotgun", cycle: SHOTGUN.cycle / 2, flash: SHOTGUN.flash / 2, raise: Math.ceil(SHOTGUN.raise / 2), why: "the Shotgun with its Select minimum set to 0 by ACS" },
];
export const TRACE = 2000;

export const DECORATE = `actor ZxQuickPistol : Pistol\n{\n\tfua_AnimSpeed "Fire", 2\n\tfua_AnimSpeed "Select", 2\n\tfua_MinAnimTics "Select", 0\n}\n`;

const give = (cls, n) => [PCD.PUSHNUMBER, S[cls], PCD.PUSHNUMBER, n, PCD.GIVEINVENTORY];
const setSpeed = (phase, speed, weapon) => [...callFunc(SET_ANIM_SPEED, weapon ? [S[phase], speed, 0, S[weapon]] : [S[phase], speed]), PCD.DROP];
const printGet = (weapon) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...callFunc(GET_ANIM_SPEED, [S.Fire, 0, S[weapon]]), PCD.PRINTNUMBER];
const setMin = (phase, tics, weapon) => [...callFunc(SET_MIN_ANIM_TICS, [S[phase], tics, 0, S[weapon]]), PCD.DROP];
const printMin = (weapon) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...callFunc(GET_MIN_ANIM_TICS, [S.Select, 0, S[weapon]]), PCD.PRINTNUMBER];
// [Doruk-Aksoy] 1: the Shotgun, the subclass and ammo; 2: Fire and Select at 2 on the player's Shotgun, and its Fire read back beside the Pistol's; 3: the player's own Fire at 2; 4: that cleared;
// 5: the Shotgun's Select minimum at 0, and the Pistol's set to 2 then cleared, both read back.
const SCRIPTS = [
  (at) => new AcsScript().emit(...give("Shotgun", 1), ...give("ZxQuickPistol", 1), ...give("Shell", 50), ...give("Clip", 200), PCD.TERMINATE).words(at),
  (at) => new AcsScript().emit(...setSpeed("Fire", 2 * 65536, "Shotgun"), ...setSpeed("Select", 2 * 65536, "Shotgun"),
    PCD.BEGINPRINT, PCD.PUSHNUMBER, S.wg, PCD.PRINTSTRING, ...printGet("Shotgun"), ...printGet("Pistol"), PCD.ENDLOG, PCD.TERMINATE).words(at),
  (at) => new AcsScript().emit(...setSpeed("Fire", 2 * 65536), PCD.TERMINATE).words(at),
  (at) => new AcsScript().emit(...setSpeed("Fire", 65536), PCD.TERMINATE).words(at),
  (at) => new AcsScript().emit(...setMin("Select", 0, "Shotgun"), ...setMin("Select", 2 * 65536, "Pistol"), ...setMin("Select", -65536, "Pistol"),
    PCD.BEGINPRINT, PCD.PUSHNUMBER, S.wm, PCD.PRINTSTRING, ...printMin("Shotgun"), ...printMin("Pistol"), PCD.ENDLOG, PCD.TERMINATE).words(at),
];
// [Doruk-Aksoy] The read-backs: script 2's Shotgun Fire at 2 and Pistol's at 1; script 5's Shotgun Select minimum 0 and Pistol's back to its class's 1 tic.
export const GET_LINES = { wg: [131072, 65536], wm: [0, 65536] };

export function buildWeaponsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  const behavior = acsScripts(SCRIPTS.map((code, i) => ({ code, type: SCRIPT.CLOSED, number: i + 1 })), STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] One stretch's shots (the tics its flashes start) and each flash's length in tics, read once its weapon is up so the last weapon's
// shots and a flash already on are left out, and, after a switch, how many tics its weapon took from showing to the top. The new weapon shows the
// tic after the old one is lowest, which holds where both name one owner (Pistol and its subclass).
export function readStretch(rows, weapon, switched) {
  const starts = [], lengths = [];
  const lowest = rows.reduce((m, r, i) => (r.sy !== null && r.sy > rows[m].sy ? i : m), 0);
  const shownAt = switched ? lowest + 1 : 0;
  const upAt = rows.findIndex((r, i) => i >= shownAt && r.owner === weapon && r.sy < RAISED);
  rows.forEach((r, i) => {
    if (upAt < 0 || i <= upAt) return;
    const flashing = r.flash !== null, wasFlashing = rows[i - 1].flash !== null;
    // [Doruk-Aksoy] No flash here outlasts its refire, so a flash after none is a shot.
    if (flashing && !wasFlashing) { starts.push(i); lengths.push(0); }
    if (flashing && lengths.length) lengths[lengths.length - 1]++;
  });
  return { starts, lengths, raise: upAt < 0 ? null : upAt - shownAt, owners: new Set(rows.slice(Math.max(upAt, 0)).map((r) => r.owner)) };
}

// [Doruk-Aksoy] Whether n tics is a time of t: t itself, or either side of a half-tic t, which alternates.
const fits = (n, t) => n === Math.floor(t) || n === Math.ceil(t);

// [Doruk-Aksoy] What is wrong with one stretch: shots fired by another weapon, a refire interval off its cycle (a half-tic cycle alternates, so pairs must sum), a flash of another length, a raise of another time.
export function stretchFaults(st, read) {
  const faults = [];
  if (read.owners.size !== 1 || !read.owners.has(st.weapon)) faults.push(`${st.why}: held ${[...read.owners].join(", ")}, not ${st.weapon} alone`);
  const { starts, lengths, raise } = read;
  // [Doruk-Aksoy] The first shot after a raise and the last, cut by the next stretch, are left out.
  const intervals = starts.slice(1).map((s, i) => s - starts[i]).slice(1);
  if (intervals.length < 4) return [...faults, `${st.why}: fired ${starts.length} shots, too few to judge`];
  const off = intervals.filter((d) => !fits(d, st.cycle));
  if (off.length) faults.push(`${st.why}: refired ${off.slice(0, 4).join(", ")} tics apart, not ${st.cycle}`);
  const even = intervals.length - (intervals.length % 2);
  const sum = intervals.slice(0, even).reduce((a, b) => a + b, 0);
  if (sum !== even * st.cycle) faults.push(`${st.why}: ${even} refires took ${sum} tics, not ${even * st.cycle}`);
  const badFlash = lengths.slice(0, -1).filter((n) => !fits(n, st.flash));
  if (badFlash.length) faults.push(`${st.why}: flashes of ${badFlash.slice(0, 4).join(", ")} tics, not ${st.flash}`);
  if (st.raise !== undefined && raise !== st.raise) faults.push(`${st.why}: rose in ${raise} tics, not ${st.raise}`);
  return faults;
}

// [Doruk-Aksoy] This tic's weapon layer (its owner and height) and flash layer (its tics left, null for none).
async function layersNow(c) {
  const layers = (await c.rpc("player.layers", {}))?.layers || [];
  const w = layers.find((l) => l.layer === WEAPON), f = layers.find((l) => l.layer === FLASH);
  // [Doruk-Aksoy] A flash layer stays between shots in a 0-tic frame, so only a frame with time left is a flash.
  return { owner: w?.owner ?? null, sy: w?.sy ?? null, flash: f && f.tics > 0 ? f.tics : null };
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 1", { quietMs: 60 });
  await cap.waitTics(c, 3);
  await cap.exec(c, "+attack", { quietMs: 60 });
  // [Doruk-Aksoy] Held tics, not the bridge's pause, which runs no weapon switch.
  await cap.exec(c, "fua_debug_holdtics 1", { quietMs: 60 });
  const rows = [];
  for (let t = 0; t < TRACE; t++) {
    for (const st of STRETCHES) if (st.at === t) for (const cmd of st.run) await cap.exec(c, cmd, { quietMs: 60 });
    await cap.stepTic(c);
    rows.push(await layersNow(c));
  }
  await cap.exec(c, "fua_debug_holdtics 0", { quietMs: 60 });
  await cap.exec(c, "-attack", { quietMs: 60 });
  heard.off();
  const faults = [];
  STRETCHES.forEach((st, i) => {
    const part = rows.slice(st.at, i + 1 < STRETCHES.length ? STRETCHES[i + 1].at : TRACE);
    faults.push(...stretchFaults(st, readStretch(part, st.weapon, st.run.some((cmd) => cmd.startsWith("use ")))));
  });
  for (const [tag, want] of Object.entries(GET_LINES)) {
    const got = new RegExp(`(?:^|\\n)${tag}((?: -?\\d+){2})`).exec(heard.text());
    const line = got ? got[1].trim().split(" ").map(Number) : null;
    if (!line || line.join(" ") !== want.join(" ")) faults.push(`${tag === "wg" ? "fua_GetAnimSpeed" : "fua_GetMinAnimTics"} read ${line ? line.join(" ") : "nothing"}, not ${want.join(" ")} (the Shotgun's, then the Pistol's)`);
  }
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the Pistol and the Shotgun fired, flashed and rose at the speeds attached to each, to the player and to a subclass`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "subticweapons", wad: buildWeaponsPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
