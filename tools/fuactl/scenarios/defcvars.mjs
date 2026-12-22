// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] DEFCVARS read from an IWAD (Freedoom 2 with two DEFCVARS lumps added) and refused from a PWAD, judged by the cvars and the log.

import fs from "node:fs";
import { UdmfMap, wad, readWad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, writeTemplateFile, FREEDOOM2, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] A current lump: one cvar set, a UZDoom name mapped to FUA's, and one entry for each refusal, netcode's by flag and by name among them.
export const IWAD_CURRENT = [
  "version 234",
  "set r_spriteadjust 0",
  "vid_gamma 1.25",
  "developer 1",
  "in_mouse 2",
  "fua_no_such_cvar 5",
  "fua_snap_cull_dist 1000",
  "cl_predict_players 0",
].join("\n");

// [Doruk-Aksoy] An old lump: names lower-cased, and the removed cd_drive dropped without ending the lump.
export const IWAD_OLD = ["version 219", "CD_Drive 3", "Crosshair 2"].join("\n");

export const PWAD_DEFCVARS = ["version 234", "set show_messages 0"].join("\n");

// [Doruk-Aksoy] Each cvar's value after startup, the one the default gives unless a lump set it.
export const WANT = { r_spriteadjust: "0", gamma: "1.25", developer: "false", crosshair: "2", show_messages: "true", fua_snap_cull_dist: "4096", cl_predict_players: "true" };

export const LOG_LINES = [
  "Cannot load DEFCVARS from a wadfile!",
  "Cannot set cvar default for non-config cvar 'developer'",
  "Cannot set cvar default for blacklisted cvar 'in_mouse'",
  "Unknown cvar 'fua_no_such_cvar' in defcvars",
  "Cannot set cvar default for netcode cvar 'fua_snap_cull_dist'",
  "Cannot set cvar default for netcode cvar 'cl_predict_players'",
];

// [Doruk-Aksoy] Freedoom 2 with both lumps added at its end, written to a file once.
export function buildDefcvarsIwad(base = fs.readFileSync(FREEDOOM2)) {
  const out = wad([...readWad(base), { name: "DEFCVARS", data: IWAD_CURRENT }, { name: "DEFCVARS", data: IWAD_OLD }]);
  out.write("IWAD", 0, "latin1");
  return out;
}

export function buildDefcvarsPwad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 },
    () => ({ side: { texturemiddle: "BROWN1" } }));
  m.thing({ x: 256, y: 40, angle: 90, type: 1 });
  return wad([{ name: "DEFCVARS", data: PWAD_DEFCVARS }, ...mapLumps("MAP01", m)]);
}

// [Doruk-Aksoy] The value a console query printed, as `"name" is "value"`, or null.
export function cvarValue(text, name) {
  const m = String(text).match(new RegExp(`"${name}" is "([^"]*)"`, "i"));
  return m ? m[1] : null;
}

export function judgeDefcvars(label, values, log) {
  const faults = [];
  for (const [name, want] of Object.entries(WANT)) {
    if (values[name] !== want) faults.push(`${name} is ${values[name] ?? "missing"}, not ${want}`);
  }
  for (const line of LOG_LINES) if (!String(log).includes(line)) faults.push(`the log lacks "${line}"`);
  return faults.length
    ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the IWAD's lumps set their cvars, map UZDoom's names, skip removed ones and refuse the rest; the PWAD's is refused`, failed: 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  const values = {};
  for (const name of Object.keys(WANT)) values[name] = cvarValue(await cap.exec(c, name, { quietMs: 300 }), name);
  let log = "";
  try { log = fs.readFileSync(inst.log, "latin1"); } catch { /* [Doruk-Aksoy] A missing log fails on its lines. */ }
  return judgeDefcvars(label, values, log);
}

runScenarioIfMain(import.meta.url, () => ({ name: "defcvars", wad: buildDefcvarsPwad(), iwad: writeTemplateFile("defcvars-iwad", buildDefcvarsIwad()),
  maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
