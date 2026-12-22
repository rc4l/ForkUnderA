// [MGOOOOOO] A reversed player's body (features/reverse-gravity) where its size or its hit shape differs from the plain one: shot, hitscanned, traced, aimed at and blasted with a hit height lower and taller than it, crouched, morphed, reloaded and killed with darts and drills stuck to it, each case played upright on MAP01 and reversed on its mirror about height 0 (MAP02): exit 0 when every case measures the same once its heights are mirrored back.
//
// usage:  node scenarios/reversegravitybody.mjs [port]   (ZX_BODY_CASES=<pattern> plays the cases it matches)
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { PCD, ACSF, acsScripts, callFunc, callSpecial } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { FN, KIND, ACT, FQ } from "./acstraces.mjs";
import { ensureCheat, CHEATS } from "../src/play.mjs";

const ONE = 65536;
const fx = (v) => Math.round(v * ONE);
const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
const call = (number, ...args) => [...callFunc(number, args), PCD.DROP];
const APROP = { Health: 0, Height: 35, HitRadius: 50, HitHeight: 51, HitSides: 62 };
const WALL = { texturemiddle: "STARTAN2" };
const ROOM = { x: 512, height: 256 };
const SLAB = { x0: 256, y0: 256, x1: 384, y1: 384, lo: 96, hi: 128, tag: 6 };
const BODY = 56;
const HP = 10000;
// [MGOOOOOO] A death slides its corpse up to a third of a unit further from one run to the next, upright too.
const SLIDE = 1;
const MARK = "zxcase ";
const TID = 100;
const SHOT_H = 8;
const ACSF_SETACTIVATOR = 12, ACSF_SETPOINTER = 38, TRACER_SIZE = 24062;
const AAPTR_TARGET = 2, AAPTR_PLAYER1 = 64;
const TRACER = 0;
// [MGOOOOOO] A spot fires its LineAttack this far over its own z: half its height and 8.
const SPOT_RISE = 16;

// [MGOOOOOO] The tid a case's k-th actor takes.
const T = (k) => TID + k;
const STRINGS = [MARK, " ", "", "None", "ZXPuff", "ZXShort", "ZXShot", "ZXRip", "ZXDart", "ZXSpot", "ZXGunner", "ZXBomb", "ZXDrillUp", "ZXStickyDrillUp"];
const S = (name) => {
  const i = STRINGS.indexOf(name);
  if (i < 0) throw new Error(`no string ${name}`);
  return i;
};

// [MGOOOOOO] Words made for one side: a box's z and a vertical speed as they are upright, or mirrored about height 0.
export function side(mirrored) {
  const box = (z, h) => (mirrored ? -z - h : z);
  const up = (vz) => (mirrored ? -vz : vz);
  const prop = (what, value) => [...push(0, APROP[what], value), PCD.SETACTORPROPERTY];
  const spawn = (k, cls, x, y, z, h, [vx, vy, vz] = [0, 0, 0]) => [
    ...callFunc(ACSF.SpawnForced, [S(cls), fx(x), fx(y), fx(box(z, h)), T(k), 0]), PCD.DROP,
    ...callFunc(ACSF.SetActorVelocity, [T(k), fx(vx), fx(vy), fx(up(vz)), 0, 0]), PCD.DROP];
  const place = (x, y, feet) => [...push(0, fx(x), fx(y), fx(box(feet, BODY)), 0), PCD.SETACTORPOSITION, PCD.DROP,
    ...callFunc(ACSF.SetActorVelocity, [0, 0, 0, 0, 0, 0]), PCD.DROP];
  const shove = (vx, vz) => [...callFunc(ACSF.SetActorVelocity, [0, fx(vx), 0, fx(up(vz)), 0, 0]), PCD.DROP];
  const shoot = (k, damage) => [...callFunc(ACSF.LineAttack, [T(k), ONE / 2, 0, damage, S("ZXPuff"), S("None"), fx(400), 0, 0]), PCD.DROP];
  const morph = [...push(0, S("ZXShort"), S(""), 0, 0, S(""), S("")), PCD.MORPHACTOR, PCD.DROP];
  const unmorph = [...push(0, 1), PCD.UNMORPHACTOR, PCD.DROP];
  return { height: (h) => (mirrored ? -h : h), prop, spawn, place, shove, shoot, morph, unmorph };
}

// [MGOOOOOO] What a step measures: [name, its words, how a reversed one reads turned back upright, how to show it, how far apart the two may be if not TOLERANCE].
const read = {
  lost: () => ["damage", [...push(0, APROP.Health), PCD.GETACTORPROPERTY], (v) => v, (v) => HP - v],
  x: (k) => [`x${k}`, [...push(T(k)), PCD.GETACTORX], (v) => v, (v) => v / ONE],
  z: (k, h = SHOT_H) => [`height${k}`, [...push(T(k)), PCD.GETACTORZ], (v) => -v - fx(h), (v) => v / ONE],
  feet: (h = BODY) => ["feet", [...push(0), PCD.GETACTORZ], (v) => -v - fx(h), (v) => v / ONE],
  rise: () => ["player vz", callFunc(ACSF.GetActorVelZ, [0]), (v) => -v, (v) => v / ONE],
  met: (h, side) => [`traced at ${h}`, thickTrace(side.height(h)), (v) => v, (v) => v],
  tall: () => ["player height", [...push(0, APROP.Height), PCD.GETACTORPROPERTY], (v) => v, (v) => v / ONE],
};

// [MGOOOOOO] A trace 8 wide and 2 up and down along a line 20 beside the player's middle, 4 off its box, leaving how many shootable actors it met.
function thickTrace(z) {
  const t = [PCD.PUSHGLOBALVAR, TRACER];
  return [...call(FN.TracerClear, t), ...call(TRACER_SIZE, t, fx(8), fx(2)), ...call(FN.TraceRule, t, KIND.ACTOR, ACT.RECORD, FQ.SHOOTABLE), ...call(FN.TraceRule, t, KIND.ACTOR, ACT.SKIP), ...call(FN.TraceRule, t, KIND.ANY, ACT.STOP),
    ...callFunc(FN.Trace, [t, fx(200), fx(20), fx(z), fx(-1), 0, 0, fx(400)])];
}
const TRACED = [6, 24, 36, 50];

const HEIGHTS = [2, 10, 18, 26, 34, 42, 50, 62, 78, 90];
// [MGOOOOOO] Shots flying west at the player's middle, one at each of these heights over their ground.
const volley = (s, cls, heights = HEIGHTS) => heights.flatMap((h, k) => s.spawn(k, cls, 200, 0, h, SHOT_H, [-16, 0, 0]));
const SHOTS = [10, 24, 34, 50, 64, 90];
const scans = (s) => [...SHOTS.flatMap((h, k) => s.spawn(k, "ZXSpot", 200, 0, h - SPOT_RISE, 2 * SPOT_RISE)), PCD.DELAYDIRECT, 1, ...SHOTS.flatMap((_, k) => s.shoot(k, 10 * 2 ** k))];
// [MGOOOOOO] A path heading 45 degrees that passes off units from the player's middle.
const passing = (off, back = 200) => [-off * Math.SQRT1_2 - back * Math.SQRT1_2, off * Math.SQRT1_2 - back * Math.SQRT1_2];
const DIAG = [16 * Math.SQRT1_2, 16 * Math.SQRT1_2, 0];
// [MGOOOOOO] A gunner without a view of its own fires level with 40 over the ground, aimed by the game at the player's middle.
const gunner = (s) => [...s.spawn(0, "ZXGunner", 200, 0, 40 - SPOT_RISE, 2 * SPOT_RISE), ...call(ACSF_SETACTIVATOR, T(0), 0), ...call(ACSF_SETPOINTER, AAPTR_TARGET, 0, AAPTR_PLAYER1)];
const stuckDart = { run: (s) => s.spawn(0, "ZXDart", 100, 0, 12, SHOT_H, [-16, 0, 0]), wait: 12, reads: [read.tall(), read.z(0)] };
const crouch = { console: "+crouch", tics: 25 }, stand = { console: "-crouch", tics: 25 };
const look = (...reads) => ({ run: () => [], wait: 1, reads });

// [MGOOOOOO] Each case's steps: words run, then wait tics, then what is read; a console line and a wait; a save loaded back; or the one actor of a class looked at. A control reads the same reversed on an engine that counts hit heights from the head.
export const ALL_CASES = {
  "control: shots at the plain body": [{ run: (s) => volley(s, "ZXShot"), wait: 20, reads: [read.lost(), ...HEIGHTS.map((_, k) => read.x(k))] }],
  "control: hitscans at the plain body": [{ run: scans, wait: 2, reads: [read.lost()] }],
  "control: a polygon body passed and struck": [{ run: (s) => [...s.prop("HitRadius", fx(16)), ...s.prop("HitSides", 8),
    ...s.spawn(0, "ZXShot", ...passing(24), 20, SHOT_H, DIAG), ...s.spawn(1, "ZXShot", ...passing(-18), 20, SHOT_H, DIAG)], wait: 24, reads: [read.lost(), read.x(0), read.x(1)] }],
  "control: rippers through the plain body": [{ run: (s) => volley(s, "ZXRip"), wait: 30, reads: [read.lost()] }],
  "control: a blast mirrored as a point": [{ run: (s) => s.spawn(0, "ZXBomb", 40, 0, 20, 0), wait: 4, reads: [read.lost(), read.feet(), read.rise()] }],
  "a low hit height, shots": [{ run: (s) => [...s.prop("HitHeight", fx(28)), ...volley(s, "ZXShot")], wait: 20, reads: [read.lost(), ...HEIGHTS.map((_, k) => read.x(k))] }],
  "a low hit height, hitscans": [{ run: (s) => [...s.prop("HitHeight", fx(28)), ...scans(s)], wait: 2, reads: [read.lost()] }],
  "a low hit height, rippers": [{ run: (s) => [...s.prop("HitHeight", fx(28)), ...volley(s, "ZXRip", HEIGHTS.slice(0, 4))], wait: 30, reads: [read.lost()] }],
  "a low hit height, a blast overhead": [{ run: (s) => [...s.prop("HitHeight", fx(28)), ...s.spawn(0, "ZXBomb", 0, 0, 90, 0)], wait: 4, reads: [read.lost()] }],
  "a low hit height, thick traces": [{ run: (s) => [...s.prop("HitHeight", fx(28)), ...callFunc(FN.TracerCreate, []), PCD.ASSIGNGLOBALVAR, TRACER], wait: 1, reads: TRACED.map((h) => (s) => read.met(h, s)) }],
  "a low hit height, aimed at by a gunner": [{ run: (s) => [...s.prop("HitHeight", fx(28)), ...gunner(s)], wait: 5, reads: [] }, { find: "ZXAimPuff", reads: "aim" }],
  "a tall hit height, shots": [{ run: (s) => [...s.prop("HitHeight", fx(96)), ...volley(s, "ZXShot")], wait: 20, reads: [read.lost(), ...HEIGHTS.map((_, k) => read.x(k))] }],
  "a tall hit height, hitscans": [{ run: (s) => [...s.prop("HitHeight", fx(96)), ...scans(s)], wait: 2, reads: [read.lost()] }],
  "control: a dart riding a jump": [{ ...stuckDart, reads: [read.x(0), read.z(0)] }, { run: (s) => s.shove(0, 8), wait: 8, reads: [read.feet(), read.z(0)] }],
  "a dart riding a crouch": [stuckDart, crouch, look(read.tall(), read.z(0)), stand, look(read.tall(), read.z(0))],
  "a dart riding a crouch through a save": [stuckDart, crouch, { reload: "fuactl_reversegravitybody.zds" }, look(read.z(0)), stand, look(read.tall(), read.z(0))],
  "a dart riding a morph to half the height": [stuckDart, { run: (s) => s.morph, wait: 4, reads: [read.tall(), read.feet(28), read.z(0)] }, { run: (s) => s.unmorph, wait: 4, reads: [read.tall(), read.feet(), read.z(0)] }],
  "control: a drill through a 3D floor to the feet": [{ run: (s) => [...s.place(320, 320, SLAB.hi + 1), PCD.DELAYDIRECT, 10, ...s.spawn(0, "ZXDrillUp", 320, 320, 16, SHOT_H, [0, 0, 8])], wait: 40, reads: [read.lost(), read.z(0), read.feet()] }],
  "a sticky drill through a 3D floor, then a crouch": [{ run: (s) => [...s.place(320, 320, SLAB.hi + 1), PCD.DELAYDIRECT, 10, ...s.spawn(0, "ZXStickyDrillUp", 320, 320, 16, SHOT_H, [0, 0, 8])], wait: 40, reads: [read.lost(), read.z(0), read.feet()] },
    crouch, look(read.tall(), read.z(0)), stand],
  // [MGOOOOOO] Last, as nothing brings the player back.
  "killed while sliding": [{ run: (s) => [...s.shove(8, 0), ...callSpecial(SPECIAL.Thing_Damage, [0, 30000, 0])], wait: 2, reads: [read.tall(), read.feet(14)] },
    { run: () => [], wait: 30, reads: [read.feet(14), ["slid to", [...push(0), PCD.GETACTORX], (v) => v, (v) => v / ONE, SLIDE]] }],
};

export const CASES = Object.fromEntries(Object.entries(ALL_CASES).filter(([name]) => new RegExp(process.env.ZX_BODY_CASES || ".").test(name)));

// [MGOOOOOO] A read made for a side, as a trace's height is, or one that reads the same words on both.
const readOf = (r, s) => (typeof r === "function" ? r(s) : r);

const FIRST = 10;
// [MGOOOOOO] Every step that runs words, with the script number it has on both maps.
export const SCRIPTS = Object.entries(CASES).flatMap(([name, steps]) => steps.map((step, i) => ({ name, step, i }))).filter(({ step }) => step.run).map((e, n) => ({ ...e, number: FIRST + n }));
const RESET = 1;
const CLEAR_TIDS = 12;

export function buildRoom(mirrored) {
  const m = new UdmfMap();
  const planes = (lo, hi) => (mirrored ? { heightfloor: -hi, heightceiling: -lo } : { heightfloor: lo, heightceiling: hi });
  const flats = { texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const room = m.room(-ROOM.x, -ROOM.x, ROOM.x, ROOM.x, { ...planes(0, ROOM.height), ...flats }, () => ({ side: WALL }));
  m.block(SLAB.x0, SLAB.y0, SLAB.x1, SLAB.y1, { ...planes(0, ROOM.height), ...flats, id: SLAB.tag }, room);
  m.room(3000, 0, 3064, 64, { ...planes(SLAB.lo, SLAB.hi), ...flats }, (edge) => ({ side: WALL,
    line: edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: SLAB.tag, arg1: 1, arg2: 0, arg3: 255 } : {} }));
  m.thing({ x: 0, y: 0, angle: 0, type: 1 });
  return m;
}

// [MGOOOOOO] Script 1 puts the player back whole on their ground and removes a case's actors; the others run a step's words, wait, and log MARK, their number and what they read.
export function behavior(mirrored) {
  const s = side(mirrored);
  const reset = [...Array.from({ length: CLEAR_TIDS }, (_, k) => callSpecial(SPECIAL.Thing_Remove, [T(k), 0, 0])).flat(), ...s.prop("HitHeight", 0), ...s.prop("HitRadius", 0), ...s.prop("HitSides", 4),
    ...s.prop("Health", HP), ...s.place(0, 0, 0), PCD.TERMINATE];
  const scripts = SCRIPTS.map(({ step, number }) => ({ number, open: false, code: [...step.run(s), PCD.DELAYDIRECT, step.wait,
    PCD.BEGINPRINT, ...push(S(MARK)), PCD.PRINTSTRING, ...push(number), PCD.PRINTNUMBER, ...step.reads.map((r) => readOf(r, s)).flatMap(([, words]) => [...push(S(" ")), PCD.PRINTSTRING, ...words, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE] }));
  return acsScripts([{ number: RESET, open: false, code: reset }, ...scripts], STRINGS);
}

const missile = (name, body) => `
Actor ${name}
{
  Projectile
  Radius 4
  Height ${SHOT_H}
  Speed 16
  Damage (10)
  +NODAMAGETHRUST
  +BLOODLESSIMPACT
${body}
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  Death:
    BAL1 B -1
    Stop
  }
}
`;

const DRILL = "  +CANBURROW\n  BurrowDistance 64\n  BurrowExitTime 8";
const DECORATE = [
  missile("ZXShot", ""),
  missile("ZXRip", "  +RIPPER"),
  missile("ZXDart", "  +STICKY\n  Damage (1)"),
  missile("ZXDrillUp", DRILL),
  missile("ZXStickyDrillUp", `${DRILL}\n  +STICKY`),
  `
Actor ZXBomb
{
  Radius 4
  Height 8
  +NOGRAVITY
  +NOBLOCKMAP
  States
  {
  Spawn:
    BAL1 A 1
    BAL1 A 0 A_Explode(100, 128, 0)
    BAL1 A -1
    Stop
  }
}

Actor ZXSpot
{
  Radius 1
  Height 16
  +NOBLOCKMAP
  +NOSECTOR
  +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}

Actor ZXPuff
{
  +NOINTERACTION
  +PUFFONACTORS
  States
  {
  Spawn:
    TNT1 A 1
    Stop
  }
}

Actor ZXAimPuff : ZXPuff
{
  States
  {
  Spawn:
    TNT1 A 8
    Stop
  }
}

Actor ZXGunner : ZXSpot
{
  States
  {
  Spawn:
    TNT1 A 2
    TNT1 A -1 A_CustomBulletAttack(0, 0, 1, 1, "ZXAimPuff", 600, CBAF_NORANDOM)
    Stop
  }
}

Actor ZXShort : DoomPlayer
{
  Height 28
  Player.ViewHeight 20
  Player.MorphWeapon "Pistol"
}

Actor ZXBody : DoomPlayer
{
  Mass 100
  +NOBLOOD
}

Actor ZXFlipGravity : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_ChangeFlag("REVERSEGRAVITY", true)
    Stop
  }
}
`].join("");

export function buildBodyPk3() {
  const map = (name, mirrored) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, buildRoom(mirrored), { behavior: behavior(mirrored) })) });
  return pk3([
    map("MAP01", false),
    map("MAP02", true),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: `gameinfo\n{\n  playerclasses = "ZXBody"\n}\nmap MAP01 "Upright"\n{\n}\nmap MAP02 "Reversed"\n{\n}\n` },
  ]);
}

const exec = (c, text, opts = {}) => cap.exec(c, text, { quietMs: 60, ...opts });

// [MGOOOOOO] What a finding step reads off the one actor of its class: whether a puff, a point the game shakes by up to 4, is at the middle of a 28 hit height over the ground.
const FINDS = { aim: (r, mirrored) => [["aimed at its middle", Math.abs((mirrored ? -r.z : r.z) - 14) <= 6 ? 1 : 0]] };
async function find(c, { find: cls, reads }, mirrored) {
  const rows = ((await c.rpc("world.actors", { all: true })).actors || []).filter((r) => r.c === cls);
  if (rows.length !== 1) throw new Error(`${rows.length} actors of ${cls}`);
  return FINDS[reads](rows[0], mirrored);
}

// [MGOOOOOO] Every case played on the map the player stands on, each step's readings in order, a reversed one's turned back upright.
async function playAll(c, mirrored) {
  const out = {};
  const s = side(mirrored);
  for (const [name, steps] of Object.entries(CASES)) {
    await exec(c, `puke ${RESET}`);
    await cap.waitTics(c, 6);
    out[name] = [];
    for (const [i, step] of steps.entries()) {
      if (process.env.ZX_BODY_DUMP) console.log(`${mirrored ? "rev" : "up"} ${name} ${i}`);
      if (step.find) { out[name].push(...(await find(c, step, mirrored))); continue; }
      if (step.reload) {
        await exec(c, `save ${step.reload}`, { quietMs: 200 });
        await cap.waitTics(c, 5);
        await exec(c, `load ${step.reload}`, { quietMs: 300 });
        await cap.waitInLevel(c, undefined, { pressThrough: true });
        await cap.waitTics(c, 5);
        continue;
      }
      if (step.console) { await exec(c, step.console); await cap.waitTics(c, step.tics); continue; }
      const { number, step: { reads } } = SCRIPTS.find((e) => e.name === name && e.i === i);
      const line = new RegExp(`${MARK}${number}((?: -?\\d+)*)\\s`);
      const got = line.exec(await exec(c, `puke ${number}`, { until: line, maxMs: 40000 }));
      if (!got) throw new Error(`${name}: script ${number} logged nothing`);
      const values = got[1].trim().split(" ").map(Number);
      reads.map((r) => readOf(r, s)).forEach(([what, , back, show, close], k) => out[name].push([what, show(mirrored ? back(values[k]) : values[k]), close]));
    }
  }
  return out;
}

// [MGOOOOOO] Speeds and heights round once in fixed point each way.
const TOLERANCE = 0.02;

// [MGOOOOOO] What each case reads otherwise reversed than upright.
export function judge(up, rev) {
  return Object.keys(CASES).map((name) => {
    const off = up[name].flatMap(([what, a, close = TOLERANCE], i) => (Math.abs(a - rev[name][i][1]) <= close ? [] : [`${what} ${+a.toFixed(2)} upright, ${+rev[name][i][1].toFixed(2)} reversed`]));
    return { name, off };
  });
}

export async function judgeLaunch(c, inst, label) {
  const god = await ensureCheat(c, CHEATS.find((ch) => ch.command === "god"), cap, false);
  if (god.on !== false) return { line: `FAIL ${label}: god mode could not be turned off`, failed: 1 };
  const up = await playAll(c, false);
  await exec(c, "map MAP02");
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  const god2 = await ensureCheat(c, CHEATS.find((ch) => ch.command === "god"), cap, false);
  if (god2.on !== false) return { line: `FAIL ${label}: god mode could not be turned off on MAP02`, failed: 1 };
  await exec(c, "give ZXFlipGravity");
  await cap.waitTics(c, 70);
  const rev = await playAll(c, true);
  if (process.env.ZX_BODY_DUMP) for (const name of Object.keys(CASES)) console.log(`${name}\n  up  ${up[name].map(([w, v]) => `${w}=${+v.toFixed(2)}`).join(" ")}\n  rev ${rev[name].map(([w, v]) => `${w}=${+v.toFixed(2)}`).join(" ")}`);
  const judged = judge(up, rev);
  const bad = judged.filter((j) => j.off.length);
  const lines = judged.map((j) => `  ${j.off.length ? "DIFFERS" : "mirrors"}  ${j.name}${j.off.length ? `: ${j.off.join("; ")}` : ""}`);
  return { line: `${bad.length ? "FAIL" : "PASS"} ${label}: ${judged.length - bad.length} of ${judged.length} cases mirror\n${lines.join("\n")}`, failed: bad.length ? 1 : 0 };
}

export const SIDES = [{ name: "rgbody", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "reversegravitybody", wad: buildBodyPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
