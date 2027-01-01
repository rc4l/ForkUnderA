// [MGOOOOOO] What a client shows of short-lived things where packets are lost: each shot and flash once. The command that spawns one is sent again when it is lost, and comes after the snapshots have drawn the thing and taken it away. Exit 0
// when no client shows a body of a thing whose drawn one has left.
//
// usage:  node scenarios/netlatecopy.mjs [port] [--config level2loss|level2lag|level2|snap3loss]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, repliesEachTic } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

const TURRET_ED = 14341, TURRET = 7;
export const SHOTS = 60, GAP = 6;
export const DECORATE = `ACTOR ZxFlash
{
  +NOINTERACTION
  States
  {
  Spawn:
    BAL2 AB 4 Bright
    Stop
  }
}
ACTOR ZxShot
{
  Radius 4
  Height 8
  Speed 16
  Projectile
  States
  {
  Spawn:
    BAL1 AB 2 Bright
    Loop
  Death:
    BAL1 CDE 4 Bright
    Stop
  }
}
ACTOR ZxTurret ${TURRET_ED}
{
  +NOGRAVITY
  States
  {
  Spawn:
    SKUL A -1
    Stop
  Go:
${Array.from({ length: SHOTS }, () => `    SKUL B 0 A_SpawnItemEx("ZxFlash", 0, 64, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)\n    SKUL B ${GAP} A_CustomMissile("ZxShot", 32, 0, 0, CMF_AIMDIRECTION)`).join("\n")}
    SKUL A -1
    Stop
  }
}
`;

export function buildLateCopyPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const type of [1, 2, 3, 4]) m.thing({ x: 200 + 128 * type, y: 256, angle: 90, type });
  // [MGOOOOOO] Its shots meet the wall after five tics.
  m.thing({ x: 928, y: 600, height: 32, angle: 0, type: TURRET_ED, id: TURRET });
  const go = [PCD.PUSHNUMBER, TURRET, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE];
  return pk3([{ name: "DECORATE", data: DECORATE }, { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([{ number: 1, type: SCRIPT.CLOSED, code: go }], ["Go"]) })) }]);
}

// [MGOOOOOO] The things of a class a client read over some tics, those it showed again after their drawn body had left, and the most tics and units from the turret one of those was seen.
export function phantoms(reads, cls) {
  const drawn = new Map(), again = new Map();
  for (const { tic, replies: [r] } of reads) {
    const rows = (r?.actors || []).filter((a) => a.c === cls), here = new Set(rows.filter((a) => a.mirror).map((a) => a.netid));
    for (const n of here) drawn.set(n, tic);
    for (const a of rows) if (!a.mirror && !here.has(a.netid) && drawn.has(a.netid)) {
      const p = again.get(a.netid) || { from: tic, tics: 0, far: 0 };
      again.set(a.netid, { from: p.from, tics: p.tics + 1, far: Math.max(p.far, Math.abs(a.x - 928)) });
    }
  }
  const all = [...again.values()];
  if (process.env.ZX_CHANGES_LOG) for (const [n, p] of again) console.log(`${cls} ${n}: drawn to ${drawn.get(n)}, again from ${p.from}, ${p.tics} tics`);
  return { seen: new Set([...drawn.keys(), ...again.keys()]).size, again: all.length, tics: Math.max(0, ...all.map((p) => p.tics)), far: Math.round(Math.max(0, ...all.map((p) => p.far))) };
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [];
  await cap.waitTics(sc, 105);
  await cap.exec(sc, "puke 1", { quietMs: 20 });
  const reads = await Promise.all(set.clients.map((m) => repliesEachTic(m.c, SHOTS * GAP + 105, [["world.actors", { all: true, mirrors: true, limit: 512 }]])));
  set.clients.forEach((m, i) => {
    for (const cls of ["ZxShot", "ZxFlash"]) {
      const { seen, again, tics, far } = phantoms(reads[i], cls);
      lines.push(`${again === 0 ? "PASS" : "FAIL"} ${label} ${who(m)} saw ${seen} ${cls} by its drawn body and ${again} of them a second time, for ${tics} tics and ${far} units at most`);
    }
  });
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

// [MGOOOOOO] Not the old netcode, which has no drawn body beside the copy.
const seats = { players: 2, observers: 0 }, level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "level2loss", ...seats, loss: "0,20", serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "level2lag", ...seats, lag: "0,100", loss: "0,5", serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "level2", ...seats, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "snap3loss", ...seats, loss: "0,20", serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netlatecopy", wad: buildLateCopyPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
