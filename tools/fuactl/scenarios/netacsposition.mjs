// [Doruk-Aksoy] fua_SetActorOrigin and fua_SetActorSize in a netgame: the server's script 1 forces a barrel onto another and resizes a third, and the
// player's own script 3 puts its pawn somewhere; exit 0 when the server answers as single player does and every client, an observer and a late joiner hold
// the barrels where and as big as the server does, and the player's client holds its pawn where the server put it.
//
// usage:  node scenarios/netacsposition.mjs
import { ACSF, PCD, SCRIPT, SCRIPTF, callFunc } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { buildPositionWad, judgeChecks, AT } from "./acsposition.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Where script 3 puts the activator's pawn, clear of every barrel.
export const PAWN_TO = [700, 420];
const fixed = (v) => Math.round(v * 65536);
export const PAWN_SCRIPT = [...callFunc(ACSF.fua_SetActorOrigin, [callFunc(ACSF.fua_GetActorHandle, [0]), fixed(PAWN_TO[0]), fixed(PAWN_TO[1]), 0]), PCD.DROP, PCD.TERMINATE];
// [Doruk-Aksoy] Where players 2 to 4 start, clear of the barrels.
export const STARTS = [[64, 64], [64, 448], [160, 448]];

export function buildNetPositionWad() {
  return buildPositionWad({ withScripts: (s) => [...s, { code: PAWN_SCRIPT, type: SCRIPT.CLOSED, number: 3, flags: SCRIPTF.NET }], withMap: (m) => addPlayerStarts(m, STARTS) });
}

// [Doruk-Aksoy] What is wrong with one machine's barrels: some row on the blocker's spot besides the blocker, and one 4 by 12 on the resized one's,
// whether its legacy copy or its mirror holds it.
export function judgeBarrels(rows) {
  const at = ([x, y]) => (rows || []).filter((r) => Math.abs(r.x - x) < 0.01 && Math.abs(r.y - y) < 0.01 && r.c === "ExplosiveBarrel");
  const faults = [];
  if (new Set(at(AT.blocker).map((r) => r.netid)).size < 2) faults.push("the forced barrel isn't on the blocker's spot");
  if (!at(AT.sized).some((r) => r.rad === 4 && r.hgt === 12)) faults.push(`the resized barrel is ${at(AT.sized).map((r) => `${r.rad} by ${r.hgt}`).join(", ") || "missing"}, not 4 by 12`);
  return faults;
}

// [Doruk-Aksoy] Whether a pawn's place is where script 3 put it.
export const pawnThere = (p) => !!p && Math.abs(p.x - PAWN_TO[0]) < 0.01 && Math.abs(p.y - PAWN_TO[1]) < 0.01;

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const rows = async (m) => (await m.c.rpc("world.actors", { mirrors: 1 }).catch(() => null))?.actors;
  await waitTics(sc, 35);
  const faults = judgeChecks(await exec(sc, "puke 1", { quietMs: 300 })).map((f) => `the server: ${f}`);
  await exec(set.clients[0].c, "puke 3", { quietMs: 100 });
  await waitTics(sc, 20);
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  // [Doruk-Aksoy] addClient lists the joiner among the set's clients, so it is judged once.
  for (const m of [set.server, ...new Set([...set.clients, joiner])]) faults.push(...judgeBarrels(await rows(m)).map((f) => `${who(m)}: ${f}`));
  const serverPawn = ((await rows(set.server)) || []).find((r) => r.player === 0);
  if (!pawnThere(serverPawn)) faults.push(`the server: the player's pawn is at ${serverPawn ? `${serverPawn.x},${serverPawn.y}` : "nowhere"}, not ${PAWN_TO}`);
  const own = await set.clients[0].c.rpc("player.camera").catch(() => null);
  if (!pawnThere(own)) faults.push(`the player's client: its own pawn is at ${own ? `${own.x},${own.y}` : "nowhere"}, not ${PAWN_TO}`);
  return result(label, faults, "the server answers as single player does, every client and a late joiner hold the forced and resized barrels, and the player's client its pawn where the server put it");
}

// [Kaori-Chani] And the legacy commands alone, since under the snapshot netcode a client's mirror takes the resized barrel's size from the record's SIZE group, not from SetThingSize.
export const CONFIGS = [...NET_CONFIGS, { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "netacsposition", wad: buildNetPositionWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
