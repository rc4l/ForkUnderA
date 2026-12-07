// [Doruk-Aksoy] Q-Zandronum's standalone ACS functions in a netgame (features/acs-qzandronum): the first player's client runs NET scripts on the server. Exit 0
// when the server's script rewinds the world, fires a LineAttack inside the rewind without ending the game (Q-Zandronum's "UNLAGGED_Reconcile called while
// reconciledGame is true"), puts it back, and finds the second player elsewhere while it strafes at 200 ms; when a rewind a script left held across a Delay
// was put back at the end of its run, so it can rewind again; when GetNetworkState says server on the server and client on each client; and when every
// client holds the angle VelIntercept turned a turret to. Fails with the reconciliation blocker or ScriptRun taken out, and without the angle's send.
//
// usage:  node scenarios/netacsqzandronum.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots, result, who, withNetCopies, START, COPY } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import { FN, logged } from "./acsqzandronum.mjs";

const ONE = 65536, AAPTR_PLAYER2 = 0x80, SET_ACTIVATOR = 12, TURRET_TID = 50;
export const STRINGS = ["qzn", " ", "qzh", "qzv", "qzs"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const DECORATE = "actor ZxQzTurret 30905\n{\n\t+SOLID\n\tradius 16\n\theight 32\n\tstates\n\t{\n\tSpawn:\n\t\tBAR1 A -1\n\t\tstop\n\t}\n}";

const fn = (name, ...args) => callFunc(FN[name], args);
const drop = (words) => [...words, PCD.DROP];
const keep = (v, words) => [...words, PCD.ASSIGNSCRIPTVAR, v];
const vars = (n) => Array.from({ length: n }, (_, i) => [PCD.PUSHSCRIPTVAR, i]);
const log = (tag, values, before = []) => [...before, PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
  ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];

// [Doruk-Aksoy] 1: the tics rewound, the second player's y rewound, a LineAttack of its pawn inside the rewind, its y once put back, and the network state.
// 2: a rewind held across a Delay, then another. 3: the turret turned to meet the second player. 4: the network state, run on each client as a CLIENTSIDE copy.
export const SCRIPTS = [
  { number: 1, code: log("qzn", vars(4), [...keep(0, fn("UnlaggedReconcile", 0)), ...drop(callFunc(SET_ACTIVATOR, [0, AAPTR_PLAYER2])),
    PCD.PUSHNUMBER, 0, PCD.GETACTORY, PCD.ASSIGNSCRIPTVAR, 1, ...drop(callFunc(ACSF.LineAttack, [0, 0, 0, 0])), ...drop(fn("UnlaggedRestore", 0)),
    PCD.PUSHNUMBER, 0, PCD.GETACTORY, PCD.ASSIGNSCRIPTVAR, 2, ...keep(3, fn("GetNetworkState"))]) },
  { number: 2, code: log("qzh", vars(2), [...keep(0, fn("UnlaggedReconcile", 0)), PCD.DELAYDIRECT, 1, ...keep(1, fn("UnlaggedReconcile", 0)), ...drop(fn("UnlaggedRestore", 0))]) },
  { number: 3, code: log("qzv", [[PCD.PUSHNUMBER, TURRET_TID, PCD.GETACTORANGLE]], drop(fn("VelIntercept", TURRET_TID, AAPTR_PLAYER2, 20 * ONE, 1))) },
  { number: 4, code: log("qzs", [fn("GetNetworkState")]) },
].map((s) => ({ ...s, type: SCRIPT.CLOSED, flags: SCRIPTF.NET }));

// [Doruk-Aksoy] A long room: the shooter's start facing east at the second player's, which faces back, and the turret south of the shooter facing north.
export function buildNetQzPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 192, y: 512, angle: 0, type: 1 });
  m.thing({ x: 576, y: 512, angle: 180, type: 2 });
  m.thing({ x: 192, y: 256, angle: 90, type: 30905, id: TURRET_TID });
  const behavior = acsScripts(withNetCopies(SCRIPTS, [4]), STRINGS, { enhanced: true });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] What is wrong with the server's logs of scripts 1 and 2, `strafing` when the second player moved through them.
export function judgeServer(n, h, strafing) {
  const faults = [];
  if (!n) return ["script 1 logged nothing, so its LineAttack inside the rewind ended the game"];
  const [rewound, thenY, nowY, state] = n;
  if (state !== 3) faults.push(`GetNetworkState gave ${state}, not NETSTATE_SERVER 3`);
  if (rewound < 0) faults.push(`UnlaggedReconcile gave ${rewound}`);
  if (strafing && rewound === 0) faults.push("UnlaggedReconcile rewound nothing at 200 ms");
  if (strafing && thenY === nowY) faults.push("the strafing player stood where it stands now inside the rewind");
  if (!h) faults.push("script 2 logged nothing");
  else if ((strafing || h[0] > 0) && !(h[0] > 0 && h[1] > 0)) faults.push(`a rewind held across a Delay gave ${h[0]} then ${h[1]}, as the first was never put back`);
  return faults;
}

// [Doruk-Aksoy] The turret's angle on a machine, in degrees, or null.
const turretAngle = async (m) => ((await m.c.rpc("world.actors", { limit: 100000 }).catch(() => null))?.actors || []).find((r) => r.c === "ZxQzTurret")?.angle ?? null;

// [Doruk-Aksoy] Runs a NET script from the shooter's client and returns what the server logged, waiting on until it comes.
async function puke(set, shooter, command, tag, deps) {
  const { exec, listen, waitTics } = deps;
  const heard = listen(set.server.c);
  await exec(shooter.c, command, { quietMs: 60 });
  for (let t = 0; t < 70 && !logged(heard.text(), tag); t += 5) await waitTics(set.server.c, 5);
  heard.off();
  return logged(heard.text(), tag);
}

export async function judgeNetplay(set, label, { config } = {}, deps = {}) {
  const d = { exec: cap.exec, listen: cap.listen, waitTics: cap.waitTics, sleep: cap.sleep, ...deps };
  const [shooter, target] = set.clients;
  const strafing = !!config?.strafe;
  await d.waitTics(set.server.c, 35);
  if (strafing) { await d.exec(target.c, "+moveright", { quietMs: 40 }); await d.sleep(600); }
  const n = await puke(set, shooter, "puke 1", "qzn", d);
  if (strafing) await d.exec(target.c, "-moveright", { quietMs: 40 });
  const h = await puke(set, shooter, "puke 2", "qzh", d);
  const faults = judgeServer(n, h, strafing).map((f) => `the server: ${f}`);
  const heard = set.clients.map((m) => [m, d.listen(m.c)]);
  await d.exec(shooter.c, `puke ${START} ${4 + COPY}`, { quietMs: 60 });
  await d.waitTics(set.server.c, 35);
  for (const [m, l] of heard) {
    const s = logged(l.text(), "qzs");
    l.off();
    if (!s || s[0] !== 2) faults.push(`${who(m)}: GetNetworkState gave ${s}, not NETSTATE_CLIENT 2`);
  }
  await puke(set, shooter, "puke 3", "qzv", d);
  await d.waitTics(set.server.c, 35);
  const want = await turretAngle(set.server);
  if (want === null || Math.abs(want - 90) < 0.01) faults.push(`the server: VelIntercept left the turret at ${want}, not turned`);
  for (const m of set.clients) {
    const got = await turretAngle(m);
    if (got === null || want === null || Math.abs(got - want) > 0.5) faults.push(`${who(m)}: the turret faces ${got}, not the server's ${want}`);
  }
  return result(label, faults, `a script's rewind took ${n?.[0]} tics, held a LineAttack, was put back${strafing ? " with the strafing player elsewhere inside it" : ""} and at its run's end across a Delay; GetNetworkState 3 on the server, 2 on each client; the turret faces ${want?.toFixed(2)} everywhere`);
}

// [Doruk-Aksoy] Two players on snapshots: still on a LAN, the second strafing at 200 ms of ping.
export const CONFIGS = onSnapshots([{ name: "lan", players: 2, observers: 0 }, { name: "ping200", players: 2, observers: 0, lag: "200", strafe: true }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netacsqzandronum", wad: buildNetQzPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
