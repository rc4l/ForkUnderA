// [rc4l] COMPLVL, compatmode's MBF21 presets and the reserved line flag (features/mbf21): exit 0 when a Doom-format line with bits 11 and 13 keeps its block-players flag exactly where UZDoom keeps it, in ours and, with --uzdoom, in UZDoom.
//
// usage:  node scenarios/mbfcompat.mjs [port] [--uzdoom]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, doomMapLumps, pk3 } from "../src/udmf.mjs";
import { compareEachLaunch, runScenarioIfMain, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [rc4l] MBF21's reserved bit (11) and block-players (13) in a Doom-format line, and block-players as both engines store it.
export const RESERVED = 0x800, BLOCK_PLAYERS_DOOM = 0x2000, BLOCK_PLAYERS = 0x4000;

// [rc4l] One room whose east wall carries the reserved bit and block-players.
export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, (edge) => ({ side: { texturemiddle: "STARTAN2" }, line: edge === "east" ? { doomflags: RESERVED | BLOCK_PLAYERS_DOOM } : {} }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  return m;
}

export const TEST_LINE = buildMap().lines.findIndex((l) => l.doomflags);

// [rc4l] Each case: its COMPLVL, whether the wad's MAPINFO defines MAP01, its compatmode, and whether the line keeps block-players.
export const CASES = [
  { name: "plain", kept: true },
  { name: "compatmode8", compatmode: 8, kept: false },
  { name: "complvl", complvl: "mbf21", define: true, kept: false },
  // [Doruk-Aksoy] COMPLVL reaches a map only the base MAPINFO defines as well, since uzdoom@a241ab97.
  { name: "complvl-basemap", complvl: "mbf21", kept: false },
];

// [rc4l] UZDoom's probe: a ZScript handler logging the test line's flags as the level loads.
export const PROBE = `version "4.10"\nclass ZxLineProbe : StaticEventHandler { override void WorldLoaded(WorldEvent e) { Console.Printf("zxline %d", level.lines[${TEST_LINE}].flags); } }\n`;

export function buildPk3(c, { probe = false } = {}) {
  const mapinfo = (probe ? 'GameInfo { AddEventHandlers = "ZxLineProbe" }\n' : "") + (c.define ? 'map MAP01 "Compat" { }\n' : "");
  return pk3([
    { name: "maps/MAP01.wad", data: wad(doomMapLumps("MAP01", buildMap())) },
    ...(c.complvl ? [{ name: "complvl.txt", data: c.complvl }] : []),
    ...(mapinfo ? [{ name: "mapinfo.txt", data: mapinfo }] : []),
    ...(probe ? [{ name: "zscript.txt", data: PROBE }] : []),
  ]);
}

// [rc4l] What is wrong with a case's line flags, or null when the flags were never read.
export function judgeFlags(c, flags) {
  if (flags == null) return `${c.name}: the test line's flags were never read`;
  const kept = (flags & BLOCK_PLAYERS) !== 0;
  return kept === c.kept ? null : `${c.name}: block-players ${kept ? "kept" : "dropped"}, UZDoom ${c.kept ? "keeps" : "drops"} it`;
}

// [rc4l] compatmode is set from the console and the map loaded again, since UZDoom's command line sets the cvar without its preset.
async function judgeLaunch(c, inst, label, caseInfo) {
  if (caseInfo.compatmode) {
    await cap.exec(c, `compatmode ${caseInfo.compatmode}`);
    await cap.exec(c, "map MAP01");
    await cap.waitInLevel(c);
    await cap.waitTics(c, 5);
  }
  const row = ((await c.rpc("world.linestate", { first: TEST_LINE, count: 1 }).catch(() => null))?.lines || [])[0];
  const fault = judgeFlags(caseInfo, row ? row.flags : null);
  return fault ? { line: `FAIL ${label}: ${fault}`, failed: 1 } : { line: `PASS ${label}: block-players ${caseInfo.kept ? "kept" : "dropped"} as in UZDoom`, failed: 0 };
}

// [rc4l] Each case launched with its own pk3 and compatmode, judged by the line's flags.
export async function compareCases(opts) {
  const lines = [];
  let failed = 0;
  for (const c of CASES) {
    const side = { name: c.name };
    const r = await compareEachLaunch({ ...opts, name: `mbfcompat-${c.name}`, wad: buildPk3(c), sides: [side], judgeLaunch: (cl, inst, label) => judgeLaunch(cl, inst, label, c) });
    lines.push(...r.lines);
    failed += r.failed;
  }
  return { lines, failed };
}

// [rc4l] The same cases in UZDoom, judged by the probe's log line.
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "mbfcompat-uz-")), run = runUzdoom } = {}) {
  const faults = CASES.map((c) => {
    const file = path.join(dir, `${c.name}.pk3`);
    fs.writeFileSync(file, buildPk3(c, { probe: true }));
    const chain = c.compatmode ? `wait 5;compatmode ${c.compatmode};wait 2;map MAP01;wait 5;quit` : "wait 5;quit";
    const lines = [...String(run({ pk3: file, map: "MAP01", chain, dir: path.join(dir, c.name), timeoutMs: 60000 })).matchAll(/zxline (-?\d+)/g)];
    // [rc4l] The last load's line, the one after the compatmode.
    return judgeFlags(c, lines.length ? Number(lines.at(-1)[1]) : null);
  }).filter(Boolean);
  return { line: faults.length ? `FAIL uzdoom: ${faults.join("; ")}` : `PASS uzdoom: all ${CASES.length} cases as expected`, failed: faults.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "mbfcompat", maps: ["MAP01"] }), compareCases);
}
