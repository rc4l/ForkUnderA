// [Doruk-Aksoy] What the smart chase leaves as it was: four sealed closets that empty through teleport lines at the plain chase's pace, a CHF_DONTMOVE turret that keeps its spot, and a statue that stands until a script gives it speed and then finds its way out of a cup (features/smart-chase).
//
// usage:  node scenarios/smartchaseleaves.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareCounter, MUTE } from "../src/template.mjs";

export const RUN_SCRIPT = 1;
// [Doruk-Aksoy] When the statue gets its speed, when the closets are counted, and when the statue must have arrived.
export const STATUE_TICS = 5 * 35, COUNT_AFTER_TICS = 40 * 35, STATUE_WALK_TICS = 40 * 35;
export const ARENA = 1536, CLOSET_X = 4096, SPACE = 768;
const SIZE = 512, HALF = SIZE / 2, IN_X = CLOSET_X - 256, PER_CLOSET = 30;
export const TID = { turret: 901, statue: 902 };
const APROP_SPEED = 1;

// [Doruk-Aksoy] Lines are measured from the closet's west edge and its middle, their front on the monsters' side; `to` is where the closet lands and `left` the most still inside at the count.
export const CLOSETS = [
  { name: "one", lines: [[64, HALF, 64, -HALF]], to: [1100, 500], left: 8 },
  { name: "several", lines: [[64, 160, 64, 32], [240, HALF - 48, 112, HALF - 48], [112, 48 - HALF, 240, 48 - HALF]], to: [1100, 1000], left: 10 },
  { name: "crowded", lines: [[64, HALF, 64, -HALF]], to: [1440, 2900], nook: true, left: 10 },
  { name: "joined", lines: [[64, HALF, 64, -HALF]], to: [1100, 1500], joined: true, left: 2 },
];
export const cvarOf = (name) => `zx_leaves_${name}`;
export const closetTag = (k) => 10 + k;
const landTid = (k) => 50 + k, monsterTid = (k) => 100 + k;
export const COUNTED = [...CLOSETS.map((c) => c.name), "turret", "statue"];

export function buildLeavesMap() {
  const m = new UdmfMap(), H = SPACE * CLOSETS.length, tex = { texturemiddle: "STARTAN2" };
  const lit = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const A = m.sector(lit);
  m.wall(0, 0, 0, H, A, tex); m.wall(0, H, ARENA, H, A, tex); m.wall(ARENA, 0, 0, 0, A, tex);
  let y = H;
  for (let k = CLOSETS.length - 1; k >= 0; k--) {
    const c = CLOSETS[k], yc = SPACE * k + SPACE / 2, y0 = yc - HALF, y1 = yc + HALF, x1 = CLOSET_X + SIZE, S = m.sector({ ...lit, id: closetTag(k) });
    if (c.joined) {
      // [Doruk-Aksoy] A corridor from the closet to the arena, which its monsters reach only over the teleport line.
      const C = m.sector(lit);
      m.wall(ARENA, y, ARENA, yc + 64, A, tex); m.opening(ARENA, yc + 64, ARENA, yc - 64, A, C);
      y = yc - 64;
      m.wall(ARENA, yc + 64, CLOSET_X, yc + 64, C, tex); m.wall(CLOSET_X, yc - 64, ARENA, yc - 64, C, tex);
      m.opening(CLOSET_X, yc + 64, CLOSET_X, yc - 64, C, S);
      m.wall(CLOSET_X, yc + 64, CLOSET_X, y1, S, tex); m.wall(CLOSET_X, y0, CLOSET_X, yc - 64, S, tex);
    } else m.wall(CLOSET_X, y0, CLOSET_X, y1, S, tex);
    m.wall(CLOSET_X, y1, x1, y1, S, tex); m.wall(x1, y1, x1, y0, S, tex); m.wall(x1, y0, CLOSET_X, y0, S, tex);
    // [Doruk-Aksoy] Walked north to south each has the monsters to its west, so the ends are swapped to face them.
    for (const [ax, ay, bx, by] of c.lines) m.opening(CLOSET_X + bx, yc + by, CLOSET_X + ax, yc + ay, S, S, {}, {},
      { special: SPECIAL.Teleport, arg0: landTid(k), monstercross: true, repeatspecial: true });
    for (let i = 0; i < PER_CLOSET; i++) m.thing({ x: CLOSET_X + 280 + (i % 5) * 44, y: yc - 220 + Math.floor(i / 5) * 88, angle: 0, type: THING.DoomImp, id: monsterTid(k) });
    m.thing({ x: c.to[0], y: c.to[1], angle: 180, type: THING.TeleportDest, id: landTid(k) });
    // [Doruk-Aksoy] Two walls that leave the landing spot one 64-unit way out, so the next arrival waits for the last to leave.
    if (c.nook) for (const [ax, ay, bx, by] of [[ARENA - 192, H - 256, ARENA - 192, H - 64], [ARENA - 192, H - 256, ARENA, H - 256]])
      m.opening(ax, ay, bx, by, A, A, {}, {}, { blocking: true });
  }
  m.wall(ARENA, y, ARENA, 0, A, tex);
  // [Doruk-Aksoy] The statue's cup, open away from the player.
  for (const [ax, ay, bx, by] of [[500, 2200, 500, 2500], [500, 2500, 800, 2500], [500, 2200, 800, 2200]]) m.opening(ax, ay, bx, by, A, A, {}, {}, { blocking: true });
  m.thing({ x: 560, y: 2350, angle: 0, type: 20902, id: TID.statue });
  m.thing({ x: 700, y: 200, angle: 0, type: 20901, id: TID.turret });
  m.thing({ x: 128, y: 2350, angle: 0, type: 1 });
  return m;
}

export const DECORATE = `Actor ZxStill
{
  Monster
  Health 100000
  Radius 20
  Height 56
  +FUA_SMARTCHASE
  +NOINFIGHTING
}
Actor ZxTurret : ZxStill 20901
{
  Speed 8
  States
  {
  Spawn:
    TROO A 10 A_Look
    Loop
  See:
    TROO AB 3 A_Chase("", "", CHF_DONTMOVE)
    Loop
  }
}
Actor ZxStatue : ZxStill 20902
{
  Speed 0
  States
  {
  Spawn:
    TROO A 10 A_Look
    Loop
  See:
    TROO AABBCCDD 3 A_Chase("", "")
    Loop
  }
}
`;

const setCVar = (index, value) => [PCD.PUSHNUMBER, index, ...value, PCD.CALLFUNC, 2, ACSF.SetCVar, PCD.DROP];
const at = (tid, pcd) => [PCD.PUSHNUMBER, tid, pcd];
const fixed = (units) => [PCD.PUSHNUMBER, units << 16];

// [Doruk-Aksoy] Wakes everything, counts the closets, then records whether the turret left its spot (1) and the statue failed to stand first or to arrive after (1).
export function leavesBehavior() {
  const count = CLOSETS.flatMap((_, k) => setCVar(k, [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, monsterTid(k), PCD.PUSHNUMBER, closetTag(k), PCD.THINGCOUNTSECTOR]));
  const n = CLOSETS.length;
  return acsScripts([{ open: false, number: RUN_SCRIPT, code: [
    ...callSpecial(SPECIAL.NoiseAlert, [0, 0]), ...CLOSETS.flatMap((_, k) => callSpecial(SPECIAL.NoiseAlert, [0, monsterTid(k)])),
    PCD.DELAYDIRECT, STATUE_TICS,
    ...setCVar(n + 1, [...at(TID.statue, PCD.GETACTORX), ...fixed(560), PCD.NE]),
    PCD.PUSHNUMBER, TID.statue, PCD.PUSHNUMBER, APROP_SPEED, ...fixed(8), PCD.SETACTORPROPERTY,
    PCD.DELAYDIRECT, COUNT_AFTER_TICS - STATUE_TICS, ...count,
    ...setCVar(n, [...at(TID.turret, PCD.GETACTORX), ...fixed(700), PCD.NE]),
    // [Doruk-Aksoy] It arrived when it is west of the cup.
    ...setCVar(n + 1, [...at(TID.statue, PCD.GETACTORX), ...fixed(480), PCD.GT]),
    PCD.TERMINATE] }], COUNTED.map(cvarOf));
}

export function buildLeavesWad() {
  const cvarinfo = COUNTED.map((name) => `server int ${cvarOf(name)} = -1;\n`).join("");
  return wad([...mapLumps("MAP01", buildLeavesMap(), { behavior: leavesBehavior() }), { name: "DECORATE", data: Buffer.from(DECORATE, "latin1") },
    { name: "CVARINFO", data: Buffer.from(cvarinfo, "latin1") }]);
}

const counter = (name, label, ceiling) => ({ command: cvarOf(name), label, pattern: `"${cvarOf(name)}" is "(-?\\d+)"`, ceiling, floor: 0 });
export const COUNTERS = [...CLOSETS.map((c) => counter(c.name, `${c.name} closet's monsters still inside after 40 s`, c.left)),
  counter("turret", "turret off its spot", 0), counter("statue", "statue not out of its cup after it got speed", 0)];
export const VANTAGES = [{ name: "arena", at: { x: 128, y: 2350, z: 0, angle: 0, pitch: 0 } }];
// [Doruk-Aksoy] Every monster follows the maps where it can, so a closet slower than before would show.
export const SIDES = [{ name: "leaves", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 2, i_timescale: 6 }, commands: ["notarget", `puke ${RUN_SCRIPT}`] }];

runScenarioIfMain(import.meta.url, () => ({ name: "smartchaseleaves", wad: buildLeavesWad(), maps: ["MAP01"], vantages: VANTAGES,
  counter: COUNTERS, sides: SIDES, holdTics: COUNT_AFTER_TICS + 70 }), compareCounter);
