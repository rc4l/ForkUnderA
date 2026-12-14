// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] features/decorate-methods: UZDoom's Actor methods called from DECORATE, each check judged in ours offline and online and in UZDoom.

import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { actorDef, dummy, spawn, jumpIf, all, checksDecorate, judgeMarkers, judgeLogVerdicts, verdictLine } from "../src/decoratechecks.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const ROOM_SIZE = 2048, SPACING = 256, FIRST_NUM = 32000;

// [Doruk-Aksoy] A dummy at an offset that becomes self's target, master and tracer.
const pointAt = (cls, x, y, z) => spawn(cls, x, y, z, "SXF_NOCHECKPOSITION|SXF_ISTARGET|SXF_ISMASTER|SXF_ISTRACER");
const token = (name, props = []) => actorDef(`${name} : Inventory`, ["Inventory.MaxAmount 5", ...props]);
const MONSTER = ["+ISMONSTER", "+SHOOTABLE", "+NOGRAVITY", "Health 100", "Radius 16", "Height 56"];

// [Doruk-Aksoy] The weapon check's gun: its Ready state judges FindInventory and GetPointer with the player as self, then idles.
const GUN = actorDef("ZxMGun : Weapon", ["Weapon.SelectionOrder 1", "+WEAPON.NOAUTOFIRE"], ["TNT1 A -1", "Stop",
  "Ready:", 'TNT1 A 1 A_JumpIf(FindInventory("ZxMGun") && GetPointer(AAPTR_DEFAULT) == GetPointer(AAPTR_PLAYER1) && Player, "Good")',
  'TNT1 A 0 A_Log("zxcheck weapon fail")', spawn("ZxFail_weapon", 0, 0, 0), "Goto Idle",
  "Good:", 'TNT1 A 0 A_Log("zxcheck weapon pass")', spawn("ZxPass_weapon", 0, 0, 0),
  "Idle:", "TNT1 A 1 A_WeaponReady", "Loop", "Select:", "TNT1 A 1 A_Raise", "Loop", "Deselect:", "TNT1 A 1 A_Lower", "Loop", "Fire:", "TNT1 A 1", "Goto Idle"]);
const GIVER = ["actor ZxMGiver : CustomInventory", "{", "\tStates", "\t{", "\tPickup:", '\t\tTNT1 A 0 A_GiveInventory("ZxMGun")', '\t\tTNT1 A 0 A_SelectWeapon("ZxMGun")', "\t\tStop", "\t}", "}"].join("\n") + "\n";

export const CHECKS = [
  { id: "getpointer", what: "GetPointer", defs: dummy("ZxMDummy"),
    states: [pointAt("ZxMDummy", 64, 0, 0), jumpIf(all("GetPointer(AAPTR_TARGET)", "GetPointer(AAPTR_TARGET) == GetPointer(AAPTR_MASTER)", "!GetPointer(AAPTR_NULL)",
      "GetPointer(AAPTR_DEFAULT) != GetPointer(AAPTR_TARGET)"))] },
  { id: "pointerfields", what: "target, master, tracer and the other pointer fields",
    states: [pointAt("ZxMDummy", 64, 0, 0), jumpIf(all("target", "target == master", "tracer == GetPointer(AAPTR_TRACER)", "!lastenemy", "!goal", "!Poisoner",
      "!DamageSource", "!Inv", "!Player", "!BlockingMobj", "CurSector", "floorsector == CurSector"))] },
  { id: "findinventory", what: "FindInventory, a class given as a word, and Inv", defs: token("ZxMToken") + token("ZxMToken2"),
    states: ['TNT1 A 0 A_GiveInventory("ZxMToken", 2)', jumpIf(all('FindInventory("ZxMToken")', "FindInventory(ZxMToken) == Inv", '!FindInventory("ZxMToken2")',
      '!FindInventory("Inventory")', 'FindInventory("Inventory", true) == Inv'))] },
  { id: "firstinv", what: "FirstInv, with and without parentheses", defs: token("ZxMBarItem", ["+INVENTORY.INVBAR"]) + token("ZxMPlainItem"),
    states: ['TNT1 A 0 A_GiveInventory("ZxMBarItem")', 'TNT1 A 0 A_GiveInventory("ZxMPlainItem")',
      jumpIf(all('FirstInv() == FindInventory("ZxMBarItem")', "FirstInv == FirstInv()", 'Inv == FindInventory("ZxMPlainItem")'))] },
  { id: "findstate", what: "FindState, FindStateByString, and states compared",
    states: [jumpIf(all('FindState("ZxMLabel")', '!FindState("ZxMNoSuch")', 'FindStateByString("ZxMLabel") == FindState("ZxMLabel")',
      'FindState("ZxMLabel.Sub") == FindState("ZxMLabel")', '!FindState("ZxMLabel.Sub", true)', 'FindState("Spawn") != FindState("ZxMLabel")')),
    "Goto Failed", "ZxMLabel:", "TNT1 A 0", "Goto Failed"] },
  // [Doruk-Aksoy] A seeker finds what it may attack, its target the friend it spares; UZDoom's frontline keeps what is behind an east-facing searcher.
  { id: "rough", what: "RoughMonsterSearch with frontonly and fov, and AimTarget", props: ["+SEEKERMISSILE", "Radius 16", "Height 56"],
    defs: actorDef("ZxMMonster", MONSTER),
    states: [spawn("ZxMDummy", -64, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), spawn("ZxMMonster", 96, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTRACER"),
      jumpIf(all("tracer", "RoughMonsterSearch(1) == tracer", "RoughMonsterSearch(1, false, false, 30) == tracer", "!RoughMonsterSearch(1, false, true)",
        "AimTarget() == tracer"))] },
  { id: "frame", what: "methods as a frame's action, a state given back being jumped to",
    states: [pointAt("ZxMDummy", 64, 0, 0), "TNT1 A 0 GetPointer(AAPTR_TARGET)", "TNT1 A 0 FirstInv", 'TNT1 A 0 FindState("Passed")', "Goto Failed"] },
  { id: "block", what: "methods in a { } block", vars: ["var int user_n;"],
    states: [pointAt("ZxMDummy", 64, 0, 0), 'TNT1 A 0 { if (GetPointer(AAPTR_TARGET) == target) { user_n = 1; } if (FindInventory("ZxMToken2")) { user_n = 2; } }',
      jumpIf("user_n == 1")] },
  { id: "weapon", what: "FindInventory and GetPointer in a weapon's states, self being its player", defs: GUN + GIVER, verdictBy: true,
    // [Doruk-Aksoy] A netgame's player joins after the map starts and is respawned as it does, so the gun is given again while player 1 lacks it.
    states: ["ZxMWait:", 'TNT1 A 5 A_JumpIf(GetPointer(AAPTR_PLAYER1) && !CountInv("ZxMGun", AAPTR_PLAYER1), "ZxMGive")', "Loop",
      "ZxMGive:", 'TNT1 A 0 A_GiveInventory("ZxMGiver", 1, AAPTR_PLAYER1)', "Goto ZxMWait"] },
];

const numOf = (c) => FIRST_NUM + CHECKS.indexOf(c);
export const buildDecorate = () => checksDecorate(CHECKS, numOf);

export function checkSpot(i) {
  const perRow = Math.floor((ROOM_SIZE - SPACING) / SPACING);
  return { x: SPACING + (i % perRow) * SPACING, y: SPACING + 256 + Math.floor(i / perRow) * SPACING };
}

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM_SIZE, ROOM_SIZE, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384], [4, 512]]) m.thing({ x, y: 64, angle: 90, type });
  CHECKS.forEach((c, i) => m.thing({ ...checkSpot(i), angle: 0, type: numOf(c) }));
  return m;
}

export const buildPk3 = () => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) }, { name: "decorate.txt", data: buildDecorate() }]);

// [Doruk-Aksoy] The checks finish within a few tics of the map's start, the weapon's once it is raised.
export const SETTLE_TICS = 70;

async function worldOf(c) {
  return (await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || [];
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, SETTLE_TICS);
  const faults = judgeMarkers(await worldOf(c), CHECKS);
  return { line: verdictLine(label, faults, `${CHECKS.length} method checks pass offline`), failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] The server runs the checks; every client holds their markers, the player's weapon one included.
export async function judgeNetplay(set, label) {
  await cap.waitTics(set.server.c, SETTLE_TICS);
  for (const cl of set.clients) await cap.waitTics(cl.c, 10);
  const lines = [];
  let failed = 0;
  for (const [name, c] of [["server", set.server.c], ...set.clients.map((cl) => [`${cl.role} player ${cl.player}`, cl.c])]) {
    const faults = judgeMarkers(await worldOf(c), CHECKS);
    lines.push(verdictLine(`${label} ${name}`, faults, `${CHECKS.length} method checks pass`));
    if (faults.length) failed++;
  }
  return { lines, failed };
}

// [Doruk-Aksoy] Monsters kept offline, since the search check finds one.
export const SIDES = [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }];
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

// [Doruk-Aksoy] The checks in UZDoom, judged by its log since no world rpc reaches it.
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "decoratemethods-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "decoratemethods-uz.pk3");
  fs.writeFileSync(file, buildPk3());
  const log = run({ pk3: file, map: "MAP01", chain: `wait ${SETTLE_TICS};quit`, dir: path.join(dir, "run"), timeoutMs: 90000 });
  const faults = judgeLogVerdicts(log, CHECKS);
  return { line: verdictLine("uzdoom", faults, `${CHECKS.length} method checks pass in UZDoom`), failed: faults.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "decoratemethods", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
    compareOfflineAndOnline);
}
