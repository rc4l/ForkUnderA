// [Doruk-Aksoy] The ClientSetup state label: exit 0 when every actor whose class has one runs its CLIENTSIDE script once at its first tick offline, and once on each client's copy
// [Doruk-Aksoy] and never on the server at snapshot level 3, whether the copy came at spawn, far off, after a SetActorState past its spawn, from the map before the client joined,
// [Doruk-Aksoy] as a cosmetic copy or through its parent's label, with the copy's tid already its own; a reconnect and dropped, remade mirrors run it again on that client alone, a class that ends
// [Doruk-Aksoy] the label with Stop runs nothing, a mirror that does not animate still runs it, the server's classifier keeps the cosmetic class cosmetic, a child overriding the label
// [Doruk-Aksoy] that shares its parent's ClientSetup frame leaves the parent's running, and a script it starts reads the server's user variable and arg a little later.
//
// usage:  node scenarios/netclientsetup.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { addPlayerStarts, onSnapshots, result } from "../src/netacs.mjs";
import { readEngineLog, joinGame } from "../src/netplay.mjs";
import { scaled } from "../src/timeouts.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] PCD_ACTIVATORTID, which acs.mjs does not name.
const ACTIVATORTID = 248;
export const WAIT_TICS = 70, DROP_TRIES = 5;
const SETUP = 'TNT1 A 0 A_ClientsideACSExecute("ZxSetupLog")';

// [Doruk-Aksoy] Each actor by its tid: placed on the map, or spawned by script 1 at (x, y); `runs` is whether its ClientSetup logs, `moved` takes it past its spawn the tic it spawns.
export const ACTORS = [
  { cls: "ZxSetupPlaced", tid: 10, x: 256, y: 640, placed: true, runs: true },
  { cls: "ZxSetupNear", tid: 11, x: 512, y: 640, runs: true },
  { cls: "ZxSetupFar", tid: 12, x: 2944, y: 512, runs: true },
  { cls: "ZxSetupMoved", tid: 13, x: 640, y: 640, runs: true, moved: true },
  { cls: "ZxSetupChild", tid: 14, x: 768, y: 640, runs: true },
  { cls: "ZxSetupOff", tid: 15, x: 896, y: 640, runs: false },
  { cls: "ZxSetupGlow", tid: 16, x: 384, y: 640, runs: true, cosmetic: true },
  { cls: "ZxSetupShared", tid: 17, x: 1024, y: 640, runs: true, shared: true },
  { cls: "ZxSetupProps", tid: 18, x: 1152, y: 640, runs: false, props: true },
];
// [Doruk-Aksoy] What the server gives the props actor after spawning it, which its ClientSetup reads at once and again PROPS_LATER tics on.
export const PROPS = { tid: 18, userV: 7, arg0: 5 }, PROPS_LATER = 35;
export const PLACED_ED = 20520;
export const STRINGS = ["zxsetup ", "Moved", ...ACTORS.map((a) => a.cls), "ZxPropsLog", "zxprops first ", "zxprops later ", " ", "user_v", "args"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

const monster = (cls, states) => `actor ${cls}
{
  Monster
  Health 100000
  Radius 20
  Height 56
  States
  {
${states.map((l) => (l.endsWith(":") ? `  ${l}` : `    ${l}`)).join("\n")}
  }
}
`;
const SPAWN = ["Spawn:", "POSS A -1", "Stop"];
// [Doruk-Aksoy] The moved one's Moved state goes into its ClientSetup frame after 4 tics, which its own walk and the server's pass without running.
export const DECORATE = [
  monster("ZxSetupPlaced", [...SPAWN, "ClientSetup:", SETUP, "Stop"]),
  monster("ZxSetupNear", [...SPAWN, "ClientSetup:", SETUP, "Stop"]),
  monster("ZxSetupFar", ["Spawn:", "POSS AB 10", "Loop", "ClientSetup:", SETUP, "Stop"]),
  monster("ZxSetupMoved", [...SPAWN, "Moved:", "POSS B 4", "Goto ClientSetup", "ClientSetup:", SETUP, "Goto Idle", "Idle:", "POSS C -1", "Stop"]),
  "actor ZxSetupChild : ZxSetupNear {}\n",
  "actor ZxSetupOff : ZxSetupNear\n{\n  States\n  {\n  ClientSetup:\n    Stop\n  }\n}\n",
  // [Doruk-Aksoy] A parent whose Glow starts on its ClientSetup frame, so Glow runs it too, and a child that overrides Glow alone, which must leave the parent's frame running.
  monster("ZxSetupShared", ["Spawn:", "POSS A 2", "Goto Glow", "ClientSetup:", "Glow:", SETUP, "POSS A -1", "Stop"]),
  "actor ZxSetupSharedChild : ZxSetupShared\n{\n  States\n  {\n  Glow:\n    POSS B -1\n    Stop\n  }\n}\n",
  "actor ZxSetupProps : ZxSetupNear\n{\n  var int user_v;\n  States\n  {\n  ClientSetup:\n    TNT1 A 0 A_ClientsideACSExecute(\"ZxPropsLog\", user_v, args[0])\n    Stop\n  }\n}\n",
  `actor ZxSetupGlow
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  ClientSetup:
    ${SETUP}
    Stop
  }
}
`,
].join("\n");

// [Doruk-Aksoy] ZxSetupLog logs its activator's tid, ZxPropsLog the user variable and arg it was given and both again later; script 1 spawns every unplaced actor, moves the moved one and sets the props actor's.
export function behavior() {
  const log = [PCD.BEGINPRINT, PCD.PUSHNUMBER, S["zxsetup "], PCD.PRINTSTRING, ACTIVATORTID, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
  const spawn = (a) => [...callFunc(ACSF.SpawnForced, [S[a.cls], a.x << 16, a.y << 16, 0, a.tid, 0]), PCD.DROP];
  const move = (a) => [PCD.PUSHNUMBER, a.tid, PCD.PUSHNUMBER, S.Moved, PCD.TAGSTRING, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP];
  const str = (k) => [PCD.PUSHNUMBER, S[k], PCD.TAGSTRING];
  // [Doruk-Aksoy] SetUserVariable (ACSF 24) and Thing_SetSpecial (special 127, PCD_LSPEC5), which set args[0].
  const props = [...callFunc(24, [PROPS.tid, str("user_v"), PROPS.userV]), PCD.DROP,
    PCD.PUSHNUMBER, PROPS.tid, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, PROPS.arg0, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, 8, 127];
  const spawnAll = [...ACTORS.filter((a) => !a.placed).flatMap((a) => [...spawn(a), ...(a.moved ? move(a) : [])]), ...props, PCD.TERMINATE];
  const line = (head, a, b) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[head], PCD.PRINTSTRING, ...a, PCD.PRINTNUMBER, PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...b, PCD.PRINTNUMBER, PCD.ENDLOG];
  const propsLog = [...line("zxprops first ", [PCD.PUSHSCRIPTVAR, 0], [PCD.PUSHSCRIPTVAR, 1]), PCD.DELAYDIRECT, PROPS_LATER,
    ...line("zxprops later ", callFunc(ACSF.GetUserVariable, [0, str("user_v")]), callFunc(24030, [callFunc(24020, [0]), str("args"), 0])), PCD.TERMINATE];
  return acsScripts([
    { code: spawnAll, type: SCRIPT.CLOSED, number: 1 },
    { name: "ZxSetupLog", code: log, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE },
    { name: "ZxPropsLog", code: propsLog, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 2 },
  ], STRINGS);
}

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 3072, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  for (const a of ACTORS.filter((x) => x.placed)) m.thing({ x: a.x, y: a.y, angle: 270, type: PLACED_ED, id: a.tid });
  return m;
}

export const buildClientSetupPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: behavior() })) },
  { name: "decorate.txt", data: DECORATE },
  { name: "mapinfo.txt", data: `DoomEdNums\n{\n  ${PLACED_ED} = ZxSetupPlaced\n}\n` },
]);

// [Doruk-Aksoy] The tid of each ZxSetupLog line a log holds.
export const setupLines = (text) => [...String(text).matchAll(/zxsetup (-?\d+)/g)].map((m) => Number(m[1]));

// [Doruk-Aksoy] The runs a machine should make by tid: `n` of each actor whose label logs, `cosmetic` of the cosmetic one, `shared` of the one whose Glow shares the frame (left unjudged when undefined), none of the rest.
export const setupWant = (n, cosmetic = n, shared = undefined) =>
  Object.fromEntries(ACTORS.map((a) => [a.tid, !a.runs ? 0 : a.cosmetic ? cosmetic : a.shared ? shared : n]));

// [Doruk-Aksoy] What is wrong with the tids one machine logged against the runs it should have made of each actor's label.
export function setupFaults(who, tids, want) {
  const faults = [];
  for (const a of ACTORS) {
    if (want[a.tid] === undefined) continue;
    const ran = tids.filter((t) => t === a.tid).length;
    if (ran !== want[a.tid]) faults.push(`${who} ran ${a.cls}'s ClientSetup ${ran} times, not ${want[a.tid]}`);
  }
  const strays = tids.filter((t) => !ACTORS.some((a) => a.tid === t));
  if (strays.length) faults.push(`${who} ran it ${strays.length} times with no actor's tid (${strays.join(", ")})`);
  return faults;
}

// [Doruk-Aksoy] The classifier's row for the cosmetic class, from the server's fua_snap_cosmetics: inert, its ClientSetup's script no reason to network it (script 1 names it, so the server keeps a copy for ACS).
export function glowFaults(text) {
  const cls = ACTORS.find((a) => a.cosmetic).cls;
  const row = (String(text).split("\n").find((l) => l.trim().startsWith(`${cls}:`)) || "").trim();
  return /\binert\b/.test(row) ? [] : [`the classifier made ${cls} "${row || "nothing"}", not inert`];
}

// [Doruk-Aksoy] Each ZxPropsLog line a log holds, as [first or later, user variable, arg].
export const propsLines = (text) => [...String(text).matchAll(/zxprops (first|later) (-?\d+) (-?\d+)/g)].map((m) => [m[1], Number(m[2]), Number(m[3])]);

// [Doruk-Aksoy] What is wrong with one machine's props lines: each run read the server's values later, and at once too where `atOnce` (single player, which sets them before the first tick).
export function propsFaults(who, lines, { atOnce = false, none = false } = {}) {
  const firsts = lines.filter((l) => l[0] === "first"), laters = lines.filter((l) => l[0] === "later");
  if (none) return lines.length ? [`${who} ran ZxSetupProps's ClientSetup ${firsts.length} times, not 0`] : [];
  const faults = [];
  if (firsts.length === 0 || laters.length !== firsts.length) faults.push(`${who} logged ${firsts.length} first and ${laters.length} later props reads`);
  const off = (l) => l[1] !== PROPS.userV || l[2] !== PROPS.arg0;
  for (const l of laters.filter(off)) faults.push(`${who} read user_v ${l[1]} and args[0] ${l[2]} later, not ${PROPS.userV} and ${PROPS.arg0}`);
  if (atOnce) for (const l of firsts.filter(off)) faults.push(`${who} read user_v ${l[1]} and args[0] ${l[2]} at the first run, not ${PROPS.userV} and ${PROPS.arg0}`);
  return faults;
}

const newTids = (inst, before) => setupLines(readEngineLog(inst).slice(before));

// [Doruk-Aksoy] The first count reads each log from its start, as the placed actor ran its ClientSetup as the map or the client's join began.
export async function judgeLaunch(c, inst, label) {
  const before = 0;
  await cap.waitTics(c, 5);
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, WAIT_TICS);
  const faults = [...setupFaults("the game", newTids(inst, before), setupWant(1, 1, 2)), ...propsFaults("the game", propsLines(readEngineLog(inst)), { atOnce: true })];
  return result(label, faults, "every labelled actor ran its ClientSetup once, the one that stops it none, the one whose Glow shares it once more from Glow; the props read at once and later");
}

// [Doruk-Aksoy] The player reconnects as a player does and asks to play again; false when it never came back.
async function reconnect(sc, player) {
  await cap.exec(player.c, "reconnect", cap.SLOW_COMMAND);
  const deadline = Date.now() + scaled(60000);
  for (;;) {
    const t = (await player.c.rpc("sim.tic").catch(() => ({}))) || {};
    if (t.inlevel && (await player.c.rpc("net.state", {}).catch(() => ({})))?.connection === "active") break;
    if (Date.now() > deadline) return false;
    await cap.sleep(200);
  }
  await joinGame(player, sc);
  return true;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const members = [set.server, ...set.clients];
  const before = members.map(() => 0);
  await cap.waitTics(sc, 10);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, WAIT_TICS);
  for (const m of set.clients) await cap.waitTics(m.c, 20);
  const faults = setupFaults("the server", newTids(set.server.inst, before[0]), setupWant(0, 0, 0));
  set.clients.forEach((m, i) => faults.push(...setupFaults(`the ${m.role}'s client`, newTids(m.inst, before[i + 1]), setupWant(1))));
  faults.push(...glowFaults(await cap.exec(sc, "fua_snap_cosmetics zxsetupglow", { quietMs: 400 })));
  // [Doruk-Aksoy] After the player's reconnect its new copies run it again, but the cosmetic one, whose copy came once; the others run nothing more.
  const player = set.clients.find((m) => m.role === "player") || set.clients[0];
  const after = members.map((m) => readEngineLog(m.inst).length);
  if (!(await reconnect(sc, player))) return result(label, [...faults, "the player never came back from reconnect"], "");
  await cap.waitTics(sc, WAIT_TICS);
  for (const m of set.clients) await cap.waitTics(m.c, 20);
  faults.push(...setupFaults("the server after the reconnect", newTids(set.server.inst, after[0]), setupWant(0, 0, 0)));
  set.clients.forEach((m, i) => faults.push(...setupFaults(`the ${m.role}'s client after the reconnect`, newTids(m.inst, after[i + 1]),
    m === player ? setupWant(1, 0) : setupWant(0))));
  // [Doruk-Aksoy] The observer drops every mirror (fua_csnap_ghosts 0), the next snapshot remakes them, and each remade copy runs it once more; nobody else runs it.
  const observer = set.clients.find((m) => m !== player);
  // [Doruk-Aksoy] Where the props check stops: fua_csnap_ghosts 0 drops mirrors behind the server's back, so it never sends their props again.
  let propsUpTo = members.map(() => Infinity);
  if (observer) {
    const dropped = members.map((m) => readEngineLog(m.inst).length);
    propsUpTo = dropped;
    const at = members.indexOf(observer);
    // [Doruk-Aksoy] Packets held a few tics (fua_net_fakeloss 100) so no snapshot turns the cvar back on before the client's mirror pass clears them; retried should one slip through.
    for (let tries = 0; tries < DROP_TRIES && newTids(observer.inst, dropped[at]).length === 0; tries++) {
      await cap.exec(observer.c, "fua_net_fakeloss 100; fua_csnap_ghosts 0", { quietMs: 100 });
      await cap.waitTics(observer.c, 5);
      await cap.exec(observer.c, "fua_net_fakeloss 0", { quietMs: 100 });
      await cap.waitTics(sc, WAIT_TICS);
      for (const m of set.clients) await cap.waitTics(m.c, 20);
    }
    if (!/is "?(1|true)"?/i.test(await cap.exec(observer.c, "fua_csnap_ghosts", { quietMs: 300 }))) faults.push("the observer's mirrors never came back after fua_csnap_ghosts 0");
    members.forEach((m, i) => faults.push(...setupFaults(`${m === set.server ? "the server" : `the ${m.role}'s client`} after the observer's mirrors were remade`,
      newTids(m.inst, dropped[i]), m === observer ? setupWant(1, 0) : setupWant(0, 0, m === set.server ? 0 : undefined))));
  }
  // [Doruk-Aksoy] Every client copy's run before the drop read the server's user variable and arg later; what it read at once is reported, as props come after the first record.
  faults.push(...propsFaults("the server", propsLines(readEngineLog(set.server.inst)), { none: true }));
  const firsts = [];
  for (const m of set.clients) {
    const lines = propsLines(readEngineLog(m.inst).slice(0, propsUpTo[members.indexOf(m)]));
    faults.push(...propsFaults(`the ${m.role}'s client`, lines));
    firsts.push(...lines.filter((l) => l[0] === "first").map((l) => `${l[1]}/${l[2]}`));
  }
  return result(label, faults, `each client ran every labelled actor's ClientSetup once with its tid, the server none; a rejoined client and remade mirrors once more for each copy made again; the glow class inert; props read later ${PROPS.userV}/${PROPS.arg0}, at once ${[...new Set(firsts)].join(", ")}`);
}

export const CONFIGS = onSnapshots([
  { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } },
  // [Doruk-Aksoy] Every mirror in a tier that does not animate, as a far one is, which runs no entry script but still its ClientSetup.
  { name: "snap3still", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 }, clientCvars: { fua_csnap_localanim: 0 } },
]);
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netclientsetup", wad: buildClientSetupPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
