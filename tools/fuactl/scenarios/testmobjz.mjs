// [rc4l] P_TestMobjZ's missile rules (features/testmobjz): exit 0 when a +CANPASS missile dropped onto a solid post and onto a +NONSHOOTABLE one ends where UZDoom's does, in ours and, with --uzdoom, in UZDoom.
//
// usage:  node scenarios/testmobjz.mjs [port] [--uzdoom]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { compareEachLaunch, runScenarioIfMain, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

export const POST_HEIGHT = 64, DROP_HEIGHT = 160;
// [rc4l] The two posts, each with a dropper above it, by x; UZDoom's missile comes to rest unexploded on the solid one and falls past the non-shootable one.
export const POSTS = [
  { name: "solid", x: 512, ednum: 30003, ends: "unexploded" },
  { name: "nonshootable", x: 768, ednum: 30002, ends: "floor" },
];
export const DROPPER = 30001;

// [rc4l] A falling +CANPASS missile that leaves a marker where it explodes, and the two posts.
export const DECORATE = `actor ZxMark
{
  +NOGRAVITY
  +NOBLOCKMAP
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}
actor ZxDropper ${DROPPER}
{
  Projectile
  -NOGRAVITY
  +CANPASS
  Radius 8
  Height 8
  Speed 0
  Damage 0
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  Death:
    TNT1 A 0 A_SpawnItemEx("ZxMark", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)
    TNT1 A 1
    Stop
  }
}
actor ZxPost ${POSTS[0].ednum}
{
  +SOLID
  Radius 16
  Height ${POST_HEIGHT}
  States
  {
  Spawn:
    COLU A -1
    Stop
  }
}
actor ZxGhostPost : ZxPost ${POSTS[1].ednum}
{
  +NONSHOOTABLE
}
`;

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 256, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  for (const p of POSTS) {
    m.thing({ x: p.x, y: 128, angle: 0, type: p.ednum });
    m.thing({ x: p.x, y: 128, height: DROP_HEIGHT, angle: 0, type: DROPPER });
  }
  return m;
}

// [rc4l] UZDoom's probe: each marker's place, and each dropper still flying, once they have all fallen.
export const PROBE_TIC = 105;
export const PROBE = `version "4.10"
class ZxTestMobjZProbe : StaticEventHandler
{
	override void WorldTick()
	{
		if (level.maptime != ${PROBE_TIC}) return;
		let it = ThinkerIterator.Create("Actor");
		Actor a;
		while (a = Actor(it.Next()))
		{
			if (a is "ZxMark") Console.Printf("zxthing ZxMark %d %d", int(a.pos.x), int(a.pos.z));
			else if (a is "ZxDropper") Console.Printf("zxthing ZxDropper %d %d", int(a.pos.x), int(a.pos.z));
		}
	}
}
`;

export function buildPk3({ probe = false } = {}) {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
    { name: "decorate.txt", data: DECORATE },
    ...(probe ? [{ name: "mapinfo.txt", data: 'GameInfo { AddEventHandlers = "ZxTestMobjZProbe" }\n' }, { name: "zscript.txt", data: PROBE }] : []),
  ]);
}

// [rc4l] Where each post's dropper ended: on the floor or the post (by its marker's height), or still above it unexploded.
export function endings(things) {
  return Object.fromEntries(POSTS.map((p) => {
    const at = things.filter((t) => Math.abs(t.x - p.x) < 1);
    const mark = at.find((t) => t.c === "ZxMark");
    if (mark) return [p.name, mark.z < POST_HEIGHT / 2 ? "floor" : "post"];
    return [p.name, at.some((t) => t.c === "ZxDropper") ? "unexploded" : "gone"];
  }));
}

export function judge(label, ends) {
  const faults = POSTS.filter((p) => ends[p.name] !== p.ends).map((p) => `the missile over the ${p.name} post ended ${ends[p.name]}, UZDoom's ${p.ends}`);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: both missiles end as in UZDoom`, failed: 0 };
}

export function compareCases(opts) {
  return compareEachLaunch({ ...opts, name: "testmobjz", wad: buildPk3(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch: async (c, inst, label) => {
    await cap.waitTics(c, 90);
    const actors = (await c.rpc("world.actors", { limit: 100000 }))?.actors || [];
    return judge(label, endings(actors));
  } });
}

// [rc4l] The probe's lines as world.actors rows.
export function readProbe(log) {
  return [...String(log).matchAll(/zxthing (\w+) (-?\d+) (-?\d+)/g)].map((m) => ({ c: m[1], x: Number(m[2]), z: Number(m[3]) }));
}

export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "testmobjz-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "testmobjz.pk3");
  fs.writeFileSync(file, buildPk3({ probe: true }));
  const things = readProbe(run({ pk3: file, map: "MAP01", chain: `wait ${PROBE_TIC + 20};quit`, dir: path.join(dir, "run"), timeoutMs: 60000 }));
  return judge("uzdoom", endings(things));
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "testmobjz", maps: ["MAP01"] }), compareCases);
}
