// [Doruk-Aksoy] UZDoom's weapon and inventory actions a player calls (features/decorate-uzdoom): exit 0 when CPF_STEALARMOR, A_ReFire's autoswitch, SWF_SELECTPRIORITY,
// A_SetInventory, WRF_ALLOWUSER2, A_RailAttack's limit and A_Morph each leave their mark in the player's inventory offline and on a player's client.
//
// usage:  node scenarios/decorateweapons.mjs [--uzdoom]   (--uzdoom plays the same steps in a UZDoom build and judges its log)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

const BAG_NUM = 31900, POST_NUM = 31901;

// [Doruk-Aksoy] A weapon a line each: its properties, then Ready (A_WeaponReady with readyFlags), Fire, and more states each returning to Ready, with Freedoom's fist or pistol sprites.
const weapon = (name, sprite, props, fire, ready = [], { readyFlags = "", more = {} } = {}) => `actor ${name} : Weapon
{
${props.map((p) => `\t${p}`).join("\n")}
\tStates
\t{
\tSpawn:
\t\t${sprite} A -1
\t\tStop
\tSelect:
\t\t${sprite} A 1 A_Raise
\t\tLoop
\tDeselect:
\t\t${sprite} A 1 A_Lower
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

// [Doruk-Aksoy] An inventory-bar item whose Use runs one action.
const usable = (name, action) => `actor ${name} : CustomInventory
{
\t+INVENTORY.INVBAR
\tStates
\t{
\tUse:
\t\tTNT1 A 0 ${action}
\t\tStop
\t}
}
`;

// [Doruk-Aksoy] NET script n+1 gives the player GIVES[n], since a client's give cheat hands it nothing; puke runs it in both engines.
export const GIVES = ["ZxStealFist", "ZxReGun", "ZxBestGun", "ZxSelBest", "ZxSetInv3", "ZxSetInv8", "ZxSetInv2", "ZxUserGun", "ZxUserMark", "ZxMorphMe", "ZxRailGun", "ZxBulletGun",
  "ZxOffsetGun", "ZxFadeIn", "ZxGrinner", "ZxTeleA", "ZxCalmGiver", "ZxTeleB", "ZxBlinkGiver", "ZxGlowGiver", "ZxDeadGun", "ZxDeadUser", "ZxNumbGun", "ZxNumbUser",
  "ZxTeleC"];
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
${usable("ZxMorphMe", 'A_Morph("ZxPigPlayer")')}
${weapon("ZxRailGun", "PISG", ["Weapon.SelectionOrder 2500", "Weapon.AmmoUse 0"],
  ['PISG A 0 A_RailAttack(10, 0, false, "", "", RGF_SILENT, 0, "ZxRailPuff", 0, 0, 0, 0, 1.0, 1.0, "None", 0, 90, 2)', "PISG A 10"])}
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
`;

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  m.thing({ x: 256, y: 176, angle: 270, type: BAG_NUM });
  [240, 304].forEach((y) => m.thing({ x: 256, y, angle: 270, type: POST_NUM }));
  // [Doruk-Aksoy] Starts of their own for the observer and others, so no joiner telefrags the player who punches.
  [2, 3, 4].forEach((type, i) => m.thing({ x: 64 + 64 * i, y: 448, angle: 270, type }));
  m.thing({ x: 448, y: 256, angle: 180, type: 14, id: TELE_TID });
  return m;
}

export const behavior = () => acsScripts(GIVES.map((cls, i) => ({ code: [PCD.PUSHNUMBER, i, PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY, PCD.TERMINATE],
  number: i + 1, type: SCRIPT.CLOSED, flags: SCRIPTF.NET })), GIVES);

export const buildDecorateWeaponsPk3 = () => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: behavior() })) }, { name: "decorate.txt", data: DECORATE }]);

// [Doruk-Aksoy] Gives the player an item through its NET script, then uses it.
const giveAndUse = (cls) => [`puke ${giveScript(cls)}`, "wait 10", `use ${cls}`, "wait 15"];

// [Doruk-Aksoy] Each step: the console commands that play it (a press held for exact tics by the console's own wait), and the item whose count it then judges.
export const STEPS = [
  { id: "punchsteal", what: "A_CustomPunch's CPF_STEALARMOR drains 20 damage into 20 armour",
    play: [`puke ${giveScript("ZxStealFist")}`, "wait 10", "use ZxStealFist", "wait 40", "+attack;wait 3;-attack", "wait 20"], mark: "BasicArmor", ok: (n) => n === 20 },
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
    samples: 24, cam: (vs) => vs.every((v) => v.invBlendA > 0), shows: (vs) => `blend alphas ${vs.map((v) => v.invBlendA).join(",")}` },
  // [Doruk-Aksoy] A raised weapon loops through DeadUp each tic its holder lies dead, so its mark fills to its MaxAmount of 10.
  { id: "deathready", what: "WEAPON.NODEATHDESELECT keeps a dead holder's weapon up and ready",
    play: [`puke ${giveScript("ZxDeadGun")}`, "wait 10", "use ZxDeadGun", "wait 60", "kill", "wait 30"], mark: "ZxDeadUp", ok: (n) => n === 10 },
  { id: "deathinput", what: "a dead holder's weapon without WEAPON.NODEATHINPUT still takes its User1 button", play: ["+user1;wait 3;-user1", "wait 20"],
    mark: "ZxDeadUser", ok: (n) => n === 1 },
  // [Doruk-Aksoy] A netgame refuses a second suicide within ten seconds of the first (sv_limitcommands, unsettable in a release build), so this kill waits it out.
  { id: "numbready", what: "a second weapon with both flags stays up through its holder's death",
    play: ["resurrect", "wait 20", `puke ${giveScript("ZxNumbGun")}`, "wait 10", "use ZxNumbGun", "wait 300", "kill", "wait 30"], mark: "ZxNumbUp", ok: (n) => n === 10 },
  { id: "numbinput", what: "WEAPON.NODEATHINPUT leaves the dead holder's User1 button unread", play: ["+user1;wait 3;-user1", "wait 20"],
    mark: "ZxNumbUser", ok: (n) => n === 0 },
  // [Doruk-Aksoy] Last, since the morphed player holds only its morph weapon.
  { id: "morphplayer", what: "A_Morph turns the player into a player class, whose morph weapon it then holds", play: ["resurrect", "wait 20", ...giveAndUse("ZxMorphMe"), "wait 20"],
    mark: "ZxPigGun", ok: (n) => n === 1 },
  { id: "morphfreeze", what: "a teleport freezes the morphed player for its class's Player.TeleportFreezeTime of 7", play: giveAndUse("ZxTeleC"),
    mark: "ZxFreezeC", ok: (n) => n === 8 },
];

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
    const fault = step.cam ? camFault(step, await readViews(c, step.samples)) : stepFault(step, await cap.exec(c, "printinv", { quietMs: 400 }));
    if (fault) faults.push(fault);
  }
  return faults;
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

export async function judgeLaunch(c, inst, label) {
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
  return STEPS.filter((s) => !s.cam).flatMap((s) => {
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
  return { line: verdict("uzdoom", faults, `${STEPS.filter((s) => !s.cam).length} weapon steps pass in UZDoom`), failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", noGl: true }];
// [Doruk-Aksoy] The legacy netcode and the snapshot overhaul, a player who fires and an observer.
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "decorateweapons", wad: buildDecorateWeaponsPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS,
    judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
}
