// [Doruk-Aksoy] UZDoom's weapon and inventory actions a player calls (features/decorate-uzdoom): exit 0 when CPF_STEALARMOR, A_ReFire's autoswitch, SWF_SELECTPRIORITY,
// A_SetInventory, WRF_ALLOWUSER2, A_RailAttack's limit and A_Morph each leave their mark in the player's inventory offline and on a player's client.
//
// usage:  node scenarios/decorateweapons.mjs [--uzdoom]   (--uzdoom plays the same steps in a UZDoom build and judges its log)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { ensureCheat, CHEATS } from "../src/play.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

const BAG_NUM = 31900, POST_NUM = 31901, CLIMB_NUM = 31902, PUSHEE_NUM = 31903;
// [Doruk-Aksoy] The TeleportDests of the push and pool steps, the pool's Transfer_Heights tag, and its swimmable flag.
export const GO_TID = { Push: 79, Pool: 78, Walk: 76 };
// [Doruk-Aksoy] The camera the CameraFOV step spawns and makes the player's view.
export const CAM_TID = 77;
const POOL_TAG = 20, SWIMMABLE = 8;
// [Doruk-Aksoy] The pool's outline and the band a mark fills just past its north edge, 70 to 134 up: a leap from the water crosses it, and a stock climb tops out near 62.
export const POOL = { x0: 16, y0: 272, x1: 144, y1: 400, floor: -30 }, CLIMB_Z = 70;
const ROOM = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" }, STEP = { texturebottom: "STARTAN2" };
// [Doruk-Aksoy] Every player is ZxPlayer, and the push and fail sounds play long Freedoom lumps no other sound in the map uses.
const MAPINFO = `gameinfo\n{\n\tplayerclasses = "ZxPlayer"\n}\nmap MAP01 "Weapons"\n{\n}\n`;
const SNDINFO = "zx/push DSBOSSIT\nzx/fail DSBRSSIT\n";

// [Doruk-Aksoy] A weapon a line each: its properties, then Ready (A_WeaponReady with readyFlags), Fire, and more states each returning to Ready, with Freedoom's fist or pistol sprites.
// [Doruk-Aksoy] select and deselect replace the raise and lower frames, each list one tic's loop.
const weapon = (name, sprite, props, fire, ready = [], { readyFlags = "", more = {}, select = [`${sprite} A 1 A_Raise`], deselect = [`${sprite} A 1 A_Lower`] } = {}) => `actor ${name} : Weapon
{
${props.map((p) => `\t${p}`).join("\n")}
\tStates
\t{
\tSpawn:
\t\t${sprite} A -1
\t\tStop
\tSelect:
${select.map((s) => `\t\t${s}`).join("\n")}
\t\tLoop
\tDeselect:
${deselect.map((s) => `\t\t${s}`).join("\n")}
\t\tLoop
\tReady:
${ready.map((s) => `\t\t${s}`).join("\n")}
\t\t${sprite} A 1 A_WeaponReady${readyFlags ? `(${readyFlags})` : ""}
\t\tLoop
\tFire:
${fire.map((s) => `\t\t${s}`).join("\n")}
\t\tGoto Ready
${Object.entries(more).map(([label, states]) => `\t${label}:\n${states.map((s) => `\t\t${s}\n`).join("")}\t\tGoto Ready\n`).join("")}\t}
}
`;

// [Doruk-Aksoy] An inventory-bar item whose Use runs an action, or a list of them in one tic.
const usable = (name, actions) => `actor ${name} : CustomInventory
{
\t+INVENTORY.INVBAR
\tStates
\t{
\tUse:
${[].concat(actions).map((a) => `\t\tTNT1 A 0 ${a}\n`).join("")}\t\tStop
\t}
}
`;

// [Doruk-Aksoy] NET script n+1 gives the player GIVES[n], since a client's give cheat hands it nothing; puke runs it in both engines.
export const GIVES = ["ZxStealFist", "ZxReGun", "ZxBestGun", "ZxSelBest", "ZxSetInv3", "ZxSetInv8", "ZxSetInv2", "ZxUserGun", "ZxUserMark", "ZxMorphMe", "ZxRailGun", "ZxBulletGun",
  "ZxOffsetGun", "ZxFadeIn", "ZxGrinner", "ZxTeleA", "ZxCalmGiver", "ZxTeleB", "ZxBlinkGiver", "ZxGlowGiver", "ZxDeadGun", "ZxDeadUser", "ZxNumbGun", "ZxNumbUser",
  "ZxTeleC", "ZxMirrorTest", "ZxDropTest", "ZxGoPush", "ZxPuzzle", "ZxGoPool", "ZxCamOn", "ZxCamOff", "ZxGoWalk", "ZxLookGun", "ZxSawGun", "ZxShieldUp", "ZxMorphNot", "ZxQuickGun", "ZxKeepTest", "ZxRailOfsGun"];
// [Doruk-Aksoy] The TeleportDest each teleport step's item sends the player to, away from the bag, its posts and the other starts.
const TELE_TID = 77;
export const giveScript = (cls) => GIVES.indexOf(cls) + 1;

export const DECORATE = `actor ZxPunchBag ${BAG_NUM}
{
\tHealth 100000
\tRadius 16
\tHeight 56
\tMass 100000
\tPainChance 0
\t+SHOOTABLE
\t+SOLID
\t+NOBLOOD
\tStates
\t{
\tSpawn:
\t\tTNT1 A -1
\t\tStop
\t}
}
// [Doruk-Aksoy] Posts behind the bag in the rail's line, which it pierces.
actor ZxRailPost ${POST_NUM}
{
\tHealth 100000
\tRadius 16
\tHeight 56
\tPainChance 0
\t+SHOOTABLE
\t+NOBLOOD
\tStates
\t{
\tSpawn:
\t\tTNT1 A -1
\t\tStop
\t}
}
actor ZxRailHit : Inventory
{
\tInventory.MaxAmount 10
}
// [Doruk-Aksoy] A puff on each thing the rail hits, which marks its shooter.
actor ZxRailPuff
{
\t+NOGRAVITY
\t+NOBLOCKMAP
\t+PUFFGETSOWNER
\tStates
\t{
\tSpawn:
\t\tTNT1 A 1
\t\tTNT1 A 0 A_GiveToTarget("ZxRailHit", 1)
\t\tStop
\t}
}
// [Doruk-Aksoy] A_FireRailgun's own puff type, fired from 10 units to the right, marks each thing it pierces.
actor ZxRailOfsHit : Inventory
{
\tInventory.MaxAmount 10
}
actor ZxRailOfsPuff : ZxRailPuff
{
\tStates
\t{
\tSpawn:
\t\tTNT1 A 1
\t\tTNT1 A 0 A_GiveToTarget("ZxRailOfsHit", 1)
\t\tStop
\t}
}
actor ZxReAmmo : Ammo
{
\tInventory.MaxAmount 10
}
actor ZxReKept : Inventory
{
\tInventory.MaxAmount 10
}
actor ZxBestReady : Inventory
{
\tInventory.MaxAmount 1000
}
actor ZxSetTok : Inventory
{
\tInventory.MaxAmount 10
}
// [Doruk-Aksoy] Used rather than picked up, since ACS's GiveInventory puts back the pending weapon a pickup chose, in both engines.
${usable("ZxSelBest", 'A_SelectWeapon("None", SWF_SELECTPRIORITY)')}
// [Doruk-Aksoy] An item's Use runs on the server alone, so the player's client holds only what the server sends of each set.
${[3, 8, 2].map((n) => usable(`ZxSetInv${n}`, `A_SetInventory("ZxSetTok", ${n})`)).join("")}
${weapon("ZxStealFist", "PUNG", ["Weapon.SelectionOrder 9000", "+WEAPON.MELEEWEAPON"],
  ['PUNG B 4 A_CustomPunch(20, true, CPF_STEALARMOR, "BulletPuff", 0, 1.0)', "PUNG C 8"])}
${weapon("ZxReGun", "PISG", ["Weapon.SelectionOrder 100", 'Weapon.AmmoType "ZxReAmmo"', "Weapon.AmmoUse 1", "Weapon.AmmoGive 1"],
  ['PISG A 0 A_TakeInventory("ZxReAmmo", 1)', "PISG A 10", 'PISG A 0 A_ReFire("", false)', 'PISG A 0 A_GiveInventory("ZxReKept")'])}
${weapon("ZxBestGun", "PISG", ["Weapon.SelectionOrder 1", "Weapon.AmmoUse 0"], ["PISG A 1"], ['PISG A 0 A_GiveInventory("ZxBestReady")'])}
actor ZxUserMark : Inventory
{
\tInventory.MaxAmount 100
}
// [Doruk-Aksoy] Each user state marks the player through a script only the server runs, so a client's mark proves the server saw the button.
${weapon("ZxUserGun", "PISG", ["Weapon.SelectionOrder 2000", "Weapon.AmmoUse 0"], ["PISG A 1"], [], { readyFlags: "WRF_ALLOWUSER2",
  more: Object.fromEntries(["User1", "User2"].map((s) => [s, [`PISG A 0 ACS_Execute(${giveScript("ZxUserMark")}, 0)`, "PISG A 10"]])) })}
actor ZxPigGun : Weapon
{
\tWeapon.SelectionOrder 9999
\t+WEAPON.CHEATNOTWEAPON
\tStates
\t{
\tReady:
\t\tPISG A 1 A_WeaponReady
\t\tLoop
\tSelect:
\t\tPISG A 1 A_Raise
\t\tLoop
\tDeselect:
\t\tPISG A 1 A_Lower
\t\tLoop
\tFire:
\t\tPISG A 1
\t\tGoto Ready
\t}
}
actor ZxPigPlayer : DoomPlayer
{
\tPlayer.MorphWeapon "ZxPigGun"
\tPlayer.TeleportFreezeTime 7
}
// [Doruk-Aksoy] The player morphs themself while invulnerable: refused by default, done under MRF_IGNOREINVULN, their armor kept under MRF_KEEPARMOR.
${usable("ZxMorphMe", 'A_Morph("ZxPigPlayer", 0, MRF_IGNOREINVULN|MRF_KEEPARMOR)')}
${usable("ZxMorphNot", 'A_Morph("ZxPigPlayer")')}
${usable("ZxShieldUp", ['A_GiveInventory("GreenArmor")', 'A_GiveInventory("InvulnerabilitySphere")'])}
actor ZxSawMark : Inventory
{
	Inventory.MaxAmount 10
}
// [Doruk-Aksoy] A saw's puff on the bag marks its shooter when it sits at the attack's own height, 36 for a standing Doom player, which SF_NORANDOMPUFFZ keeps.
actor ZxSawPuff
{
	+NOGRAVITY
	+NOBLOCKMAP
	+PUFFGETSOWNER
	+PUFFONACTORS
	States
	{
	Spawn:
		TNT1 A 1
		TNT1 A 0 A_JumpIf(z == 36, "Exact")
		Stop
	Exact:
		TNT1 A 0 A_GiveToTarget("ZxSawMark", 1)
		Stop
	}
}
${weapon("ZxSawGun", "PUNG", ["Weapon.SelectionOrder 9100", "+WEAPON.MELEEWEAPON", "Weapon.AmmoUse 0"],
  ['PUNG B 4 A_Saw("", "", 2, "ZxSawPuff", SF_NORANDOMPUFFZ|SF_NOTURN|SF_NOPULLIN|SF_NOUSEAMMO)', "PUNG C 8"])}
${weapon("ZxRailGun", "PISG", ["Weapon.SelectionOrder 2500", "Weapon.AmmoUse 0"],
  ['PISG A 0 A_RailAttack(10, 0, false, "", "", RGF_SILENT, 0, "ZxRailPuff", 0, 0, 0, 0, 1.0, 1.0, "None", 0, 90, 2)', "PISG A 10"])}
${weapon("ZxRailOfsGun", "PISG", ["Weapon.SelectionOrder 2950", "Weapon.AmmoUse 0"], ['PISG A 0 A_FireRailgun("ZxRailOfsPuff", 10)', "PISG A 10"])}
actor ZxBulletMark : Inventory
{
\tInventory.MaxAmount 10
}
actor ZxBulletPuff
{
\t+NOGRAVITY
\t+NOBLOCKMAP
\t+ALWAYSPUFF
\t+PUFFONACTORS
\tStates
\t{
\tSpawn:
\t\tTNT1 A -1
\t\tStop
\t}
}
// [Doruk-Aksoy] Spawned 8 to the player's right, the missile marks its shooter only when it holds the puff as its tracer and turns left to it.
actor ZxBulletMissile
{
\tProjectile
\tSpeed 10
\tRadius 2
\tHeight 2
\tDamage 0
\tStates
\t{
\tSpawn:
\t\tTNT1 A 1
\t\tTNT1 A 0 A_CheckFlag("ALWAYSPUFF", "Traced", AAPTR_TRACER)
\t\tStop
\tTraced:
\t\tTNT1 A 0 A_JumpIf(velx < -0.1 && vely > 5, "Aimed")
\t\tStop
\tAimed:
\t\tTNT1 A 0 A_GiveToTarget("ZxBulletMark", 1)
\t\tStop
\t}
}
${weapon("ZxBulletGun", "PISG", ["Weapon.SelectionOrder 2600", "Weapon.AmmoUse 0"],
  ['PISG A 0 A_FireBullets(0, 0, 1, 0, "ZxBulletPuff", FBF_NORANDOM|FBF_PUFFTRACER, 0, "ZxBulletMissile", 32, 8)', "PISG A 10"])}
${weapon("ZxOffsetGun", "PISG", ["Weapon.SelectionOrder 2700", "Weapon.AmmoUse 0"], ["PISG A 10"],
  ["PISG A 0 A_WeaponOffset(12, 40)", "PISG A 0 A_WeaponOffset(3, 2, WOF_ADD)"], { readyFlags: "WRF_NOBOB" })}
${usable("ZxFadeIn", 'A_SetBlend("Red", 0, 70, "Red", 0.5)')}
${usable("ZxGrinner", 'A_SetMugshotState("Grin")')}
// [Doruk-Aksoy] Each teleports the player and keeps its freeze as an amount one over the tics, since a give of 0 gives 1.
${["A", "B", "C"].map((k) => `actor ZxFreeze${k} : Inventory
{
\tInventory.MaxAmount 100
}
actor ZxTele${k} : CustomInventory
{
\t+INVENTORY.INVBAR
\tStates
\t{
\tUse:
\t\tTNT1 A 0 Teleport(${TELE_TID})
\t\tTNT1 A 0 A_GiveInventory("ZxFreeze${k}", reactiontime + 1)
\t\tStop
\t}
}
`).join("")}
// [Doruk-Aksoy] A protection powerup that, given through its giver, keeps the player from freezing on a teleport.
actor ZxCalmGiver : PowerupGiver
{
\t+INVENTORY.AUTOACTIVATE
\t+INVENTORY.NOTELEPORTFREEZE
\tPowerup.Type "PowerProtection"
\tPowerup.Duration 105
}
// [Doruk-Aksoy] Two short green glows, already inside the blink's last 128 tics, the second never blinking and outlasting its samples.
actor ZxBlinkPower : PowerProtection
{
\tPowerup.Duration 60
\tPowerup.Color "00 ff 00", 0.25
}
actor ZxGlowPower : PowerProtection
{
\t+INVENTORY.NOSCREENBLINK
\tPowerup.Duration 120
\tPowerup.Color "00 ff 00", 0.25
}
${["Blink", "Glow"].map((k) => `actor Zx${k}Giver : PowerupGiver
{
\t+INVENTORY.AUTOACTIVATE
\tPowerup.Type "Zx${k}Power"
}
`).join("")}
${["ZxDeadUp", "ZxDeadUser", "ZxNumbUp", "ZxNumbUser"].map((n) => `actor ${n} : Inventory\n{\n\tInventory.MaxAmount 10\n}\n`).join("")}
// [Doruk-Aksoy] Weapons left up when their holder dies, each marking while dead and on User1, the second taking no input once dead.
${[["ZxDeadGun", "ZxDeadUp", "ZxDeadUser", ["+WEAPON.NODEATHDESELECT"]], ["ZxNumbGun", "ZxNumbUp", "ZxNumbUser", ["+WEAPON.NODEATHDESELECT", "+WEAPON.NODEATHINPUT"]]]
  .map(([gun, up, user, flags], i) => weapon(gun, "PISG", [`Weapon.SelectionOrder ${2800 + i}`, "Weapon.AmmoUse 0", ...flags], ["PISG A 10"],
    ['PISG A 0 A_JumpIfHealthLower(1, "DeadUp")'], { readyFlags: "WRF_ALLOWUSER1",
      more: { DeadUp: [`PISG A 0 A_GiveInventory("${up}")`, "PISG A 1 A_WeaponReady(WRF_ALLOWUSER1)"],
        User1: [`PISG A 0 ACS_Execute(${giveScript(user)}, 0)`, "PISG A 10"] } })).join("")}
// [Doruk-Aksoy] Every player is one whose water climb leaps 20 a tic, from the pool up past the mark above its edge, where the stock 3.5 stops at the ledge.
// [Doruk-Aksoy] Its still view bobs half as high, its walking bob turns a whole circle each tic so it never shows, and its flying body holds still.
actor ZxPlayer : DoomPlayer
{
\tPlayer.WaterClimbSpeed 20
\tPlayer.ViewBob 0.5
\tPlayer.ViewBobSpeed 0.5
\tPlayer.FlyBob 0
}
actor ZxClimbMark : Inventory ${CLIMB_NUM}
{
\t+NOGRAVITY
\tRadius 32
\tHeight 64
\tInventory.MaxAmount 1
\tStates
\t{
\tSpawn:
\t\tTNT1 A -1
\t\tStop
\t}
}
// [Doruk-Aksoy] A crate the player pushes, playing its PushSound.
actor ZxPushee ${PUSHEE_NUM}
{
\tRadius 16
\tHeight 56
\tMass 100
\tPushSound "zx/push"
\t+SOLID
\t+PUSHABLE
\tStates
\t{
\tSpawn:
\t\tTNT1 A -1
\t\tStop
\t}
}
// [Doruk-Aksoy] A puzzle item used where nothing takes it plays its own FailSound.
actor ZxPuzzle : PuzzleItem
{
\tPuzzleItem.Number 7
\tPuzzleItem.FailSound "zx/fail"
}
// [Doruk-Aksoy] Reflection keeping the attack's type: the dummy that burns the player takes the reflected fire, where reflected damage would do it nothing.
actor ZxFireMirror : PowerReflection
{
\tPowerReflection.ReflectType 1
}
actor ZxMirrorGiver : PowerupGiver
{
\t+INVENTORY.AUTOACTIVATE
\tPowerup.Type "ZxFireMirror"
\tPowerup.Duration 70
}
actor ZxMirrorMark : Inventory
{
\tInventory.MaxAmount 10
}
actor ZxMirrorDummy
{
\tHealth 1000
\tRadius 8
\tHeight 16
\tPainChance 0
\tDamageFactor "Reflection", 0
\t+SHOOTABLE
\t+NOGRAVITY
\t+NOBLOOD
\tStates
\t{
\tSpawn:
\t\tTNT1 A 2
\t\tTNT1 A 0 A_DamageMaster(10, "Fire")
\t\tTNT1 A 2
\t\tTNT1 A 0 A_JumpIfHealthLower(1000, "Hurt")
\t\tStop
\tHurt:
\t\tTNT1 A 0 A_GiveInventory("ZxMirrorMark", 1, AAPTR_MASTER)
\t\tStop
\t}
}
// [Doruk-Aksoy] The powerup and the dummy in one tic, since the powerup's 70 tics run on while a harness sends its next command.
${usable("ZxMirrorTest", ['A_GiveInventory("ZxMirrorGiver")', 'A_SpawnItemEx("ZxMirrorDummy", 64, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION|SXF_SETMASTER)'])}
// [Doruk-Aksoy] Ammo of 10 a monster drops at the default skill's half, times its DropAmmoFactorMultiplier of 2, from a dropper at the player's feet.
actor ZxDropAmmo : Ammo
{
\tInventory.Amount 10
\tInventory.MaxAmount 100
\tAmmo.DropAmmoFactorMultiplier 2
\tStates
\t{
\tSpawn:
\t\tCLIP A -1
\t\tStop
\t}
}
actor ZxAmmoDropper
{
\tRadius 4
\tHeight 8
\tDropItem "ZxDropAmmo"
\tStates
\t{
\tSpawn:
\t\tTNT1 A 1
\t\tTNT1 A 0 A_NoBlocking
\t\tStop
\t}
}
${usable("ZxDropTest", 'A_SpawnItemEx("ZxAmmoDropper", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)')}
// [Doruk-Aksoy] Ammo of 10 that A_DropItem's nomodifydrop leaves at 10, where its dropamount of 5 would otherwise set it.
actor ZxKeepAmmo : Ammo
{
\tInventory.Amount 10
\tInventory.MaxAmount 100
\tStates
\t{
\tSpawn:
\t\tCLIP A -1
\t\tStop
\t}
}
actor ZxKeepDropper
{
\tRadius 4
\tHeight 8
\tStates
\t{
\tSpawn:
\t\tTNT1 A 1
\t\tTNT1 A 0 A_DropItem("ZxKeepAmmo", 5, 256, true)
\t\tStop
\t}
}
${usable("ZxKeepTest", 'A_SpawnItemEx("ZxKeepDropper", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)')}
${["ZxRaiseTic", "ZxLowerTic"].map((n) => `actor ${n} : Inventory\n{\n\tInventory.MaxAmount 100\n}\n`).join("")}
// [Doruk-Aksoy] A gun raised and lowered 12 units a tic, marking each tic: 8 from the bottom to the top and back, where the default 6 takes 16.
${weapon("ZxQuickGun", "PISG", ["Weapon.SelectionOrder 2900", "Weapon.AmmoUse 0"], ["PISG A 10"], [], {
  select: ['PISG A 0 A_GiveInventory("ZxRaiseTic")', "PISG A 1 A_Raise(12)"], deselect: ['PISG A 0 A_GiveInventory("ZxLowerTic")', "PISG A 1 A_Lower(12)"] })}
// [Doruk-Aksoy] Teleports to the push and pool steps' own spots.
${Object.entries(GO_TID).map(([k, tid]) => usable(`ZxGo${k}`, `Teleport(${tid})`)).join("")}
// [Doruk-Aksoy] A camera of CameraFOV 45 the player looks through, and the item that gives them their own view back.
actor ZxFovCam
{
\t+NOGRAVITY
\t+NOBLOCKMAP
\tCameraFOV 45
\tStates
\t{
\tSpawn:
\t\tTNT1 A -1
\t\tStop
\t}
}
${usable("ZxCamOn", ['A_SpawnItemEx("ZxFovCam", 0, 0, 32, 0, 0, 0, 0, SXF_NOCHECKPOSITION, 0, ' + CAM_TID + ')', `ChangeCamera(${CAM_TID}, 0, 0)`])}
${usable("ZxCamOff", "ChangeCamera(0, 0, 0)")}
${weapon("ZxLookGun", "PISG", ["Weapon.SelectionOrder 2800", "Weapon.AmmoUse 0", "Weapon.LookScale 0.5"], ["PISG A 10"])}`;

export function buildMap() {
  const m = new UdmfMap();
  const outer = m.room(0, 0, 512, 512, ROOM, () => ({ side: WALL }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  m.thing({ x: 256, y: 176, angle: 270, type: BAG_NUM });
  [240, 304].forEach((y) => m.thing({ x: 256, y, angle: 270, type: POST_NUM }));
  // [Doruk-Aksoy] Starts of their own for the observer and others, so no joiner telefrags the player who punches.
  [2, 3, 4].forEach((type, i) => m.thing({ x: 64 + 64 * i, y: 448, angle: 270, type }));
  m.thing({ x: 448, y: 256, angle: 180, type: 14, id: TELE_TID });
  // [Doruk-Aksoy] The push step's crate east of its spot, and the pool step's spot in swimmable water at waist depth facing the mark over its north edge.
  m.thing({ x: 352, y: 64, angle: 0, type: 14, id: GO_TID.Push });
  m.thing({ x: 416, y: 64, angle: 0, type: PUSHEE_NUM });
  // [Doruk-Aksoy] The view bob step's spot, with the east wall's length clear ahead of it.
  m.thing({ x: 480, y: 128, angle: 90, type: 14, id: GO_TID.Walk });
  m.block(POOL.x0, POOL.y0, POOL.x1, POOL.y1, { ...ROOM, heightfloor: POOL.floor, texturefloor: "FWATER1", id: POOL_TAG }, outer, () => STEP, () => STEP);
  const midX = (POOL.x0 + POOL.x1) / 2;
  m.thing({ x: midX, y: POOL.y0 + 64, angle: 90, type: 14, id: GO_TID.Pool });
  m.thing({ x: midX, y: POOL.y1 + 20, height: CLIMB_Z, angle: 0, type: CLIMB_NUM });
  // [Doruk-Aksoy] The pool's control sector, out of reach, puts its surface at 0.
  m.room(1024, 1024, 1152, 1152, { ...ROOM, texturefloor: "FWATER1" },
    (edge) => ({ side: WALL, line: edge === "south" ? { special: SPECIAL.Transfer_Heights, arg0: POOL_TAG, arg1: SWIMMABLE } : {} }));
  return m;
}

export const behavior = () => acsScripts(GIVES.map((cls, i) => ({ code: [PCD.PUSHNUMBER, i, PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY, PCD.TERMINATE],
  number: i + 1, type: SCRIPT.CLOSED, flags: SCRIPTF.NET })), GIVES);

export const buildDecorateWeaponsPk3 = () => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: behavior() })) }, { name: "decorate.txt", data: DECORATE },
  { name: "mapinfo.txt", data: MAPINFO }, { name: "sndinfo.txt", data: SNDINFO }]);

// [Doruk-Aksoy] Gives the player an item through its NET script, then uses it.
const giveAndUse = (cls) => [`puke ${giveScript(cls)}`, "wait 10", `use ${cls}`, "wait 15"];

// [Doruk-Aksoy] Each step: the console commands that play it (a press held for exact tics by the console's own wait), and the item whose count it then judges.
export const STEPS = [
  { id: "punchsteal", what: "A_CustomPunch's CPF_STEALARMOR drains 20 damage into 20 armour",
    play: [`puke ${giveScript("ZxStealFist")}`, "wait 10", "use ZxStealFist", "wait 40", "+attack;wait 3;-attack", "wait 20"], mark: "BasicArmor", ok: (n) => n === 20 },
  // [Doruk-Aksoy] Still facing the bag, without autoaim so the saw cuts level, put back after.
  { id: "sawpuffz", what: "A_Saw's SF_NORANDOMPUFFZ puts its puff at the attack's own height",
    play: [`puke ${giveScript("ZxSawGun")}`, "autoaim 0", "wait 10", "use ZxSawGun", "wait 40", "+attack;wait 3;-attack", "wait 20", "autoaim 35"],
    mark: "ZxSawMark", ok: (n) => n === 1 },
  { id: "refirekeep", what: "A_ReFire's autoswitch false keeps an empty weapon up",
    play: [`puke ${giveScript("ZxReGun")}`, "wait 10", "use ZxReGun", "wait 60", "+attack;wait 5;-attack", "wait 30"], mark: "ZxReKept", ok: (n) => n === 1 },
  { id: "selectbest", what: "A_SelectWeapon's SWF_SELECTPRIORITY picks the best weapon when the named one is missing",
    play: [`puke ${giveScript("ZxBestGun")}`, "wait 10", `puke ${giveScript("ZxSelBest")}`, "wait 10", "use ZxSelBest", "wait 100"], mark: "ZxBestReady", ok: (n) => n > 0 },
  { id: "setinvraise", what: "A_SetInventory gives 3, then raises the player's count to 8",
    play: [...giveAndUse("ZxSetInv3"), ...giveAndUse("ZxSetInv8")], mark: "ZxSetTok", ok: (n) => n === 8 },
  { id: "setinvtake", what: "A_SetInventory takes the player's count down to 2", play: giveAndUse("ZxSetInv2"), mark: "ZxSetTok", ok: (n) => n === 2 },
  { id: "userstate", what: "A_WeaponReady's WRF_ALLOWUSER2 lets the User2 button jump to its state, and User1, not allowed, nowhere",
    play: [`puke ${giveScript("ZxUserGun")}`, "wait 10", "use ZxUserGun", "wait 60", "+user1;wait 3;-user1", "wait 15", "+user2;wait 3;-user2", "wait 30"],
    mark: "ZxUserMark", ok: (n) => n === 1 },
  { id: "raillimit", what: "A_RailAttack's limit stops the rail at its second hit, the bag and one post of two",
    play: [`puke ${giveScript("ZxRailGun")}`, "wait 10", "use ZxRailGun", "wait 60", "+attack;wait 3;-attack", "wait 30"], mark: "ZxRailHit", ok: (n) => n === 2 },
  { id: "railgunofs", what: "A_FireRailgun's puff type, fired 10 to the right, pierces the bag and both posts",
    play: [`puke ${giveScript("ZxRailOfsGun")}`, "wait 10", "use ZxRailOfsGun", "wait 60", "+attack;wait 3;-attack", "wait 30"], mark: "ZxRailOfsHit", ok: (n) => n >= 3 },
  { id: "bulletmissile", what: "A_FireBullets fires its missile at the bullet's puff, which FBF_PUFFTRACER makes its tracer",
    play: [`puke ${giveScript("ZxBulletGun")}`, "wait 10", "use ZxBulletGun", "wait 60", "+attack;wait 3;-attack", "wait 30"], mark: "ZxBulletMark", ok: (n) => n === 1 },
  // [Doruk-Aksoy] Judged by the view the bridge reports (player.camera), which UZDoom's log cannot show, so UZDoom only plays them.
  { id: "weaponoffset", what: "A_WeaponOffset puts the weapon at 12,40 and WOF_ADD moves it 3,2 more",
    play: [`puke ${giveScript("ZxOffsetGun")}`, "wait 10", "use ZxOffsetGun", "wait 60"], cam: (v) => v.wsx === 15 && v.wsy === 42, shows: (v) => `${v.wsx},${v.wsy}` },
  { id: "blendfadein", what: "A_SetBlend's second alpha fades the view in from 0 toward 0.5", play: [...giveAndUse("ZxFadeIn"), "wait 20"],
    cam: (v) => v.blendA > 0.1 && v.blendA < 0.45, shows: (v) => `blend alpha ${v.blendA}` },
  { id: "blendclears", what: "A_SetBlend's fade ends clear, whatever alpha it reached", play: ["wait 60"], cam: (v) => v.blendA === 0, shows: (v) => `blend alpha ${v.blendA}` },
  { id: "mugshot", what: "A_SetMugshotState sets the mugshot of the player viewing from the actor", play: giveAndUse("ZxGrinner"),
    cam: (v) => v.mugshot === "Grin", shows: (v) => `mugshot "${v.mugshot}"` },
  { id: "telefreeze", what: "a teleport freezes the player for PlayerPawn's Player.TeleportFreezeTime of 18 tics", play: giveAndUse("ZxTeleA"),
    mark: "ZxFreezeA", ok: (n) => n === 19 },
  { id: "telenofreeze", what: "a powerup given with INVENTORY.NOTELEPORTFREEZE keeps a teleport from freezing the player",
    play: [`puke ${giveScript("ZxCalmGiver")}`, "wait 10", ...giveAndUse("ZxTeleB")], mark: "ZxFreezeB", ok: (n) => n === 1 },
  { id: "powerblinks", what: "a running-out powerup's blend blinks", play: [`puke ${giveScript("ZxBlinkGiver")}`, "wait 5"], samples: 24,
    cam: (vs) => vs.some((v) => v.invBlendA === 0) && vs.some((v) => v.invBlendA > 0), shows: (vs) => `blend alphas ${vs.map((v) => v.invBlendA).join(",")}` },
  { id: "noscreenblink", what: "INVENTORY.NOSCREENBLINK keeps a running-out powerup's blend steady", play: ["wait 60", `puke ${giveScript("ZxGlowGiver")}`, "wait 5"],
    samples: 24, cam: (vs) => steadyUntilGone(vs.map((v) => v.invBlendA)), shows: (vs) => `blend alphas ${vs.map((v) => v.invBlendA).join(",")}` },
  { id: "reflecttype", what: "PowerReflection.ReflectType reflects an attack with its own damage type",
    play: [...giveAndUse("ZxMirrorTest"), "wait 10"], mark: "ZxMirrorMark", ok: (n) => n === 1 },
  { id: "dropammo", what: "Ammo.DropAmmoFactorMultiplier doubles the half of its amount a monster drops",
    play: [...giveAndUse("ZxDropTest"), "wait 20", "+back;wait 4;-back", "+forward;wait 4;-forward", "wait 10"], mark: "ZxDropAmmo", ok: (n) => n === 10 },
  { id: "dropkeep", what: "A_DropItem's nomodifydrop keeps the item's own amount of 10",
    play: [...giveAndUse("ZxKeepTest"), "wait 20", "+back;wait 4;-back", "+forward;wait 4;-forward", "wait 10"], mark: "ZxKeepAmmo", ok: (n) => n === 10 },
  { id: "raisespeed", what: "A_Raise(12) raises a gun in 8 tics", play: [`puke ${giveScript("ZxQuickGun")}`, "wait 10", "use ZxQuickGun", "wait 60"],
    mark: "ZxRaiseTic", ok: (n) => n === 8 },
  { id: "lowerspeed", what: "A_Lower(12) lowers it in 8", play: ["wait 5", "use Pistol", "wait 60"], mark: "ZxLowerTic", ok: (n) => n === 8 },
  // [Doruk-Aksoy] Judged by the sounds the player's own instance lists playing, which UZDoom, run without sound, cannot list, so UZDoom only plays them.
  // [Doruk-Aksoy] The player still pushes while the channels are listed, since a loaded machine's round trips could outlast the sound, and lets go in the next step.
  { id: "pushsound", what: "a pushed actor plays its PushSound", play: [...giveAndUse("ZxGoPush"), "wait 20", "+forward", "wait 20"], heard: "zx/push" },
  { id: "puzzfail", what: "a puzzle item used where nothing takes it plays its PuzzleItem.FailSound", play: ["-forward", ...giveAndUse("ZxPuzzle")], heard: "zx/fail" },
  { id: "waterclimb", what: "Player.WaterClimbSpeed sets how fast a player climbs out of water up a ledge",
    play: [...giveAndUse("ZxGoPool"), "wait 20", "+forward;wait 35;-forward", "wait 10"], mark: "ZxClimbMark", ok: (n) => n === 1 },
  { id: "camerafov", what: "CameraFOV sets the FOV a player sees a camera actor with", play: [...giveAndUse("ZxCamOn"), "wait 10"],
    cam: (v) => Math.abs(v.viewFov - 45) < 0.5, shows: (v) => `view FOV ${v.viewFov}` },
  { id: "camerafovback", what: "the player's own FOV comes back with their own view", play: [...giveAndUse("ZxCamOff"), "wait 10"],
    cam: (v) => Math.abs(v.viewFov - 90) < 0.5, shows: (v) => `view FOV ${v.viewFov}` },
  // [Doruk-Aksoy] A still bob of 8 peaks at 4 under Player.ViewBob 0.5, within any 64 tics of its 120.
  { id: "viewbob", what: "Player.ViewBob scales how high the view bobs", play: ["stillbob 8", "wait 35"], samples: 64,
    cam: (vs) => bobPeak(vs) > 3.6 && bobPeak(vs) < 4.05, shows: (vs) => `still bob peaks at ${bobPeak(vs).toFixed(2)}` },
  { id: "viewbobspeed", what: "Player.ViewBobSpeed sets how fast a walking view bobs", play: ["stillbob 0", ...giveAndUse("ZxGoWalk"), "+forward", "wait 5"], samples: 12,
    cam: (vs) => bobPeak(vs) < 0.01 && spread(vs, "y") > 16, shows: (vs) => `walking bob peaks at ${bobPeak(vs).toFixed(2)} over ${spread(vs, "y").toFixed(0)} units` },
  // [Doruk-Aksoy] The climb's speed has worn off to nothing by the time the body is sampled.
  { id: "flybob", what: "Player.FlyBob 0 keeps a flying player's body from bobbing", play: ["-forward", "fly", "+moveup", "wait 5", "-moveup", "wait 150"], samples: 16,
    cam: (vs) => spread(vs, "z") < 0.01, shows: (vs) => `the body moves ${spread(vs, "z").toFixed(3)} up and down` },
  // [Doruk-Aksoy] Judged by a 20-degree look through the bridge (input.look), which UZDoom cannot take, so UZDoom only selects the weapon.
  { id: "lookscale", what: "Weapon.LookScale scales how far a look turns its holder", play: [`puke ${giveScript("ZxLookGun")}`, "wait 10", "use ZxLookGun", "wait 40"],
    look: 20, cam: (t) => Math.abs(t - 10) < 0.5, shows: (t) => `a 20-degree look turned ${t.toFixed(2)}` },
  // [Doruk-Aksoy] A raised weapon loops through DeadUp each tic its holder lies dead, so its mark fills to its MaxAmount of 10.
  { id: "deathready", what: "WEAPON.NODEATHDESELECT keeps a dead holder's weapon up and ready",
    play: [`puke ${giveScript("ZxDeadGun")}`, "fly", "wait 10", "use ZxDeadGun", "wait 60", "kill", "wait 30"], mark: "ZxDeadUp", ok: (n) => n === 10 },
  { id: "deathinput", what: "a dead holder's weapon without WEAPON.NODEATHINPUT still takes its User1 button", play: ["+user1;wait 3;-user1", "wait 20"],
    mark: "ZxDeadUser", ok: (n) => n === 1 },
  // [Doruk-Aksoy] A netgame refuses a second suicide within ten seconds of the first (sv_limitcommands, unsettable in a release build), so this kill waits it out.
  { id: "numbready", what: "a second weapon with both flags stays up through its holder's death",
    play: ["resurrect", "wait 20", `puke ${giveScript("ZxNumbGun")}`, "wait 10", "use ZxNumbGun", "wait 300", "kill", "wait 30"], mark: "ZxNumbUp", ok: (n) => n === 10 },
  { id: "numbinput", what: "WEAPON.NODEATHINPUT leaves the dead holder's User1 button unread", play: ["+user1;wait 3;-user1", "wait 20"],
    mark: "ZxNumbUser", ok: (n) => n === 0 },
  // [Doruk-Aksoy] Last, since the morphed player holds only its morph weapon.
  { id: "morphinvuln", what: "an invulnerable player's own A_Morph does nothing", mark: "ZxPigGun", ok: (n) => n === 0,
    play: ["resurrect", "wait 20", ...giveAndUse("ZxShieldUp"), ...giveAndUse("ZxMorphNot"), "wait 20"] },
  { id: "morphplayer", what: "A_Morph's MRF_IGNOREINVULN turns an invulnerable player into a player class, whose morph weapon it then holds",
    play: [...giveAndUse("ZxMorphMe"), "wait 20"], mark: "ZxPigGun", ok: (n) => n === 1 },
  { id: "morphkeeparmor", what: "A_Morph's MRF_KEEPARMOR leaves the player their armor", play: ["wait 1"], mark: "BasicArmor", ok: (n) => n === 100 },
  { id: "morphfreeze", what: "a teleport freezes the morphed player for its class's Player.TeleportFreezeTime of 7", play: giveAndUse("ZxTeleC"),
    mark: "ZxFreezeC", ok: (n) => n === 8 },
];

// [Doruk-Aksoy] How far a stock player's view stands off its eye height of 41 at most over some views, and how far a field ranges over them.
export const bobPeak = (vs) => Math.max(...vs.map((v) => Math.abs(v.viewz - v.z - 41)));
export const spread = (vs, field) => Math.max(...vs.map((v) => v[field])) - Math.min(...vs.map((v) => v[field]));

// [Doruk-Aksoy] Whether a step is judged by an inventory listing, which UZDoom's log shows too.
export const listed = (step) => Boolean(step.mark);

// [Doruk-Aksoy] What is wrong with a sound-judged step's listsoundchannels output, naming what did play, or null.
export function heardFault(step, channels) {
  if (new RegExp(`(^|\\s)${step.heard} at `).test(String(channels))) return null;
  const playing = [...String(channels).matchAll(/^(\S+) at \(/gm)].map((m) => m[1]);
  return `${step.id} (${step.what}; ${step.heard} not playing, only ${playing.join(", ") || "nothing"})`;
}

// [Doruk-Aksoy] What is wrong with a step's listing, naming the count read, or null.
export function stepFault(step, inv) {
  const n = count(inv, step.mark);
  return step.ok(n) ? null : `${step.id} (${step.what}; ${step.mark} ${n})`;
}

// [Doruk-Aksoy] What is wrong with a view-judged step's player.camera reading, or null.
export function camFault(step, view) {
  return step.cam(view) ? null : `${step.id} (${step.what}; ${step.shows(view)})`;
}

// [Doruk-Aksoy] An item's amount in a printinv listing, both engines writing "Class #id (amount/max)"; 0 when it is not there.
export function count(text, cls) {
  const m = new RegExp(`\\b${cls} #\\d+ \\((\\d+)/`).exec(String(text));
  return m ? Number(m[1]) : 0;
}

// [Doruk-Aksoy] Turns pickup switching off, so a weapon given only switches when a step asks: ours spells it switchonpickup 0.
const NO_SWITCH = { ours: "switchonpickup 0", uzdoom: "neverswitchonpickup 1" };

const verdict = (label, faults, pass) => (faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${pass}`);

// [Doruk-Aksoy] Plays every step on one instance, the player's own, and lists what its inventory missed.
async function playSteps(c) {
  await c.rpc("sim.resume", {}).catch(() => {});
  await cap.exec(c, NO_SWITCH.ours);
  const faults = [];
  for (const step of STEPS) {
    for (const cmd of step.play) {
      const wait = /^wait (\d+)$/.exec(cmd);
      if (wait) await cap.waitTics(c, Number(wait[1]));
      else await cap.exec(c, cmd);
    }
    const fault = await judgeStep(c, step);
    if (fault) faults.push(fault);
  }
  return faults;
}

// [Doruk-Aksoy] A step's fault by what judges it: the view, the sounds playing, or the inventory listing.
export async function judgeStep(c, step, exec = cap.exec) {
  if (step.look) return camFault(step, await turnedBy(c, step.look));
  if (step.cam) return camFault(step, await readViews(c, step.samples));
  if (step.heard) return heardFault(step, await exec(c, "listsoundchannels", { quietMs: 400 }));
  return stepFault(step, await exec(c, "printinv", { quietMs: 400 }));
}

// [Doruk-Aksoy] How many degrees a look of `yaw` turned the player's view, either way.
export const turnedFrom = (before, after) => Math.abs(((after - before + 540) % 360) - 180);
async function turnedBy(c, yaw) {
  const before = await c.rpc("player.camera", {});
  await c.rpc("input.look", { yaw });
  await cap.waitTics(c, 5);
  const after = await c.rpc("player.camera", {});
  return turnedFrom(before.yaw, after.yaw);
}

// [Doruk-Aksoy] A glow lit through at least a blink's 8-tic phase and every sample before it ran out, since a slow frame's tics can outlast the powerup.
export function steadyUntilGone(alphas, least = 12) {
  let end = alphas.length;
  while (end > 0 && alphas[end - 1] === 0) end--;
  return end >= least && alphas.slice(0, end).every((a) => a > 0);
}

// [Doruk-Aksoy] The view once, or a tic apart `samples` times for a step judged over time.
async function readViews(c, samples) {
  if (!samples) return c.rpc("player.camera", {});
  const views = [];
  for (let i = 0; i < samples; i++) {
    views.push(await c.rpc("player.camera", {}));
    await cap.waitTics(c, 1);
  }
  return views;
}

// [Doruk-Aksoy] An observer views from no one's eyes, so the mugshot a player's item set is not its own, as UZDoom's multiplayer check has it.
export async function observerFaults(c) {
  const view = await c.rpc("player.camera", {}).catch(() => null);
  return view && view.mugshot === "Grin" ? [`observer's mugshot "Grin", which only the player viewing from the actor gets`] : [];
}

// [Doruk-Aksoy] An offline launch turns god on, which would stop the reflection step's damage before it reflects, so the player plays without it as online.
export async function judgeLaunch(c, inst, label) {
  await ensureCheat(c, CHEATS.find((ch) => ch.command === "god"), cap, false);
  const faults = await playSteps(c);
  return { line: verdict(label, faults, `${STEPS.length} weapon steps pass`), failed: faults.length ? 1 : 0 };
}

export async function judgeNetplay(set, label) {
  const player = set.clients.find((cl) => cl.role === "player");
  const observer = set.clients.find((cl) => cl.role === "observer");
  const faults = await playSteps(player.c);
  const lines = [verdict(`${label} player ${player.player}`, faults, `${STEPS.length} weapon steps pass on the player's client`)];
  const seen = observer ? await observerFaults(observer.c) : [];
  if (observer) lines.push(verdict(`${label} observer`, seen, "its mugshot is its own"));
  return { lines, failed: faults.length || seen.length ? 1 : 0 };
}

// [Doruk-Aksoy] The same steps in UZDoom once its map has loaded, each printing its listing after an echo that names it.
export function uzdoomChain() {
  return [NO_SWITCH.uzdoom, "wait 35", ...STEPS.flatMap((s) => [...s.play, `echo zxstep ${s.id}`, "printinv"]), "wait 5", "quit"].join(";");
}

export function judgeUzdoomLog(log) {
  const parts = String(log).split(/zxstep (\w+)/);
  return STEPS.filter(listed).flatMap((s) => {
    const at = parts.indexOf(s.id);
    if (at < 0) return [`${s.id} printed nothing`];
    const fault = stepFault(s, parts[at + 1]);
    return fault ? [fault] : [];
  });
}

export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "decorateweapons-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "decorateweapons-uz.pk3");
  fs.writeFileSync(file, buildDecorateWeaponsPk3());
  const faults = judgeUzdoomLog(run({ pk3: file, map: "MAP01", chain: uzdoomChain(), dir: path.join(dir, "run"), timeoutMs: 90000 }));
  return { line: verdict("uzdoom", faults, `${STEPS.filter(listed).length} weapon steps pass in UZDoom`), failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];
// [Doruk-Aksoy] The legacy netcode and the snapshot overhaul, a player who fires and an observer.
// [Kaori-Chani] And level 3, where the client holds the CameraFOV step's camera only as a mirror.
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "decorateweapons", wad: buildDecorateWeaponsPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS,
    judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
}
