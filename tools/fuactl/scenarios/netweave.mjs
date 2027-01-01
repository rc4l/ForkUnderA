// [MGOOOOOO] A missile its own states steer is drawn on the way the server flies it: one that weaves from side to side (A_Weave, Hexen's serpent staff), one that weaves both ways (the Dark Bishop's) and one that speeds up; exit 0 when no client draws one off its way or in jerks.
//
// usage:  node scenarios/netweave.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { repliesEachTic } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [MGOOOOOO] How far off its way a missile may be drawn, in units, two and a half tics of its own step across it (3.1 at most here), which no record foretells, against the 16 of one drawn straight; and the least a step of one that only speeds up may be of the step before it.
const OFF = 8, JERK = 0.8, TICS = 170, LENGTH = 2048;
export const SHOTS = [
  { cls: "ZxWeave", what: "one that weaves", type: 30560, does: "A_Weave(3, 0, 1.0, 0)" },
  { cls: "ZxBishop", what: "one that weaves both ways", type: 30561, does: "A_BishopMissileWeave" },
  { cls: "ZxQuick", what: "one that speeds up", type: 30562, does: "A_ScaleVelocity(1.05)", steps: true },
];
const DECORATE = SHOTS.flatMap((s) => [
  `ACTOR ${s.cls} { Radius 6 Height 8 Speed 20 Damage 0 Projectile States { Spawn: BAL1 A 1 Bright ${s.does} | Loop | Death: BAL1 C 6 Bright | Stop } }`,
  `ACTOR ${s.cls}Gun ${s.type} { +NOGRAVITY +NOBLOCKMAP Radius 8 Height 16 States { Spawn: TNT1 A 35 | TNT1 A 105 A_CustomMissile("${s.cls}", 0, 0, 0, 2, 0) | Loop } }`,
]).join("\n").replaceAll(" | ", "\n");

export function buildWeavePk3() {
  const m = new UdmfMap();
  m.room(0, 0, LENGTH, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  SHOTS.forEach((s, k) => m.thing({ x: 64, y: 128 + 128 * k, height: 96, angle: 0, type: s.type }));
  m.thing({ x: LENGTH / 2, y: 640, angle: 270, type: 1 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: "decorate.txt", data: DECORATE }]);
}

// [MGOOOOOO] A missile's place across its way at `x`, from the rows of the server's own flights, which all go the same way; null past either end.
export function wayAt(rows, x) {
  let [lo, hi] = [null, null];
  for (const r of rows) {
    if (r.x <= x && (!lo || r.x > lo.x)) lo = r;
    if (r.x >= x && (!hi || r.x < hi.x)) hi = r;
  }
  if (!lo || !hi) return null;
  const t = hi.x === lo.x ? 0 : (x - lo.x) / (hi.x - lo.x);
  return { y: lo.y + (hi.y - lo.y) * t, z: lo.z + (hi.z - lo.z) * t };
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, me = set.clients[0], lines = [];
  await cap.waitTics(sc, 40);
  const read = async (c) => (await repliesEachTic(c, TICS, [["world.actors", { limit: 4000, all: true }]])).map(({ replies: [r] }) => r?.actors ?? []);
  const [theirs, mine] = await Promise.all([read(sc), read(me.c)]);
  const drawnAsMirror = mine.some((rows) => rows.some((r) => r.mirror));
  for (const s of SHOTS) {
    const server = theirs.flat().filter((r) => r.c === s.cls), drawn = mine.map((rows) => rows.find((r) => r.c === s.cls && !!r.mirror === drawnAsMirror)).filter(Boolean);
    if (process.env.ZX_CHANGES_LOG) console.log(`${label} ${s.cls}: ${drawn.map((r) => `${Math.round(r.x)}/${(r.y - 128 - 128 * SHOTS.indexOf(s)).toFixed(1)}`).join(" ")}`);
    if (s.steps) {
      let jerks = 0, last = null, worst = 1;
      for (let k = 1; k < drawn.length; ++k) {
        const step = drawn[k].x - drawn[k - 1].x;
        if (step > 0 && last !== null && drawn[k].x < LENGTH - 200) {
          worst = Math.min(worst, step / last);
          if (step < last * JERK) jerks++;
        }
        last = step > 0 ? step : null;
      }
      lines.push(`${jerks === 0 && drawn.length > 40 ? "PASS" : "FAIL"} ${label} ${s.what}: drawn for ${drawn.length} tics, ${jerks} of them pulled back, the shortest step ${worst.toFixed(2)} of the one before (${JERK} allowed)`);
      continue;
    }
    const off = drawn.map((r) => { const way = wayAt(server, r.x); return way ? Math.hypot(r.y - way.y, r.z - way.z) : 0; }), worst = Math.max(0, ...off), wide = Math.max(...server.map((r) => r.y)) - Math.min(...server.map((r) => r.y));
    lines.push(`${worst <= OFF && drawn.length > 60 && wide > 8 ? "PASS" : "FAIL"} ${label} ${s.what}: drawn for ${drawn.length} tics, ${worst.toFixed(1)} units off its way at the most (${OFF} allowed), ${off.filter((d) => d > OFF).length} tics past that; the way is ${wide.toFixed(0)} units wide`);
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const link = { players: 1, observers: 0, clientCvars: { vid_vsync: 0 } };
export const CONFIGS = [
  { name: "level2", ...link, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...link, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...link, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netweave", wad: buildWeavePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
