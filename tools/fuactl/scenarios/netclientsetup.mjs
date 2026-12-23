// [Doruk-Aksoy] The ClientSetup state label: exit 0 when every actor whose class has one runs its CLIENTSIDE script once at its first tick offline, and once on each client's copy
// [Doruk-Aksoy] and never on the server at snapshot level 3, whether the copy came at spawn, far off, after a SetActorState past its spawn, from the map before the client joined,
// [Doruk-Aksoy] as a cosmetic copy or through its parent's label, with the copy's tid already its own; a reconnect and dropped, remade mirrors run it again on that client alone, a class that ends
// [Doruk-Aksoy] the label with Stop runs nothing, a mirror that does not animate still runs it, and the server's classifier keeps the cosmetic class cosmetic.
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
];
export const PLACED_ED = 20520;
export const STRINGS = ["zxsetup ", "Moved", ...ACTORS.map((a) => a.cls)];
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

// [Doruk-Aksoy] ZxSetupLog logs its activator's tid; script 1 spawns every unplaced actor and moves the moved one past its spawn in the same tic.
export function behavior() {
  const log = [PCD.BEGINPRINT, PCD.PUSHNUMBER, S["zxsetup "], PCD.PRINTSTRING, ACTIVATORTID, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
  const spawn = (a) => [...callFunc(ACSF.SpawnForced, [S[a.cls], a.x << 16, a.y << 16, 0, a.tid, 0]), PCD.DROP];
  const move = (a) => [PCD.PUSHNUMBER, a.tid, PCD.PUSHNUMBER, S.Moved, PCD.TAGSTRING, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP];
  const spawnAll = [...ACTORS.filter((a) => !a.placed).flatMap((a) => [...spawn(a), ...(a.moved ? move(a) : [])]), PCD.TERMINATE];
  return acsScripts([
    { code: spawnAll, type: SCRIPT.CLOSED, number: 1 },
    { name: "ZxSetupLog", code: log, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE },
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

// [Doruk-Aksoy] The runs a machine should make by tid: `n` of each actor whose label logs, `cosmetic` of the cosmetic one, none of the rest.
export const setupWant = (n, cosmetic = n) => Object.fromEntries(ACTORS.map((a) => [a.tid, a.runs ? (a.cosmetic ? cosmetic : n) : 0]));

// [Doruk-Aksoy] What is wrong with the tids one machine logged against the runs it should have made of each actor's label.
export function setupFaults(who, tids, want) {
  const faults = [];
  for (const a of ACTORS) {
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

const newTids = (inst, before) => setupLines(readEngineLog(inst).slice(before));

// [Doruk-Aksoy] The first count reads each log from its start, as the placed actor ran its ClientSetup as the map or the client's join began.
export async function judgeLaunch(c, inst, label) {
  const before = 0;
  await cap.waitTics(c, 5);
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, WAIT_TICS);
  return result(label, setupFaults("the game", newTids(inst, before), setupWant(1)), "every labelled actor ran its ClientSetup once, the one that stops it none");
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
  const faults = setupFaults("the server", newTids(set.server.inst, before[0]), setupWant(0));
  set.clients.forEach((m, i) => faults.push(...setupFaults(`the ${m.role}'s client`, newTids(m.inst, before[i + 1]), setupWant(1))));
  faults.push(...glowFaults(await cap.exec(sc, "fua_snap_cosmetics zxsetupglow", { quietMs: 400 })));
  // [Doruk-Aksoy] After the player's reconnect its new copies run it again, but the cosmetic one, whose copy came once; the others run nothing more.
  const player = set.clients.find((m) => m.role === "player") || set.clients[0];
  const after = members.map((m) => readEngineLog(m.inst).length);
  if (!(await reconnect(sc, player))) return result(label, [...faults, "the player never came back from reconnect"], "");
  await cap.waitTics(sc, WAIT_TICS);
  for (const m of set.clients) await cap.waitTics(m.c, 20);
  faults.push(...setupFaults("the server after the reconnect", newTids(set.server.inst, after[0]), setupWant(0)));
  set.clients.forEach((m, i) => faults.push(...setupFaults(`the ${m.role}'s client after the reconnect`, newTids(m.inst, after[i + 1]),
    m === player ? setupWant(1, 0) : setupWant(0))));
  // [Doruk-Aksoy] The observer drops every mirror (fua_csnap_ghosts 0), the next snapshot remakes them, and each remade copy runs it once more; nobody else runs it.
  const observer = set.clients.find((m) => m !== player);
  if (observer) {
    const dropped = members.map((m) => readEngineLog(m.inst).length);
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
      newTids(m.inst, dropped[i]), m === observer ? setupWant(1, 0) : setupWant(0))));
  }
  return result(label, faults, "each client ran every labelled actor's ClientSetup once with its tid, the server none; a rejoined client and remade mirrors once more for each copy made again; the glow class inert");
}

export const CONFIGS = onSnapshots([
  { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } },
  // [Doruk-Aksoy] Every mirror in a tier that does not animate, as a far one is, which runs no entry script but still its ClientSetup.
  { name: "snap3still", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 }, clientCvars: { fua_csnap_localanim: 0 } },
]);
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netclientsetup", wad: buildClientSetupPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
