// [Doruk-Aksoy] sv_accuratecrosshair (features/accurate-aim): a player's bullet, rail and missiles fired at walls, a floor, a monster, a ghost and point-blank; exit 0 when each flies through the very point the eye sees along its aim with the setting on, and each passes under or beside it, as Doom's do, with it off.
//
// usage:  node scenarios/accurateaim.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { trigger } from "../src/flipcases.mjs";
import { stepPausedTics } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] The room's far corner from its near one at the origin, and a player in its middle whose eye is 41 up.
export const ROOM = { x: 1024, y: 1024, z: 256 };
export const EYE = 41;
const MID = 512;
// [Doruk-Aksoy] How near a shot must pass the aimed point: the 8192-entry sine table turns no finer than half a unit across the room.
export const HIT = 0.5;
// [Doruk-Aksoy] How far any shot misses with the setting off: 5 units under the eye, less what the pitch takes.
export const MISS = 3;

// [Doruk-Aksoy] The box a target fills, this far east of the player, and the two that stand there: one a missile hits, one a +THRUGHOST missile flies through.
export const TARGET = { off: 200, radius: 20, height: 100 };
const target = (name, ednum, flags) => `\nActor ${name} ${ednum}\n{\n  Radius ${TARGET.radius}\n  Height ${TARGET.height}\n  Health 100000\n  +SOLID\n  +SHOOTABLE\n  +NOBLOOD\n${flags}  States\n  {\n  Spawn:\n    TNT1 A -1\n    Stop\n  }\n}\n`;

// [Doruk-Aksoy] What each item fires, its aim's turn from the view (positive left) and whether the ghost lets it by.
export const SHOTS = {
  ZXAimPuff: { item: "ZXAimBullet", turn: 0, puff: true },
  ZXAimRailPuff: { item: "ZXAimRail", turn: 0, puff: true, side: 8 },
  ZXAimShot: { item: "ZXAimMissile", turn: 0 },
  ZXAimShotSide: { item: "ZXAimMissileSide", turn: 0 },
  ZXAimShotTurned: { item: "ZXAimMissileTurned", turn: 11.25 },
};
const shot = (name) => `\nActor ${name}\n{\n  Projectile\n  Radius 2\n  Height 8\n  Speed 20\n  +THRUGHOST\n  States\n  {\n  Spawn:\n    TNT1 A -1\n    Stop\n  }\n}\n`;
const puff = (name) => `\nActor ${name}\n{\n  +NOINTERACTION\n  +ALWAYSPUFF\n  +PUFFONACTORS\n  +ALLOWTHRUFLAGS\n  +THRUGHOST\n  States\n  {\n  Spawn:\n    TNT1 A 35\n    Stop\n  }\n}\n`;
export const DECORATE = [
  target("ZXAimTarget", 20331, ""), target("ZXAimGhost", 20332, "  +GHOST\n"),
  puff("ZXAimPuff"), puff("ZXAimRailPuff"), shot("ZXAimShot"), shot("ZXAimShotSide"), shot("ZXAimShotTurned"),
  trigger("ZXAimBullet", 'A_FireBullets(0, 0, 1, 1, "ZXAimPuff", FBF_NORANDOMPUFFZ|FBF_NOFLASH)'),
  trigger("ZXAimRail", 'A_RailAttack(1, 8, 0, "none", "none", RGF_SILENT|RGF_NORANDOMPUFFZ|RGF_NOPIERCING, 0, "ZXAimRailPuff")'),
  trigger("ZXAimMissile", 'A_FireCustomMissile("ZXAimShot", 0, 0)'),
  trigger("ZXAimMissileSide", 'A_FireCustomMissile("ZXAimShotSide", 0, 0, 10, 6)'),
  trigger("ZXAimMissileTurned", 'A_FireProjectile("ZXAimShotTurned", 11.25, 0, -8, 0, FPF_AIMATANGLE)'),
].join("");

// [Doruk-Aksoy] Each map's stand: nothing between the player and the walls, a monster, or a ghost.
export const MAPS = { MAP01: null, MAP02: 20331, MAP03: 20332 };
// [Doruk-Aksoy] The views fired along, every quadrant and both axes; near is a wall closer than the 64-unit cutoff, where a shot only has to go forward.
export const VIEWS = {
  MAP01: [
    { name: "east", angle: 0, pitch: 0 }, { name: "north", angle: 90, pitch: 0 }, { name: "south-west, up", angle: 236.25, pitch: -11.25 },
    { name: "north-west, at the floor", angle: 146.25, pitch: 11.25 }, { name: "south, up", angle: 270, pitch: -5.625 },
    { name: "into a wall", angle: 0, pitch: 0, x: ROOM.x - 40, near: true },
  ],
  MAP02: [{ name: "at a monster", angle: 0, pitch: 0 }],
  MAP03: [{ name: "through a ghost", angle: 0, pitch: 0 }],
};

export function buildAccurateAimPk3() {
  const lump = (map) => {
    const m = new UdmfMap();
    m.room(0, 0, ROOM.x, ROOM.y, { heightfloor: 0, heightceiling: ROOM.z, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
    m.thing({ x: MID, y: MID, angle: 0, type: 1 });
    if (MAPS[map]) m.thing({ x: MID + TARGET.off, y: MID, angle: 180, type: MAPS[map] });
    return wad(mapLumps(map, m));
  };
  return pk3([...Object.keys(MAPS).map((map) => ({ name: `maps/${map}.wad`, data: lump(map) })), { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: Object.keys(MAPS).map((map) => `map ${map} "Aim"\n{\n}\n`).join("") }]);
}

const rad = (deg) => (deg * Math.PI) / 180;
export const direction = (angle, pitch) => [Math.cos(rad(pitch)) * Math.cos(rad(angle)), Math.cos(rad(pitch)) * Math.sin(rad(angle)), -Math.sin(rad(pitch))];

// [Doruk-Aksoy] How far along a ray from inside the room its walls, floor or ceiling are.
export function roomDistance(from, dir) {
  return Math.min(...["x", "y", "z"].map((k, i) => (dir[i] > 1e-9 ? (ROOM[k] - from[i]) / dir[i] : dir[i] < -1e-9 ? -from[i] / dir[i] : Infinity)));
}

// [Doruk-Aksoy] Where a target's near face cuts the ray, Infinity when the ray misses its box.
export function targetDistance(from, dir) {
  const along = (MID + TARGET.off - TARGET.radius - from[0]) / dir[0];
  if (!(along > 0)) return Infinity;
  const y = from[1] + dir[1] * along, z = from[2] + dir[2] * along;
  return Math.abs(y - MID) <= TARGET.radius && z >= 0 && z <= TARGET.height ? along : Infinity;
}

// [Doruk-Aksoy] The point the eye sees along a shot's aim.
export function aimedPoint(view, turn, solid) {
  const from = [view.x ?? MID, MID, EYE], dir = direction(view.angle + turn, view.pitch);
  const d = Math.min(roomDistance(from, dir), solid ? targetDistance(from, dir) : Infinity);
  return from.map((v, i) => v + dir[i] * d);
}

// [Doruk-Aksoy] How far a line through a point passes from another.
export function lineMiss(at, dir, point) {
  const len = Math.hypot(...dir), to = point.map((v, i) => v - at[i]);
  const along = to.reduce((s, v, i) => s + (v * dir[i]) / len, 0);
  return Math.sqrt(Math.max(0, to.reduce((s, v) => s + v * v, 0) - along * along));
}

// [Doruk-Aksoy] Where a hitscan leaves from: a bullet from the eye with the setting on, a rail always from its muzzle 5 under it and to the right.
export function hitscanStart(cls, view, on) {
  const side = SHOTS[cls].side ?? 0, a = rad(view.angle);
  return [(view.x ?? MID) + side * Math.sin(a), MID - side * Math.cos(a), on && !side ? EYE : EYE - 5];
}

// [Doruk-Aksoy] How far a shot's flight passes from its aimed point: a missile's from its middle, a hitscan's from where it left to its puff, which stands short of the surface.
export function shotMiss(row, cls, view, { solid, on }) {
  const { turn, puff: isPuff } = SHOTS[cls];
  const point = aimedPoint(view, turn, solid), at = [row.x, row.y, row.z];
  if (isPuff) return lineMiss(at, hitscanStart(cls, view, on).map((v, i) => at[i] - v), point);
  return lineMiss([row.x, row.y, row.z + row.hgt / 2], [row.vx, row.vy, row.vz], point);
}

// [Doruk-Aksoy] How far short of its aimed point a puff may stand, drawn back off what it hit.
export const PUFF_BACK = 12;

// [Doruk-Aksoy] What is wrong with one view's shots, by class, for a launch with the setting on or off.
export function judgeView(rows, view, { on, solid }) {
  const faults = [];
  for (const cls of Object.keys(SHOTS)) {
    const row = rows[cls];
    if (!row) { faults.push(`${view.name}: no ${cls}`); continue; }
    if (view.near) {
      const d = direction(view.angle, view.pitch);
      if (!SHOTS[cls].puff && !(row.vx * d[0] + row.vy * d[1] + row.vz * d[2] > 0.9 * Math.hypot(row.vx, row.vy, row.vz))) faults.push(`${view.name}: ${cls} flew off sideways (${row.vx}, ${row.vy}, ${row.vz})`);
      continue;
    }
    const miss = shotMiss(row, cls, view, { solid, on });
    const short = SHOTS[cls].puff ? Math.hypot(...aimedPoint(view, SHOTS[cls].turn, solid).map((v, i) => v - [row.x, row.y, row.z][i])) : 0;
    if (on && short > PUFF_BACK) faults.push(`${view.name}: ${cls} stands ${short.toFixed(2)} from what the eye sees, over ${PUFF_BACK}`);
    if (on ? miss > HIT : miss < MISS) faults.push(`${view.name}: ${cls} passes ${miss.toFixed(2)} from the crosshair's point, ${on ? `over ${HIT}` : `under Doom's ${MISS}`}`);
  }
  return faults;
}

const actors = async (c) => (await c.rpc("world.actors", { all: true }))?.actors || [];
const INPUT_SETTLE_MS = 120, MAX_FIRE_TICS = 4;

// [Doruk-Aksoy] Each item given while paused from one stand, stepped until its shot shows.
async function fireAll(c, view) {
  await c.rpc("player.setpos", { x: view.x ?? MID, y: MID, angle: view.angle, pitch: view.pitch });
  await cap.waitTics(c, 3);
  await c.rpc("sim.pause", {});
  const rows = {};
  try {
    for (const [cls, { item }] of Object.entries(SHOTS)) {
      const old = new Set((await actors(c)).filter((r) => r.c === cls).map((r) => `${r.x},${r.y},${r.z}`));
      await cap.exec(c, `give ${item}`, { quietMs: 30 });
      await cap.sleep(INPUT_SETTLE_MS);
      for (let tics = 1; tics <= MAX_FIRE_TICS && !rows[cls]; tics++) {
        await stepPausedTics(c, 1);
        rows[cls] = (await actors(c)).find((r) => r.c === cls && !old.has(`${r.x},${r.y},${r.z}`) && (SHOTS[cls].puff || r.vx || r.vy || r.vz || view.near));
      }
    }
  } finally {
    await c.rpc("sim.resume", {}).catch(() => {});
  }
  // [Doruk-Aksoy] Every missile reaches a wall and every puff fades before the next view.
  await cap.waitTics(c, 45);
  return rows;
}

// [Doruk-Aksoy] Autoaim would turn a shot at the monster off the view.
export const NO_AUTOAIM = { sv_noautoaim: 1, autoaim: 0 };
export const SIDES = [
  { name: "on", launchCvars: { ...MUTE, ...NO_AUTOAIM, sv_accuratecrosshair: 1 } },
  { name: "off", launchCvars: { ...MUTE, ...NO_AUTOAIM, sv_accuratecrosshair: 0 } },
];

export async function judgeLaunch(c, inst, label, { side }) {
  const on = side.name === "on", map = label.split(" ")[0];
  const faults = [];
  await cap.waitTics(c, 35);
  for (const view of VIEWS[map]) faults.push(...judgeView(await fireAll(c, view), view, { on, solid: map === "MAP02" }));
  if (faults.length) return { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 };
  return { line: `PASS ${label}: ${VIEWS[map].length} views' bullet, rail and missiles ${on ? `land within ${HIT} of the crosshair's point` : "pass beside it as Doom's do"}`, failed: 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "accurateaim", wad: buildAccurateAimPk3(), maps: Object.keys(MAPS), sides: SIDES, judgeLaunch }), compareEachLaunch);
