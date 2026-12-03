// [Doruk-Aksoy] UZDoom's sector damage model (features/sector-damage): exit 0 when the player, set down in each damaging sector for 64 tics,
// and each probe a hurtmonsters sector holds, end with the health UZDoom's leave them: the specials' old damage, UDMF's damage keys,
// Sector_SetDamage's five arguments and ACS SetSectorDamage's type and interval. The build before had no interval, no keys and no monsters.
//
// usage:  node scenarios/sectordamage.mjs
//         node scenarios/sectordamage.mjs --uzdoom     UZDoom (FUACTL_UZDOOM): the same map's healths, the reference
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, AcsScript, callFunc, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [Doruk-Aksoy] Each player case: the sector's special and UDMF keys, how its damage is set at run time, and the health the player starts at.
export const CASES = [
  { name: "nukage (71)", sector: { special: 71 } },
  { name: "hellslime (69)", sector: { special: 69 } },
  { name: "super hellslime (80)", sector: { special: 80 } },
  { name: "wimpy lava (82)", sector: { special: 82 } },
  { name: "Sector_Heal (196)", sector: { special: 196 }, health: 50 },
  { name: "Boom fire bits (0x100)", sector: { special: 0x100 } },
  { name: "Boom 20 a hurt (0x300)", sector: { special: 0x300 } },
  { name: "UDMF fire 3 every 8 tics", sector: { damageamount: 3, damageinterval: 8, damagetype: "Fire" } },
  { name: "UDMF heal 2 every 8 tics", sector: { damageamount: -2, damageinterval: 8 }, health: 90 },
  { name: "Sector_SetDamage 2 every 8 tics", setDamage: [2, 0, 8, 0] },
  { name: "Sector_SetDamage 10, the old buckets", setDamage: [10, 0] },
  { name: "SetSectorDamage 4 slime every 16 tics", acsDamage: [4, "Slime", 16] },
  { name: "UDMF damage 3 every 16 tics over nukage's", sector: { special: 71, damageamount: 3, damageinterval: 16 } },
  // [Doruk-Aksoy] Lava leaks through any normal suit; UZDoom's PowerIronFeet Mode Full stops even that.
  { name: "wimpy lava in a normal suit", sector: { special: 82 }, suit: "ZxNormalFeet" },
  { name: "wimpy lava in a Mode Full suit", sector: { special: 82 }, suit: "ZxFullFeet" },
];
// [Doruk-Aksoy] Each probe case: a shootable 1000-health thing, standing or floating 32 up, in a sector with these keys.
export const PROBES = [
  { name: "a probe in a hurtmonsters sector", sector: { damageamount: 5, damageinterval: 8, hurtmonsters: true } },
  { name: "a floating probe in a hurtmonsters sector that harms in air", sector: { damageamount: 5, damageinterval: 8, hurtmonsters: true, harminair: true }, floats: true },
  { name: "a floating probe in a hurtmonsters sector", sector: { damageamount: 5, damageinterval: 8, hurtmonsters: true }, floats: true },
  { name: "a probe on nukage, which hurts no monster", sector: { special: 71 } },
  // [Doruk-Aksoy] uzdoom@34dc20451: the actor flags, a 3D floor's control sector and a TERRAIN flat; the build before hurt all three probes alike or not at all.
  { name: "a +NOSECTORDAMAGE probe in a hurtmonsters sector", sector: { damageamount: 5, damageinterval: 8, hurtmonsters: true }, type: "nodamage" },
  { name: "a +FORCESECTORDAMAGE probe on nukage", sector: { special: 71 }, type: "force" },
  { name: "a probe on a 3D floor whose control sector hurts monsters", floor3d: { damageamount: 5, damageinterval: 8, hurtmonsters: true } },
  { name: "a probe on a hurting TERRAIN flat in a hurtmonsters sector", sector: { texturefloor: "FLAT14", hurtmonsters: true } },
  // [Doruk-Aksoy] uzdoom@057cc0678: UZDoom's numbers in ZDoom's namespace, a killed probe (it has no Death state) reading 0.
  { name: "a probe on nukage beside Boom's silent bit (0x2000), hurting monsters", sector: { special: 0x2000 | 71, hurtmonsters: true } },
  { name: "a probe on MBF21's death bit (0x8000), hurting monsters", sector: { special: 0x8000, hurtmonsters: true } },
  // [Doruk-Aksoy] UZDoom reads the key as a short: 0x10000 is dropped, and 0x8000's sign brings the kill-monsters bit even where monsters are not hurt.
  { name: "a probe on 0x10000, which UZDoom's short read drops", sector: { special: 0x10000 } },
  { name: "a probe on 0x8000, whose sign kills monsters", sector: { special: 0x8000 } },
];
export const PROBE = { ednum: 20503, floatEdnum: 20504, noDamageEdnum: 20505, forceEdnum: 20506, tid0: 60, health: 1000 };
const PROBE_EDNUM = { nodamage: PROBE.noDamageEdnum, force: PROBE.forceEdnum };
export const TERRAIN = "terrain ZxHotFloor\n{\n  damageamount 3\n  damagetimemask 7\n}\nfloor FLAT14 ZxHotFloor\n";
const SET_3D_FLOOR = 160;
const CONTROL = (k) => 500 + k;	// [Doruk-Aksoy] a 3D floor probe's control sector
export const DECORATE = `actor ZxDamageProbe ${PROBE.ednum}
{
  Radius 16
  Height 32
  Health ${PROBE.health}
  +SOLID
  +SHOOTABLE
  +NOBLOOD
  States
  {
  Spawn:
    COL1 A -1
    Stop
  }
}
actor ZxDamageFloater : ZxDamageProbe ${PROBE.floatEdnum}
{
  +NOGRAVITY
}
actor ZxNoSectorDamageProbe : ZxDamageProbe ${PROBE.noDamageEdnum}
{
  +NOSECTORDAMAGE
}
actor ZxForceSectorDamageProbe : ZxDamageProbe ${PROBE.forceEdnum}
{
  +FORCESECTORDAMAGE
}
actor ZxNormalFeet : PowerIronFeet
{
  Powerup.Duration -60
}
actor ZxFullFeet : PowerIronFeet
{
  Powerup.Duration -60
  Powerup.Mode "Full"
}
`;
export const STRINGS = ["sd", " ", "Slime", "ZxNormalFeet", "ZxFullFeet"];
export const TAG = (i) => i + 1;
const PROBE_TAG = (k) => CASES.length + k + 1;
const X = (i) => 96 + i * 128;
const WINDOW = 64;
const APROP_HEALTH = 0;
const SECTOR_SETDAMAGE = 214;
const ACSF_SETSECTORDAMAGE = 94;

// [Doruk-Aksoy] A room, each case's sector in a row and each probe's after them, the player starting clear of all of them.
export function buildDamageMap() {
  const m = new UdmfMap();
  const all = CASES.length + PROBES.length;
  const room = m.room(0, 0, 128 * all + 128, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const edge = () => ({ texturetop: "STARTAN2", texturebottom: "STARTAN2" });
  CASES.forEach((c, i) => m.block(X(i), 200, X(i) + 96, 296, { ...ROOM, ...(c.sector || {}), id: TAG(i) }, room, edge, edge));
  PROBES.forEach((p, k) => {
    const i = CASES.length + k;
    m.block(X(i), 200, X(i) + 96, 296, { ...ROOM, ...(p.sector || {}), id: PROBE_TAG(k) }, room, edge, edge);
    if (p.floor3d) {
      // [Doruk-Aksoy] A solid 3D floor from 0 to 64 over the probe's block, its control sector a room of its own past the north wall.
      const plain = { texturemiddle: "STARTAN2" };
      m.room(X(i), 600, X(i) + 96, 696, { ...ROOM, heightceiling: 64, ...p.floor3d, id: CONTROL(k) },
        (e) => e === "west" ? { side: plain, line: { special: SET_3D_FLOOR, arg0: PROBE_TAG(k), arg1: 1, arg2: 0, arg3: 255 } } : { side: plain });
    }
    const type = p.floats ? PROBE.floatEdnum : (PROBE_EDNUM[p.type] || PROBE.ednum);
    const height = p.floats ? 32 : p.floor3d ? 64 : 0;
    m.thing({ x: X(i) + 48, y: 248, angle: 0, type, id: PROBE.tid0 + k, ...(height ? { height } : {}) });
  });
  m.thing({ x: 48, y: 64, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] Script 1, run by the player: the run-time damage set, then for each case the player set down in its sector on the second tic of a
// 64-tic cycle with its starting health, read 64 tics later into map variable k; then the probes' healths reset and read the same way, and all printed.
// [Doruk-Aksoy] The run-time damage: each case's Sector_SetDamage (214) and ACS SetSectorDamage (ACSF 94).
export function setDamageWords() {
  return CASES.flatMap((c, i) => [
    ...(c.setDamage ? callSpecial(SECTOR_SETDAMAGE, [TAG(i), ...c.setDamage]) : []),
    ...(c.acsDamage ? [...callFunc(ACSF_SETSECTORDAMAGE, [TAG(i), c.acsDamage[0], STRINGS.indexOf(c.acsDamage[1]), c.acsDamage[2]]), PCD.DROP] : []),
  ]);
}

export function buildScript() {
  const s = new AcsScript().emit(...setDamageWords());
  const align = (k) => s.label(`align${k}`).emit(PCD.TIMER, PCD.PUSHNUMBER, WINDOW, PCD.MODULUS, PCD.PUSHNUMBER, 1, PCD.EQ).jump(PCD.IFGOTO, `go${k}`)
    .emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, `align${k}`).label(`go${k}`);
  const setHealth = (tid, health) => s.emit(PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, APROP_HEALTH, PCD.PUSHNUMBER, health, PCD.SETACTORPROPERTY);
  const readHealth = (tid, v) => s.emit(PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, APROP_HEALTH, PCD.GETACTORPROPERTY, PCD.ASSIGNMAPVAR, v);
  const moveTo = (x, y) => s.emit(PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, x * 65536, PCD.PUSHNUMBER, y * 65536, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0,
    PCD.SETACTORPOSITION, PCD.DROP);
  CASES.forEach((c, i) => {
    align(i);
    moveTo(X(i) + 48, 248);
    setHealth(0, c.health || 100);
    if (c.suit) s.emit(PCD.PUSHNUMBER, STRINGS.indexOf(c.suit), PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY);
    s.emit(PCD.DELAYDIRECT, WINDOW);
    readHealth(0, i);
    if (c.suit) s.emit(PCD.PUSHNUMBER, STRINGS.indexOf(c.suit), PCD.PUSHNUMBER, 1, PCD.TAKEINVENTORY);
  });
  moveTo(48, 64);
  setHealth(0, 100);
  align(CASES.length);
  PROBES.forEach((p, k) => setHealth(PROBE.tid0 + k, PROBE.health));
  s.emit(PCD.DELAYDIRECT, WINDOW);
  PROBES.forEach((p, k) => readHealth(PROBE.tid0 + k, CASES.length + k));
  s.emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING);
  for (let v = 0; v < CASES.length + PROBES.length; v++) s.emit(PCD.PUSHNUMBER, 1, PCD.PRINTSTRING, PCD.PUSHMAPVAR, v, PCD.PRINTNUMBER);
  return s.emit(PCD.ENDLOG, PCD.TERMINATE).words();
}

export function buildDamageWad() {
  return wad([{ name: "DECORATE", data: Buffer.from(DECORATE, "latin1") }, { name: "TERRAIN", data: Buffer.from(TERRAIN, "latin1") },
    ...mapLumps("MAP01", buildDamageMap(), { behavior: acsScripts([{ code: buildScript(), type: SCRIPT.CLOSED, number: 1 }], STRINGS) })]);
}

// [Doruk-Aksoy] Script 1's healths, one a case and then one a probe, or null.
export function parseHealths(log) {
  const m = /sd((?: -?\d+){2,})/.exec(String(log));
  return m ? m[1].trim().split(" ").map(Number) : null;
}

export const LABELS = [...CASES.map((c) => `the player on ${c.name}`), ...PROBES.map((p) => p.name)];

// [Doruk-Aksoy] Where UZDoom's GL leaves each health (`--uzdoom`, 2026-12-01, the last nine probes 2026-12-03).
export const UZDOOM_HEALTHS = [90, 80, 60, 80, 52, 90, 60, 76, 100, 84, 80, 84, 88, 80, 100, 960, 960, 1000, 1000, 1000, 990, 960, 976, 990, 0, 1000, 0];

export function judgeHealths(got, want = UZDOOM_HEALTHS) {
  if (!got) return ["script 1 logged no healths"];
  if (!want) return ["no UZDoom reference healths recorded"];
  return LABELS.flatMap((l, k) => (got[k] === want[k] ? [] : [`${l} ends at ${got[k]} health, not UZDoom's ${want[k]}`]));
}

// [Doruk-Aksoy] Every case's window and an alignment each, which script 1 needs before it logs.
export const RUN_TICS = (CASES.length + 3) * WINDOW;

export async function judgeLaunch(c, inst, label, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, listen = cap.listen } = deps;
  await waitTics(c, 10);
  // [Doruk-Aksoy] The scenario sandbox turns god mode on, and a god takes no sector damage: off again, `god` being a toggle.
  if (/Mode ON/i.test(await exec(c, "god", { quietMs: 300 }))) await exec(c, "god", { quietMs: 300 });
  const heard = listen(c);
  let log;
  try {
    await exec(c, "puke 1", { quietMs: 100 });
    await waitTics(c, RUN_TICS, { timeoutMs: 120000 });
    log = heard.text();
  } finally { heard.off(); }
  const faults = judgeHealths(parseHealths(log));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: every damaging sector leaves the health UZDoom's does`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];
export const UZDOOM_CHAIN = `wait 35;puke 1;wait ${RUN_TICS};quit`;

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "sectordamage-uzdoom-"));
  const file = path.join(dir, "sectordamage.wad");
  fs.writeFileSync(file, buildDamageWad());
  const healths = parseHealths(runUzdoom({ pk3: file, map: "MAP01", chain: UZDOOM_CHAIN, dir, backend: "gl", timeoutMs: 120000 }));
  console.log(`UZDoom: ${JSON.stringify(healths)} (${dir})`);
  process.exit(healths ? 0 : 1);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "sectordamage", wad: buildDamageWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
