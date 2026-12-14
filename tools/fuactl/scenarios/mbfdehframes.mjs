// [Doruk-Aksoy] DSDHacked frames past our DEHEXTRA pool (DEHSUPP numbers frames to 15999), which no class owns: exit 0 when a thing standing on frame 20000 keeps it through a save
// and a reload, the plasma rifle's flash, patched to frames 20010 and 20011, reaches 20011 by its DeHackEd number (UZDoom's P_SetSafeFlash), and
// on a server a script's SetActorState to the thing's Death frame 20001 reaches every client (by DeHackEd number on the legacy netcode), and a second
// thing's Death frame 1201, in the DEHEXTRA pool its class does not own as Legacy of Rust's monsters die, reaches every client on either netcode.
//
// usage:  node scenarios/mbfdehframes.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const THING_CLASS = "Deh_Actor_156", THING_SPRITE = "BAL1C", DEATH_SPRITE = "BAL1D", THING_TID = 60;
export const FLASH_FRAMES = [20010, 20011];
// [Doruk-Aksoy] DeHackEd thing 158, the pool's Deh_Actor_157, standing and dying in pool frames 1200 and 1201, sharing the first thing's TID.
export const POOL_CLASS = "Deh_Actor_157", POOL_SPRITE = "BAL2A", POOL_DEATH_SPRITE = "BAL2B";
// [Doruk-Aksoy] DEHSUPP's sprite numbers: PLSF 13, BAL1 18; DeHackEd thing 157 is the pool's Deh_Actor_156.
const PLSF = 13, BAL1 = 18, BAL2 = 19;
// [Doruk-Aksoy] ZDoom's SetActorState p-code, which a server sends on as SetThingFrame.
const PCD_SETACTORSTATE = 334;
export const STRINGS = ["Death"];

export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  "Thing 157", "ID # = 20397", "Bits = SOLID", "Initial frame = 20000", "Death frame = 20001", "",
  "Frame 20000", `Sprite number = ${BAL1}`, "Sprite subnumber = 2", "Duration = -1", "Next frame = 20000", "",
  "Frame 20001", `Sprite number = ${BAL1}`, "Sprite subnumber = 3", "Duration = -1", "Next frame = 20001", "",
  "Thing 158", "ID # = 20398", "Bits = SOLID", "Initial frame = 1200", "Death frame = 1201", "",
  "Frame 1200", `Sprite number = ${BAL2}`, "Sprite subnumber = 0", "Duration = -1", "Next frame = 1200", "",
  "Frame 1201", `Sprite number = ${BAL2}`, "Sprite subnumber = 1", "Duration = -1", "Next frame = 1201", "",
  ...FLASH_FRAMES.flatMap((n, k) => [`Frame ${n}`, `Sprite number = ${PLSF}`, `Sprite subnumber = ${k}`, "Duration = 20", "Next frame = 0", ""]),
  "Weapon 5", `Firing frame = ${FLASH_FRAMES[0]}`, "",
].join("\n");

export function buildDehFramesMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  m.thing({ x: 512, y: 768, angle: 0, type: 20397, id: THING_TID });
  m.thing({ x: 640, y: 768, angle: 0, type: 20398, id: THING_TID });
  return m;
}

// [Doruk-Aksoy] Script 1: SetActorState(THING_TID, "Death"), puked on a server.
export const DEATH_SCRIPT = [PCD.PUSHNUMBER, THING_TID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD_SETACTORSTATE, PCD.DROP, PCD.TERMINATE];

export function buildDehFramesPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDehFramesMap(), { behavior: acsScripts([{ code: DEATH_SCRIPT, open: false, number: 1 }], STRINGS) })) },
    { name: "dehacked.txt", data: DEHACKED },
  ]);
}

// [Doruk-Aksoy] The flash frame fua_dev_dehframes printed, or null without a flash.
export function flashFrame(text) {
  const m = /dehframes weapon (\S+) flash (\S+)/.exec(text || "");
  return m && m[2] !== "none" ? Number(m[2]) : null;
}

// [Doruk-Aksoy] Where the flash frames a player saw fall short: each patched one must show, and nothing else.
export function judgeFlashes(seen) {
  const faults = FLASH_FRAMES.filter((n) => !seen.includes(n)).map((n) => `the plasma flash never reached frame ${n}`);
  const stray = [...new Set(seen.filter((n) => !FLASH_FRAMES.includes(n)))];
  if (stray.length) faults.push(`the plasma flash showed frames ${stray.join(", ")}`);
  return faults;
}

// [Doruk-Aksoy] Where the patched thing's frame is off on one instance, each copy it holds (a client's legacy copy and its mirror) judged.
export function judgeThing(rows, when, sprite = THING_SPRITE, cls = THING_CLASS) {
  const copies = rows.filter((r) => r.c === cls);
  if (!copies.length) return [`${when}: no ${cls}`];
  return copies.filter((r) => r.sprite !== sprite).map((r) => `${when}: ${r.mirror ? "the mirror of " : ""}${cls} draws ${r.sprite}, not ${sprite}`);
}

// [Doruk-Aksoy] Fires the plasma rifle for a while on one instance and returns each flash frame its player showed.
async function fireAndWatch(c, deps, samples = 30) {
  const { exec = (cc, text) => cap.exec(cc, text, { quietMs: 250 }), waitTics = cap.waitTics } = deps;
  // [Doruk-Aksoy] Full ammo, as the rifle fires every 3 tics and a pickup's 40 cells run out before the samples do.
  await exec(c, "give plasmarifle");
  await exec(c, "give ammo");
  await exec(c, "use PlasmaRifle");
  // [Doruk-Aksoy] The pistol lowers and the rifle rises in about 44 tics.
  await waitTics(c, 70);
  await exec(c, "+attack");
  const seen = [];
  for (let i = 0; i < samples; i++) {
    const frame = flashFrame(await exec(c, "fua_dev_dehframes"));
    if (frame !== null) seen.push(frame);
    await waitTics(c, 4);
  }
  await exec(c, "-attack");
  return seen;
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows, exec = (cc, text) => cap.exec(cc, text, { quietMs: 600 }), sleep = cap.sleep,
    waitInLevel = cap.waitInLevel, exists = fs.existsSync, savePath = path.join(os.tmpdir(), `fua-mbfdehframes-${process.pid}.zds`) } = deps;
  await waitTics(c, 10);
  const start = await rows(c);
  const faults = [...judgeThing(start, "at map start"), ...judgeThing(start, "at map start", POOL_SPRITE, POOL_CLASS), ...judgeFlashes(await fireAndWatch(c, deps))];
  await exec(c, `save "${savePath}"`);
  await waitTics(c, 10);
  if (!exists(savePath)) faults.push("no save was written");
  else {
    await exec(c, `load "${savePath}"`);
    await sleep(1500);
    await waitInLevel(c);
    await waitTics(c, 10);
    faults.push(...judgeThing(await rows(c), "after the reload"));
  }
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: frame 20000 held through a save and reload, and the flash reached both patched frames`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  await waitTics(set.server.c, 10);
  const faults = judgeThing(await rows(set.server.c), "the server");
  const player = set.clients.find((m) => m.role === "player");
  if (player) faults.push(...judgeFlashes(await fireAndWatch(player.c, deps)).map((f) => `${who(player)}: ${f}`));
  await exec(set.server.c, "puke 1");
  await waitTics(set.server.c, 20);
  const served = await rows(set.server.c);
  faults.push(...judgeThing(served, "the server after SetActorState", DEATH_SPRITE), ...judgeThing(served, "the server after SetActorState", POOL_DEATH_SPRITE, POOL_CLASS));
  // [Doruk-Aksoy] A snapshot record names a DeHackEd frame by number only up to 8190, so frame 20001 cannot reach a mirror; pool frame 1201 does.
  const legacy = deps.config ? deps.config.name === "legacy" : /legacy/.test(label);
  for (const m of set.clients) {
    const held = await rows(m.c, { mirrors: 1 });
    faults.push(...judgeThing(held, `${who(m)} after SetActorState`, POOL_DEATH_SPRITE, POOL_CLASS));
    if (legacy) faults.push(...judgeThing(held, `${who(m)} after SetActorState`, DEATH_SPRITE));
  }
  return result(label, faults, legacy ? "the player's flash reached both patched frames, and every client took the script's Death frames 20001 and 1201"
    : "the player's flash reached both patched frames, the server took the script's Death frame 20001, and every client pool frame 1201");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const LEGACY_SERVER_CVARS = { fua_snap: 0, fua_snap_send: 0, fua_snap_nolegacy: 0 };
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfdehframes", wad: buildDehFramesPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
