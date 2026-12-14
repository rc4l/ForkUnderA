// [Doruk-Aksoy] A_ClientsideACSExecute on snapshot mirrors: exit 0 when each networked monster's Pain frame runs its CLIENTSIDE script once a pain on every client and never on the server,
// [Doruk-Aksoy] offline, on the legacy netcode and at snapshot levels 2 and 3, the activator being the monster, whether its argument calls a script or its name is worked out as it runs; a mirror that
// [Doruk-Aksoy] does not animate runs nothing; and the server's classifier keeps a +CLIENTSIDEONLY class calling a CLIENTSIDE script cosmetic and makes one calling a server script networked.
//
// usage:  node scenarios/netclientsideacs.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { addPlayerStarts, onSnapshots, result } from "../src/netacs.mjs";
import { readEngineLog, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] PCD_ACTIVATORTID, which acs.mjs does not name.
const ACTIVATORTID = 248;
export const PAINS = 4, PAIN_GAP_TICS = 30, PROBE_TICS = 70;
// [Doruk-Aksoy] The monsters, and the name and first argument each passes: the caller's is CallACS's 1, a script's result unless it sets one, plus 2, and the picker's name is its own tag, read as the frame runs.
export const PAINER = { cls: "ZxCsPainer", ed: 20500, tid: 5, arg: 1, x: 448, name: '"ZxCsPain"', argText: "1" };
export const CALLER = { cls: "ZxCsCaller", ed: 20501, tid: 6, arg: 3, x: 576, name: '"ZxCsPain"', argText: 'CallACS("ZxCsSeven") + 2' };
export const PICKER = { cls: "ZxCsPicker", ed: 20502, tid: 7, arg: 5, x: 320, name: "GetTag()", argText: "5", tag: "ZxCsPain" };
export const MONSTERS = [PAINER, CALLER, PICKER];

// [Doruk-Aksoy] Actors that call ZxCsProbe with their own argument where DnD found mirrors skipped it: a zero-tic chain and a NoDelay frame at the first tic, the chain on a missile,
// [Doruk-Aksoy] a missile's Death after it strikes a wall, slow or fast, and a frame after a timed one, which always ran; each spawned once by script 2 at (x, y), facing east.
const CALL = (arg) => `A_ClientsideACSExecute("ZxCsProbe", ${arg})`;
export const PROBES = [
  { cls: "ZxCsZero", arg: 4, x: 448, y: 320, props: ["+NOINTERACTION"], states: ["Spawn:", "BAL1 A 0", `BAL1 A 0 ${CALL(4)}`, "BAL1 A 35", "Stop"] },
  { cls: "ZxCsNoDelay", arg: 5, x: 512, y: 320, props: ["+NOINTERACTION"], states: ["Spawn:", `BAL1 A 0 NoDelay ${CALL(5)}`, "BAL1 A 35", "Stop"] },
  { cls: "ZxCsMissile", arg: 6, x: 576, y: 320, props: ["Projectile", "Speed 2", "Radius 4", "Height 4"],
    states: ["Spawn:", "BAL1 A 0", `BAL1 A 0 ${CALL(6)}`, "Fly:", "BAL1 A 35", "Stop", "Death:", "BAL1 A 0", "Stop"] },
  { cls: "ZxCsBoom", arg: 8, x: 704, y: 384, props: ["Projectile", "Speed 10", "Radius 4", "Height 4"],
    states: ["Spawn:", "BAL1 A 0", "BAL1 A 0 A_ChangeVelocity(10, 0, 0, CVF_REPLACE)", "Fly:", "BAL1 A 1", "Loop", "Death:", `TNT1 A 0 ${CALL(8)}`, "BAL1 A 10", "Stop"] },
  // [Doruk-Aksoy] Two tics from the wall at DnD's speed, so a client may first see it in its Death.
  { cls: "ZxCsBoomFast", arg: 9, x: 960, y: 448, props: ["Projectile", "Speed 30", "Radius 4", "Height 4"],
    states: ["Spawn:", "BAL1 A 0", "BAL1 A 0 A_ChangeVelocity(30, 0, 0, CVF_REPLACE)", "Fly:", "BAL1 A 1", "Loop", "Death:", `TNT1 A 0 ${CALL(9)}`, "BAL1 A 10", "Stop"] },
  // [Doruk-Aksoy] One that strikes the wall on its second tic, so a client first sees it in its Death.
  { cls: "ZxCsBoomWall", arg: 11, x: 1012, y: 448, props: ["Projectile", "Speed 30", "Radius 4", "Height 4"],
    states: ["Spawn:", "BAL1 A 0", "BAL1 A 0 A_ChangeVelocity(30, 0, 0, CVF_REPLACE)", "Fly:", "BAL1 A 1", "Loop", "Death:", `TNT1 A 0 ${CALL(11)}`, "BAL1 A 10", "Stop"] },
  // [Doruk-Aksoy] One the player's client summons, flying along the player's aim as DnD's did.
  { cls: "ZxCsBoomAimed", arg: 10, summoned: true, props: ["Projectile", "Speed 30", "Radius 4", "Height 4"],
    states: ["Spawn:", "BAL1 A 0", "BAL1 A 0 A_ChangeVelocity(30, 0, 0, CVF_RELATIVE | CVF_REPLACE)", "Fly:", "BAL1 A 1", "Loop", "Death:", `TNT1 A 0 ${CALL(10)}`, "BAL1 A 10", "Stop"] },
  { cls: "ZxCsLate", arg: 7, x: 640, y: 320, props: ["+NOINTERACTION"], states: ["Spawn:", "BAL1 A 8", `BAL1 A 0 ${CALL(7)}`, "BAL1 A 35", "Stop"] },
  // [Doruk-Aksoy] First-tic chains that jump, as a base class shares its Spawn: from a timed frame's action, and a zero-tic A_JumpIf past a frame it skips.
  { cls: "ZxCsJump", arg: 12, x: 768, y: 320, props: ["Projectile", "Speed 2", "Radius 4", "Height 4"],
    states: ["Spawn:", "TNT1 A 0", 'TNT1 A 35 A_Jump(256, "Go")', "Wait", "Go:", `TNT1 A 0 ${CALL(12)}`, "BAL1 A 35", "Stop"] },
  { cls: "ZxCsJumpIf", arg: 13, skips: 99, x: 832, y: 320, props: ["+NOINTERACTION"],
    states: ["Spawn:", "TNT1 A 0", 'TNT1 A 0 A_JumpIf(health > 0, "Go")', `TNT1 A 0 ${CALL(99)}`, "BAL1 A 35", "Stop", "Go:", `TNT1 A 0 ${CALL(13)}`, "BAL1 B 35", "Stop"] },
  // [Doruk-Aksoy] A BulletPuff subclass as DnD's Moontrap ring spawns it, and a missile whose chain calls, summoned by the player's client.
  { cls: "ZxCsPuff", arg: 14, copy: true, x: 896, y: 320, base: "BulletPuff", props: ["RenderStyle None", "+ALWAYSPUFF", "+PUFFGETSOWNER", "+MISSILE"],
    states: ["Spawn:", "TNT1 A 0", `TNT1 A 0 ${CALL(14)}`, "TNT1 A 105", "Stop"] },
  { cls: "ZxCsSummonedChain", arg: 15, summoned: true, props: ["Projectile", "Speed 2", "Radius 4", "Height 4"],
    states: ["Spawn:", "TNT1 A 0", `TNT1 A 0 ${CALL(15)}`, "Fly:", "BAL1 A 35", "Stop", "Death:", "TNT1 A 0", "Stop"] },
];
// [Doruk-Aksoy] A weapon whose Select calls it with 1, given by script 3, which the player's client pukes, then selected with `use` as a player selects it, never on pickup (ARMED).
export const ARMED = { neverswitchonpickup: 1 };
export const WEAPON = { cls: "ZxCsWeapon", arg: 1 };
export const STRINGS = ["zxcs pain ", " ", ...MONSTERS.map((m) => m.cls), "zxcs probe ", ...PROBES.map((p) => p.cls), WEAPON.cls];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

const monster = (m) => `actor ${m.cls}
{
  Monster
  Health 100000
  PainChance 256
  Radius 20
  Height 56
  Mass 100000${m.tag ? `\n  Tag "${m.tag}"` : ""}
  States
  {
  Spawn:
    POSS A -1
    Stop
  Pain:
    POSS G 4 A_ClientsideACSExecute(${m.name}, ${m.argText})
    POSS G 4
    Goto Spawn
  }
}
`;

// [Doruk-Aksoy] Two inert +CLIENTSIDEONLY classes the classifier judges by the script each runs.
const glow = (cls, script) => `actor ${cls}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 1
    TNT1 A 1 A_ClientsideACSExecute("${script}")
    TNT1 A -1
    Stop
  }
}
`;
export const GLOWS = { cosmetic: "ZxCsGlow", networked: "ZxCsGlowServer" };

const probe = (p) => [`actor ${p.cls}${p.base ? ` : ${p.base}` : ""}`, "{", ...p.props.map((l) => `  ${l}`), "  States", "  {", ...p.states.map((l) => (l.endsWith(":") ? `  ${l}` : `    ${l}`)), "  }", "}", ""].join("\n");
const weapon = `actor ${WEAPON.cls} : Weapon
{
  Weapon.AmmoUse 0
  Weapon.SelectionOrder 1
  States
  {
  Ready:
    PISG A 1 A_WeaponReady
    Loop
  Deselect:
    PISG A 1 A_Lower
    Loop
  Select:
    TNT1 A 0 ${CALL(WEAPON.arg)}
  SelectLoop:
    PISG A 1 A_Raise
    Loop
  Fire:
    PISG A 4
    Goto Ready
  }
}
`;

export const DECORATE = [...MONSTERS.map(monster), glow(GLOWS.cosmetic, "ZxCsGlowRun"), glow(GLOWS.networked, "ZxCsServer"), ...PROBES.map(probe), weapon].join("\n");

// [Doruk-Aksoy] ZxCsPain logs its argument, whether its activator is one of the monsters, and the activator's tid; script 1 hurts every monster once.
export function behavior() {
  const isMonster = [...callFunc(ACSF.CheckActorClass, [0, S[PAINER.cls]]),
    ...MONSTERS.slice(1).flatMap((m) => [...callFunc(ACSF.CheckActorClass, [0, S[m.cls]]), PCD.ADD])];
  const space = [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING];
  const pain = [PCD.BEGINPRINT, PCD.PUSHNUMBER, S["zxcs pain "], PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, 0, PCD.PRINTNUMBER, ...space, ...isMonster, PCD.PRINTNUMBER,
    ...space, ACTIVATORTID, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
  const hurt = [...MONSTERS.flatMap((m) => callSpecial(SPECIAL.Thing_Damage, [m.tid, 1, 0])), PCD.TERMINATE];
  const probeLog = [PCD.BEGINPRINT, PCD.PUSHNUMBER, S["zxcs probe "], PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, 0, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
  const spawnProbes = [...PROBES.filter((p) => !p.summoned).flatMap((p) => [...callFunc(ACSF.SpawnForced, [S[p.cls], p.x << 16, p.y << 16, 32 << 16, 0, 0]), PCD.DROP]), PCD.TERMINATE];
  const arm = [PCD.PUSHNUMBER, S[WEAPON.cls], PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY, PCD.TERMINATE];
  return acsScripts([
    { code: hurt, type: SCRIPT.CLOSED, number: 1 },
    { code: spawnProbes, type: SCRIPT.CLOSED, number: 2 },
    { code: arm, type: SCRIPT.CLOSED, number: 3, flags: SCRIPTF.NET },
    { name: "ZxCsProbe", code: probeLog, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 1 },
    { name: "ZxCsPain", code: pain, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 1 },
    { name: "ZxCsSeven", code: [PCD.TERMINATE], type: SCRIPT.CLOSED },
    { name: "ZxCsGlowRun", code: [PCD.TERMINATE], type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE },
    { name: "ZxCsServer", code: [PCD.TERMINATE], type: SCRIPT.CLOSED },
  ], STRINGS);
}

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  for (const mon of MONSTERS) m.thing({ x: mon.x, y: 640, angle: 270, type: mon.ed, id: mon.tid });
  return m;
}

export const buildClientsideAcsPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: behavior() })) },
  { name: "decorate.txt", data: DECORATE },
  { name: "mapinfo.txt", data: `DoomEdNums\n{\n${MONSTERS.map((m) => `  ${m.ed} = ${m.cls}\n`).join("")}}\n` },
]);

// [Doruk-Aksoy] The runs a machine should make of each monster's frame, n of every one.
export const want = (n) => Object.fromEntries(MONSTERS.map((m) => [m.cls, n]));

// [Doruk-Aksoy] Each ZxCsPain line a log holds: the argument, whether a monster ran it, and its tid.
export const painLines = (text) => [...String(text).matchAll(/zxcs pain (-?\d+) (-?\d+) (-?\d+)/g)].map((m) => ({ arg: Number(m[1]), monster: Number(m[2]), tid: Number(m[3]) }));

// [Doruk-Aksoy] What is wrong with the lines one machine logged against the runs it should have made of each monster's frame.
export function painFaults(who, lines, want) {
  const faults = [];
  for (const mon of MONSTERS) {
    if (want[mon.cls] === undefined) continue;
    const ran = lines.filter((l) => l.arg === mon.arg).length;
    if (ran !== want[mon.cls]) faults.push(`${who} ran ${mon.cls}'s script ${ran} times, not ${want[mon.cls]}`);
  }
  const strays = lines.filter((l) => l.monster !== 1);
  if (strays.length) faults.push(`${who} ran it ${strays.length} times without a monster as its activator`);
  return faults;
}

// [Doruk-Aksoy] Each ZxCsProbe line's argument a log holds.
export const probeLines = (text) => [...String(text).matchAll(/zxcs probe (-?\d+)/g)].map((m) => Number(m[1]));

// [Doruk-Aksoy] The runs a machine should make of each probe and of the weapon's Select, by argument: `n` of each mirrored probe, `copies` of each a client gets as a cosmetic copy (a +NONETID one), none of a frame a probe's jump skips, `select` of the weapon's, which none judges when undefined.
export const probeWant = (n, select, copies = n) => ({ ...Object.fromEntries(PROBES.map((p) => [p.arg, p.copy ? copies : n])), ...Object.fromEntries(PROBES.filter((p) => p.skips).map((p) => [p.skips, 0])),
  ...(select === undefined ? {} : { [WEAPON.arg]: select }) });

const PROBE_NAMES = Object.fromEntries([...PROBES.map((p) => [p.arg, p.cls]), ...PROBES.filter((p) => p.skips).map((p) => [p.skips, `${p.cls}'s skipped frame`]), [WEAPON.arg, `${WEAPON.cls}'s Select`]]);

// [Doruk-Aksoy] What is wrong with the probe runs one machine logged against those it should have made.
export function probeFaults(who, args, want) {
  const faults = [];
  for (const [arg, n] of Object.entries(want)) {
    const ran = args.filter((a) => a === Number(arg)).length;
    if (ran !== n) faults.push(`${who} ran ${PROBE_NAMES[arg]}'s script ${ran} times, not ${n}`);
  }
  return faults;
}

// [Doruk-Aksoy] The lines a log gained since `before` characters.
const newLines = (inst, before) => painLines(readEngineLog(inst).slice(before));
const newProbes = (inst, before) => probeLines(readEngineLog(inst).slice(before));

// [Doruk-Aksoy] Script 2 spawns the probes on the host, script 3 arms the player, who selects the weapon, and every watcher waits out the slowest, the missile's flight into the wall.
async function runProbes(host, armer, watchers) {
  await cap.exec(host, "puke 2", { quietMs: 100 });
  for (const p of PROBES.filter((q) => q.summoned)) await cap.exec(armer, `summon ${p.cls}`, { quietMs: 100 });
  await cap.exec(armer, "puke 3", { quietMs: 100 });
  await cap.waitTics(armer, 10);
  await cap.exec(armer, `use ${WEAPON.cls}`, { quietMs: 100 });
  await cap.waitTics(host, PROBE_TICS);
  for (const c of watchers) await cap.waitTics(c, 20);
}

// [Doruk-Aksoy] Hurts every monster PAINS times, each pain over before the next, and waits out the last.
async function hurtAll(host, watchers) {
  for (let i = 0; i < PAINS; i++) {
    await cap.exec(host, "puke 1", { quietMs: 100 });
    await cap.waitTics(host, PAIN_GAP_TICS);
  }
  for (const c of watchers) await cap.waitTics(c, 20);
}

export async function judgeLaunch(c, inst, label) {
  const before = readEngineLog(inst).length;
  await cap.waitTics(c, 5);
  await hurtAll(c, [c]);
  await runProbes(c, c, [c]);
  const faults = [...painFaults("the game", newLines(inst, before), want(PAINS)), ...probeFaults("the game", newProbes(inst, before), probeWant(1, 1))];
  return result(label, faults, `every monster ran its script ${PAINS} times, every probe and the weapon's Select once`);
}

// [Doruk-Aksoy] The classifier's row for each glow class, from the server's fua_snap_cosmetics.
export function glowFaults(text) {
  const row = (cls) => (String(text).split("\n").find((l) => l.trim().startsWith(`${cls}:`)) || "").trim();
  const faults = [];
  const cosmetic = row(GLOWS.cosmetic), networked = row(GLOWS.networked);
  if (!/no server copy/.test(cosmetic) || !/inert/.test(cosmetic)) faults.push(`the classifier made ${GLOWS.cosmetic} "${cosmetic || "nothing"}", not inert with no server copy`);
  if (!/runs server script ZxCsServer/.test(networked)) faults.push(`the classifier made ${GLOWS.networked} "${networked || "nothing"}", not networked for running ZxCsServer`);
  return faults;
}

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const members = [set.server, ...set.clients];
  const before = members.map((m) => readEngineLog(m.inst).length);
  await cap.waitTics(sc, 10);
  await hurtAll(sc, set.clients.map((m) => m.c));
  const player = set.clients.find((m) => m.role === "player") || set.clients[0];
  await runProbes(sc, player.c, set.clients.map((m) => m.c));
  const faults = [...painFaults("the server", newLines(set.server.inst, before[0]), want(0)), ...probeFaults("the server", newProbes(set.server.inst, before[0]), probeWant(0, 0))];
  set.clients.forEach((m, i) => {
    faults.push(...painFaults(`the ${m.role}'s client`, newLines(m.inst, before[i + 1]), config.want));
    faults.push(...probeFaults(`the ${m.role}'s client`, newProbes(m.inst, before[i + 1]), config.probes(m.role)));
  });
  if (config.snapshot) faults.push(...glowFaults(await cap.exec(sc, "fua_snap_cosmetics zxcsglow", { quietMs: 400 })));
  return result(label, faults, config.passed);
}

// [Doruk-Aksoy] Each client runs every monster's script, a mirror working out a computed name or an argument that calls a script as a legacy client's copy did.
const RAN = `each client ran every monster's script ${PAINS} times, the server none`;
// [Doruk-Aksoy] Each client runs every probe once, and every client runs a player's weapon Select, as legacy clients do.
const probes = (n, copies = n) => () => probeWant(n, 1, copies);
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS, clientCvars: ARMED, want: want(PAINS), probes: probes(1), passed: RAN },
  ...onSnapshots([
    { name: "snap2", players: 1, observers: 1, snapshot: true, clientCvars: ARMED, want: want(PAINS), probes: probes(1), passed: `${RAN}; the glow classes classified` },
    { name: "snap3", players: 1, observers: 1, snapshot: true, serverCvars: { fua_snap_nolegacy: 3 }, clientCvars: ARMED, want: want(PAINS), probes: probes(1), passed: `${RAN}; the glow classes classified` },
    // [Doruk-Aksoy] Every mirror in a tier that does not animate, as a far one is.
    { name: "snap3still", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 }, clientCvars: { ...ARMED, fua_csnap_localanim: 0 }, want: want(0), probes: probes(0, 1), passed: "a mirror that does not animate ran no script; a cosmetic copy, which ticks, ran its own" },
  ]),
];
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, ...ARMED, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netclientsideacs", wad: buildClientsideAcsPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
