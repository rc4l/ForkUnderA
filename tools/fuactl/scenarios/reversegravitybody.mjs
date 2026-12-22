// [MGOOOOOO] A reversed player's body (features/reverse-gravity) where its size or its hit shape differs from the plain one: shot, hitscanned, traced, aimed at and blasted with a hit height lower and taller than it, crouched, morphed, reloaded and killed with darts and drills stuck to it, each case played upright and reversed on the upside-down map (src/flipcases.mjs): exit 0 when every case measures the same.
//
// usage:  node scenarios/reversegravitybody.mjs [port]   (ZX_FLIP_CASES=<pattern> plays the cases it matches)
import { PCD, ACSF, callFunc, callSpecial } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { ONE, fx, push, call, T, SLAB, SHOT_H, AAPTR_TARGET, AAPTR_PLAYER1, ACSF_SETACTIVATOR, ACSF_SETPOINTER, read, missile, bomb, flipScenario } from "../src/flipcases.mjs";
import { FN, KIND, ACT, FQ } from "./acstraces.mjs";

// [MGOOOOOO] A death slides its corpse up to a third of a unit further from one run to the next, upright too.
const SLIDE = 1;
const TRACER_SIZE = 24062, TRACER = 0;
// [MGOOOOOO] A spot fires its LineAttack this far over its own z: half its height and 8.
const SPOT_RISE = 16;
const STRINGS = ["ZXPuff", "ZXShort", "ZXShot", "ZXRip", "ZXDart", "ZXSpot", "ZXGunner", "ZXBomb", "ZXDrillUp", "ZXStickyDrillUp"];

// [MGOOOOOO] A side's hitscan from a case's k-th actor, and its player's morph to half the height and back.
const addWords = ({ S }) => ({
  shoot: (k, damage) => [...callFunc(ACSF.LineAttack, [T(k), ONE / 2, 0, damage, S("ZXPuff"), S("None"), fx(400), 0, 0]), PCD.DROP],
  morph: [...push(0, S("ZXShort"), S(""), 0, 0, S(""), S("")), PCD.MORPHACTOR, PCD.DROP],
  unmorph: [...push(0, 1), PCD.UNMORPHACTOR, PCD.DROP],
});

// [MGOOOOOO] A trace 8 wide and 2 up and down along a line 20 beside the player's middle, 4 off its box, leaving how many shootable actors it met.
function thickTrace(z) {
  const t = [PCD.PUSHGLOBALVAR, TRACER];
  return [...call(FN.TracerClear, t), ...call(TRACER_SIZE, t, fx(8), fx(2)), ...call(FN.TraceRule, t, KIND.ACTOR, ACT.RECORD, FQ.SHOOTABLE), ...call(FN.TraceRule, t, KIND.ACTOR, ACT.SKIP), ...call(FN.TraceRule, t, KIND.ANY, ACT.STOP),
    ...callFunc(FN.Trace, [t, fx(200), fx(20), fx(z), fx(-1), 0, 0, fx(400)])];
}
const TRACED = [6, 24, 36, 50];

const met = (h, s) => [`traced at ${h}`, thickTrace(s.height(h)), (v) => v, (v) => v];
// [MGOOOOOO] Whether a puff, a point the game shakes by up to 4, is at the middle of a 28 hit height over the ground.
const aimed = (r) => [["aimed at its middle", Math.abs(r.at - 14) <= 6 ? 1 : 0]];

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
export const CASES = {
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
  "a low hit height, thick traces": [{ run: (s) => [...s.prop("HitHeight", fx(28)), ...callFunc(FN.TracerCreate, []), PCD.ASSIGNGLOBALVAR, TRACER], wait: 1, reads: TRACED.map((h) => (s) => met(h, s)) }],
  "a low hit height, aimed at by a gunner": [{ run: (s) => [...s.prop("HitHeight", fx(28)), ...gunner(s)], wait: 5, reads: [] }, { find: "ZXAimPuff", see: aimed }],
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

const DRILL = "  +CANBURROW\n  BurrowDistance 64\n  BurrowExitTime 8";
const DECORATE = [
  missile("ZXShot", ""),
  missile("ZXRip", "  +RIPPER"),
  missile("ZXDart", "  +STICKY\n  Damage (1)"),
  missile("ZXDrillUp", DRILL),
  missile("ZXStickyDrillUp", `${DRILL}\n  +STICKY`),
  bomb("ZXBomb", "100, 128, 0"),
  `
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
`].join("");

export const FLIP = flipScenario({ name: "reversegravitybody", strings: STRINGS, cases: CASES, decorate: DECORATE, addWords });

runScenarioIfMain(import.meta.url, FLIP.spec, compareEachLaunch);
