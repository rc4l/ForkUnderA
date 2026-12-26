// [MGOOOOOO] What pushes a reversed player (features/reverse-gravity) and what they fire: an arch-vile, a whirlwind, a disc of repulsion, a powered staff, blasts, the kick of a death blow and a lift with a rider stuck to them; a grenade, SpawnMissileAngle, a combo attack and a turned drill; and a stand exactly on a 3D floor, each played upright and reversed on the upside-down map (src/flipcases.mjs): exit 0 when every case measures the same.
//
// usage:  node scenarios/reversegravitypushes.mjs [port]   (ZX_FLIP_CASES=<pattern> plays the cases it matches)
import { PCD, ACSF, callFunc, callSpecial } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { ONE, fx, push, call, T, WALL, ROOM, SLAB, BODY, SHOT_H, FLATS, AAPTR_TARGET, ACSF_SETPOINTER, read, being, everSeen, missile, trigger, bomb, flipScenario } from "../src/flipcases.mjs";

// [MGOOOOOO] Two lifts, floors upright and ceilings on the mirror, and the closet a second player 1 start's voodoo doll stands in, facing the player at DOLL_REACH.
const LIFTS = [{ x: -300, y: -300, tag: 7 }, { x: -300, y: 300, tag: 8 }];
const LIFT_BY = 32;
// [MGOOOOOO] A target whose middle is where a missile 32 over a shooter's feet is aimed, from its bottom and from its top alike.
const DUMMY = 64 + SHOT_H;
const CLOSET = { x0: -480, x1: -416, y0: -32, y1: 32, height: 64 };
const DOLL_X = -448, DOLL_REACH = 80;
const STRINGS = ["ZXDummy", "ZXSpot", "ZXBomb", "ZXRoundBomb", "ZXRocket", "ZXCallVile", "ZXDisc", "ZXWhirlwind", "ZXStaffGiver", "ZXSolidRider", "ZXSolidRiderRev", "ZXPlainRider", "ZXPlainRiderRev"];
const SIDE = { texturetop: "STARTAN2", texturebottom: "STARTAN2" };

function addRoom(m, room, planes) {
  for (const { x, y, tag } of LIFTS) m.block(x - 64, y - 64, x + 64, y + 64, { ...planes(0, ROOM.height), ...FLATS, id: tag }, room, () => SIDE, () => SIDE);
  m.block(CLOSET.x0, CLOSET.y0, CLOSET.x1, CLOSET.y1, { ...planes(0, CLOSET.height), ...FLATS }, room, () => SIDE, () => SIDE);
  // [MGOOOOOO] A room past a 64-thick wall, for drills fired east.
  m.room(ROOM.x + 64, -ROOM.x, ROOM.x + 1088, ROOM.x, { ...planes(0, ROOM.height), ...FLATS }, () => ({ side: WALL }));
  m.thing({ x: DOLL_X, y: 0, angle: 0, type: 1 });
}

const addWords = ({ S, mirrored }) => ({
  lift: (i) => callSpecial(mirrored ? SPECIAL.Ceiling_LowerByValue : SPECIAL.Floor_RaiseByValue, [LIFTS[i].tag, 16, LIFT_BY]),
  // [MGOOOOOO] A 16-tall rider spawned far off that puts itself on the player 16 over their feet, its class naming the side.
  rider: (cls) => call(ACSF.SpawnForced, S(`${cls}${mirrored ? "Rev" : ""}`), fx(400), fx(-400), fx(mirrored ? -140 : 100), T(0), 0),
  damage: (from, amount) => call(ACSF.DamageActor, 0, 0, from, 0, amount, S("None")),
});

const lifted = ["lifted off the ground", [...push(0), PCD.GETACTORZ], (v) => -v - fx(BODY), (v) => (v / ONE > 1 ? 1 : 0)];
const fellToward = ["fell toward it", callFunc(ACSF.GetActorVelX, [0]), (v) => v, (v) => (v > 0 ? 1 : 0)];
// [MGOOOOOO] A whirlwind lifts only every other 16 tics and shoves its victim out sideways, so the player is put back in one this often.
const GUSTS = 8;
const gust = [everSeen(being(lifted, 1))];
// [MGOOOOOO] Enough death blows that one of them turns its kick round, as every second one in reach does, their striker 100 east.
const BLOWS = 12;
const blows = (feet, foe, want) => Array.from({ length: BLOWS }).flatMap(() => [
  { run: (s) => [...s.prop("Health", 20), ...s.place(0, 0, feet), ...s.spawn(0, "ZXSpot", 100, 0, foe, 16), ...s.damage(T(0), 30)], wait: 0, reads: [everSeen(being(fellToward, want))] },
  { console: "resurrect", tics: 3 }, { run: () => callSpecial(SPECIAL.Thing_Remove, [T(0), 0, 0]), wait: 1, reads: [] }]);
const hurt = [read.lost(), read.feet(), read.rise()];
const look = (wait, ...reads) => ({ run: () => [], wait, reads });
const shot = (give, see) => [{ give, tics: 3, find: "ZXFired", see }];
const slopeOf = (r) => [["vx", r.vx], ["vz", r.vz]];
const riseOf = (r) => [["height", r.z], ["vz", r.vz]];
const turnOf = (r) => [["degrees turned", Math.atan2(r.side, r.vx) * 180 / Math.PI, 0.5, 20]];
const drill = (x) => [{ run: (s) => s.place(x, -200, 0), wait: 2, reads: [] }, { give: "ZXFireDrill", tics: 45, find: "ZXFiredDrill", see: turnOf }];
const ride = (i, cls) => [{ run: (s) => [...s.place(LIFTS[i].x, LIFTS[i].y, 0), ...s.rider(cls), PCD.DELAYDIRECT, 5, ...s.lift(i)], wait: 35, reads: [being(read.feet(), LIFT_BY), being(read.z(0, 16), LIFT_BY + 16)] }];

// [MGOOOOOO] Each case's steps, as src/flipcases.mjs has them; a control reads the same reversed on an engine that pushes everyone up.
export const CASES = {
  "control: a custom missile fired": shot("ZXFireCustom", slopeOf),
  "control: placed just off a 3D floor": [{ run: (s) => s.place(320, 320, SLAB.hi + 1), wait: 10, reads: [being(read.feet(), SLAB.hi)] }],
  "control: a lift under a player with a plain rider": ride(0, "ZXPlainRider"),
  "an arch-vile's lift": [{ run: (s) => [...push(s.S("ZXCallVile"), 1), PCD.GIVEINVENTORY], wait: 12, reads: hurt }],
  "a whirlwind's lift": Array.from({ length: GUSTS }).flatMap((_, k) => [{ run: (s) => [...s.place(0, 0, 0), ...s.spawn(k, "ZXWhirlwind", -8, 0, 0, 74, [1, 0, 0])], wait: 2, reads: gust }, look(2, ...gust), look(2, ...gust)]),
  "a disc of repulsion's lift": [{ run: (s) => s.spawn(0, "ZXDisc", 100, 0, 0, 56), wait: 6, reads: hurt }],
  "a powered staff's lift": [{ run: (s) => [...s.place(DOLL_X + DOLL_REACH, 0, 0), ...s.spawn(0, "ZXStaffGiver", DOLL_X, 0, 20, 16)], wait: 5, reads: hurt }],
  "a rocket at the feet": [{ run: (s) => s.spawn(0, "ZXRocket", 24, 0, 60, SHOT_H, [0, 0, -16]), wait: 8, reads: hurt }],
  "a blast over the head": [{ run: (s) => s.spawn(0, "ZXBomb", 0, 0, 100, SHOT_H), wait: 4, reads: [read.lost()] }],
  "a round blast over the head": [{ run: (s) => s.spawn(0, "ZXRoundBomb", 40, 0, 80, SHOT_H), wait: 4, reads: hurt }],
  "a grenade fired": shot("ZXFireGrenade", slopeOf),
  "SpawnMissileAngle, level": shot("ZXFireAngle", riseOf),
  "SpawnMissileAngle, rising": shot("ZXFireAngleUp", slopeOf),
  "a combo attack's missile": [{ run: (s) => [...s.spawn(0, "ZXDummy", 300, 0, 0, DUMMY), ...call(ACSF_SETPOINTER, AAPTR_TARGET, T(0))], wait: 2, reads: [] }, ...shot("ZXFireCombo", riseOf)],
  "a drill turned 20 degrees, from 100 off": drill(395),
  "a drill turned 20 degrees, point-blank": drill(495.5),
  "a lift under a player with a solid rider": ride(1, "ZXSolidRider"),
  "placed exactly on a 3D floor": [{ run: (s) => s.place(320, 320, SLAB.hi), wait: 10, reads: [being(read.feet(), SLAB.hi)] }],
  "death blows from 100 under the feet": blows(100, 0, 1),
  "death blows from 120 over the feet": blows(0, 120, 0),
};

const still = (name, body, states) => `\nActor ${name}\n{\n  Radius 1\n  Height 16\n  +NOBLOCKMAP\n  +NOGRAVITY\n${body}\n  States\n  {\n  Spawn:\n${states}\n  }\n}\n`;
const DECORATE = [
  missile("ZXRocket", "  -NODAMAGETHRUST", { death: "BAL1 B 0 A_Explode(100, 128, 0)\n    BAL1 B -1" }),
  missile("ZXFired", "  Speed 4", { spawn: 25, death: "TNT1 A 1" }),
  missile("ZXFiredDrill", "  +CANBURROW\n  BurrowDistance 128\n  BurrowExitTime 8\n  Radius 12\n  Speed 20", { spawn: 70, death: "TNT1 A 1" }),
  bomb("ZXBomb", "100, 128, 0"),
  bomb("ZXRoundBomb", "100, 128, XF_CIRCULAR"),
  trigger("ZXFireCustom", 'A_FireCustomMissile("ZXFired", 0, 0, 0, 0, 0, 10)'),
  trigger("ZXFireGrenade", 'A_FireSTGrenade("ZXFired")'),
  trigger("ZXFireAngle", '{ SpawnMissileAngle("ZXFired", 0, 0); }'),
  trigger("ZXFireAngleUp", '{ SpawnMissileAngle("ZXFired", 0, 5); }'),
  trigger("ZXFireCombo", 'A_CustomComboAttack("ZXFired", 32, 10)'),
  trigger("ZXFireDrill", 'A_FireCustomMissile("ZXFiredDrill", 20, 0)'),
  trigger("ZXCallVile", 'A_SpawnItemEx("ZXVile", 100, 0, 0, 0, 0, 0, 0, SXF_SETTARGET|SXF_NOCHECKPOSITION)'),
  trigger("ZXStaffHit", 'A_CustomPunch(10, 1, 0, "BulletPuff", 200)'),
  // [MGOOOOOO] One that passes through what it holds, as an ironlich gives its own a count of touches no DECORATE can.
  "\nActor ZXWhirlwind : Whirlwind\n{\n  +RIPPER\n  -EXPLOCOUNT\n}\n",
  still("ZXSpot", "", "    TNT1 A -1\n    Stop"),
  still("ZXVile", "  Height 56", '    TNT1 A 5\n    TNT1 A 0 A_VileAttack("", 5, 0)\n    TNT1 A 20\n    Stop'),
  still("ZXDisc", "  Height 56", '    TNT1 A 1\n    TNT1 A 0 A_Blast(BF_DONTWARN)\n    TNT1 A 20\n    Stop'),
  still("ZXStaffGiver", "", '    TNT1 A 1\n    TNT1 A 0 A_RadiusGive("ZXStaffHit", 40, RGF_VOODOO)\n    TNT1 A 20\n    Stop'),
  ...["", "Rev"].flatMap((rev) => ["Solid", "Plain"].map((kind) => still(`ZX${kind}Rider${rev}`, `  -NOBLOCKMAP\n  Radius 8\n${kind === "Solid" ? "  +SOLID" : ""}`,
    `    BAL1 A 1\n    BAL1 A -1 A_fua_Stick(AAPTR_PLAYER1, FUA_STICK_OFFSET, 20, 0, ${rev ? BODY - 32 : 16})\n    Stop`))),
  still("ZXDummy", `  -NOBLOCKMAP\n  Radius 16\n  Height ${DUMMY}\n  Health 1000\n  Mass 100000\n  +SOLID\n  +SHOOTABLE\n  +NOBLOOD`, "    BAL1 A -1\n    Stop"),
  `
Actor ZXStaff : Weapon
{
  +WEAPON.STAFF2_KICKBACK
  +WEAPON.NOALERT
  States
  {
  Ready:
    TNT1 A 1 A_WeaponReady
    Loop
  Select:
    TNT1 A 1 A_Raise
    Loop
  Deselect:
    TNT1 A 1 A_Lower
    Loop
  Fire:
    TNT1 A 1
    Goto Ready
  }
}
`].join("");

export const FLIP = flipScenario({ name: "reversegravitypushes", strings: STRINGS, cases: CASES, decorate: DECORATE, body: '  Player.StartItem "ZXStaff"', addRoom, addWords });

runScenarioIfMain(import.meta.url, FLIP.spec, compareEachLaunch);
