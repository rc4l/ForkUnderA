// [Doruk-Aksoy] N-1, the reference rule (features/net-snapshot, features/actor-refs): exit 0 when a routed cosmetic copy a server script took a reference
// to, by FUA_NEWREF or by fua_LastSpawned before its flush, takes a NetID and so carries the script's later alpha changes to every client, while a
// copy spawned the same way that no script referenced stays routed, a client's own copy with no NetID; a FUA_TEMPREF copy stays routed too, with the
// alpha its script set in the spawn's tic, unless the script stored data on it, which makes the reference last.
//
// usage:  node scenarios/netcosref.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

export const FX_CLASS = "ZxRefFx";
export const NEWREF = -2147483648, TEMPREF = -2146959360;
const LAST_SPAWNED = 24147, APROP_ALPHA = 3;
export const SET_ACTOR_DATA = 24032;
export const STEPS = 10, ALPHA_STEP = 0.05;
export const FINAL_ALPHA = 1 - STEPS * ALPHA_STEP;
export const TEMP_ALPHA = 0.25;
// [Doruk-Aksoy] One spawn a column: by FUA_NEWREF, read back by fua_LastSpawned, never referenced, by FUA_TEMPREF, and by FUA_TEMPREF then given data.
export const COLUMN = { newRef: 384, lastSpawned: 512, unread: 640, temp: 768, tempKept: 896 };
const fixed = (v) => Math.round(v * 65536);

// [Doruk-Aksoy] +NONETID with no actions, so the cosmetic route classes it inert (row 3), which the reference rule may promote.
export const DECORATE = `actor ${FX_CLASS}\n{\n  +NONETID\n  +NOINTERACTION\n  +NOGRAVITY\n  RenderStyle Translucent\n  Alpha 1.0\n  States\n  {\n  Spawn:\n    BAL1 A -1\n    Stop\n  }\n}\n`;

const spawnAt = (x, newtid) => callFunc(ACSF.SpawnForced, [0, fixed(x), fixed(768), fixed(32), newtid, 0]);
const setAlpha = (g, a) => [PCD.PUSHGLOBALVAR, g, PCD.PUSHNUMBER, APROP_ALPHA, PCD.PUSHNUMBER, fixed(a), PCD.SETACTORPROPERTY];

// [Doruk-Aksoy] Script 1: the five spawns, the references kept in globals 0 to 3, then the lasting ones' alpha stepped down once a tic.
export const SCRIPT = [
  ...spawnAt(COLUMN.newRef, NEWREF), PCD.ASSIGNGLOBALVAR, 0,
  ...spawnAt(COLUMN.lastSpawned, 0), PCD.DROP, ...callFunc(LAST_SPAWNED, []), PCD.ASSIGNGLOBALVAR, 1,
  ...spawnAt(COLUMN.unread, 0), PCD.DROP,
  ...spawnAt(COLUMN.temp, TEMPREF), PCD.ASSIGNGLOBALVAR, 2, ...setAlpha(2, TEMP_ALPHA),
  ...spawnAt(COLUMN.tempKept, TEMPREF), PCD.ASSIGNGLOBALVAR, 3, ...callFunc(SET_ACTOR_DATA, [[PCD.PUSHGLOBALVAR, 3], 1, 1]), PCD.DROP,
  ...Array.from({ length: STEPS }, (_, k) => [PCD.DELAYDIRECT, 1, ...[0, 1, 3].flatMap((g) => setAlpha(g, 1 - (k + 1) * ALPHA_STEP))]).flat(),
  PCD.TERMINATE,
];

export function buildCosRefPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 256], [2, 512], [3, 768]]) m.thing({ x, y: 256, angle: 90, type });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code: SCRIPT, open: false, number: 1 }], [FX_CLASS, "zx_key"]) })) },
    { name: "DECORATE", data: DECORATE },
  ]);
}

// [Doruk-Aksoy] What is wrong with one client's copies: each column holds one, a referenced one with a NetID at the script's last alpha, the unread one and the temporary one with none, that one at the alpha of its spawn's tic.
export function judgeCopies(actors) {
  const fx = (actors || []).filter((a) => a.c === FX_CLASS);
  const faults = [];
  for (const [name, x] of Object.entries(COLUMN)) {
    const here = fx.filter((a) => Math.abs(a.x - x) < 1);
    if (here.length !== 1) { faults.push(`${here.length} ${name} copies, not 1`); continue; }
    const [a] = here;
    if (name === "unread") {
      if (a.netid !== 0) faults.push(`the unread copy took NetID ${a.netid}, not none`);
    } else if (name === "temp") {
      if (a.netid !== 0 || Math.abs(a.alpha - TEMP_ALPHA) > 0.01) faults.push(`the temp copy has NetID ${a.netid} and alpha ${a.alpha}, not none and ${TEMP_ALPHA}`);
    } else if (!(a.netid > 0) || Math.abs(a.alpha - FINAL_ALPHA) > 0.01) {
      faults.push(`the ${name} copy has NetID ${a.netid} and alpha ${a.alpha}, not a NetID and ${FINAL_ALPHA}`);
    }
  }
  return faults;
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics } = deps;
  await waitTics(set.server.c, 35);
  await exec(set.server.c, "puke 1", { quietMs: 40 });
  await waitTics(set.server.c, STEPS + 25);
  const lines = [];
  let failed = 0;
  for (const inst of set.clients) {
    const res = await inst.c.rpc("world.actors", { all: true });
    const r = result(`${label} ${inst.role} player ${inst.player}`, judgeCopies(res && res.actors),
      "the referenced copies took NetIDs and the script's alpha, the unread and temporary ones stayed routed");
    lines.push(r.line);
    failed += r.failed;
  }
  return { lines, failed };
}

export const CONFIGS = [
  ...onSnapshots([{ name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } }]),
];

runScenarioIfMain(import.meta.url, () => ({ name: "netcosref", wad: buildCosRefPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
