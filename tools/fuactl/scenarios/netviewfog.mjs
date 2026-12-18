// [Doruk-Aksoy] The view fog online, on the snapshot netcode, read on each client with fua_viewfog: exit 0 when a server script's fog reaches every client, an activator-only one only the client that puked it, a CLIENTSIDE puke only its own client, a fade is one command per client with nothing sent while it runs, the same fog set again sends nothing, and a late joiner gets everyone's fog but not another player's.
//
// usage:  node scenarios/netviewfog.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, pk3, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient } from "../src/netplay.mjs";
import { onSnapshots } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

const FIX = 65536;
const SET_VIEW_FOG = 24150, CLEAR_VIEW_FOG = 24153;
// [Doruk-Aksoy] SVC2_FUASETVIEWFOG's extended id (tools/data/protocol-snapshot.txt).
export const SVC2_FUASETVIEWFOG = 119;

const set = (rgb, start, end, fade = 0, own = false) => [...callFunc(SET_VIEW_FOG, [rgb, start * FIX, end * FIX, fade, own ? 1 : 0]), PCD.DROP];

// [Doruk-Aksoy] The scripts, by number: who runs each is in its comment.
export const SCRIPTS = [
  // [Doruk-Aksoy] Puked on the server: everyone's fog.
  { number: 1, code: set(0x102030, 128, 256) },
  // [Doruk-Aksoy] Puked by a client (NET): that player's own fog.
  { number: 2, flags: SCRIPTF.NET, code: set(0x405060, 64, 128, 0, true) },
  // [Doruk-Aksoy] Puked by a client (CLIENTSIDE): everyone's, on that client alone.
  { number: 3, flags: SCRIPTF.NET | SCRIPTF.CLIENTSIDE, code: set(0x708090, 96, 192) },
  // [Doruk-Aksoy] Puked on the server: everyone's fog fading over two seconds.
  { number: 4, code: set(0xa0b0c0, 32, 64, 70) },
  // [Doruk-Aksoy] Puked on the server: the same fog again, five tics running, which changes nothing.
  { number: 5, code: [...Array(5).fill([...set(0xa0b0c0, 32, 64, 70), PCD.DELAYDIRECT, 1]).flat()] },
  // [Doruk-Aksoy] Puked on the server: everyone's fog thinned out over three seconds (FUA_FOG_FADE_THIN), long enough to read every client during it.
  { number: 6, code: [...callFunc(CLEAR_VIEW_FOG, [105, 0, 1]), PCD.DROP] },
];

export function buildNetViewFogPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 768, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [i, y] of [[1, 96], [2, 192], [3, 288], [4, 384]]) m.thing({ x: 96, y, angle: 0, type: i });
  const behavior = acsScripts(SCRIPTS.map((s) => ({ open: false, ...s, code: [...s.code, PCD.TERMINATE] })));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }]);
}

// [Doruk-Aksoy] What fua_viewfog printed: each slot's state, colour and asked start and end, and which one is drawn.
export function parseFogStates(text) {
  const out = { everyone: null, own: null, drawing: null };
  for (const line of String(text).split(/\r?\n/)) {
    const d = /fua_viewfog: drawing (\S+)/.exec(line);
    if (d) { out.drawing = d[1]; continue; }
    const m = /^(everyone's|own): (on|off|clearing)(?: 0x([0-9a-f]{6}) (\S+) to (\S+),)?/.exec(line.trim());
    if (!m) continue;
    out[m[1] === "own" ? "own" : "everyone"] = { state: m[2], rgb: m[3] ? parseInt(m[3], 16) : null, start: m[4] ? Number(m[4]) : null, end: m[5] ? Number(m[5]) : null };
  }
  return out;
}

// [Doruk-Aksoy] How a client's fog differs from what is wanted ({ everyone, own } each { state, rgb, start, end }), as faults naming `who`.
export function fogFaults(states, want, who) {
  const faults = [];
  for (const [slot, w] of Object.entries(want)) {
    const s = states[slot];
    if (!s) { faults.push(`${who} prints no ${slot} fog`); continue; }
    for (const [key, value] of Object.entries(w)) if (s[key] !== value) faults.push(`${who}'s ${slot} fog has ${key} ${key === "rgb" && s[key] !== null ? `0x${s[key].toString(16)}` : s[key]}, not ${key === "rgb" ? `0x${value.toString(16)}` : value}`);
  }
  return faults;
}

// [Doruk-Aksoy] The SVC2_FUASETVIEWFOG commands a server's netcap file holds.
export function countFogCommands(text) {
  return String(text).split(/\r?\n/).filter((line) => { const f = line.split(" "); return f.length >= 5 && f[3] === "232" && f[4] === String(SVC2_FUASETVIEWFOG); }).length;
}

const statesOf = async (client) => parseFogStates(await cap.exec(client.c, "fua_viewfog", { quietMs: 300 }));

// [Doruk-Aksoy] The fog commands the server sends while `puke` runs, `during` reads the clients, and `tics` more pass, from a netcap of its own.
async function sentWhile(sc, label, puke, tics, during = async () => {}) {
  const file = path.join(os.tmpdir(), `fua-netviewfog-${label.replace(/\W+/g, "-")}.netcap`).replace(/\\/g, "/");
  fs.rmSync(file, { force: true });
  await cap.exec(sc, `fua_netcap_start "${file}"`);
  await cap.exec(sc, puke);
  await during();
  await cap.waitTics(sc, tics);
  await cap.exec(sc, "fua_netcap_stop");
  const n = countFogCommands(fs.existsSync(file) ? fs.readFileSync(file, "utf8") : "");
  fs.rmSync(file, { force: true });
  return n;
}

// [Doruk-Aksoy] A client's puke rides its unreliable packet, which loss can drop, so it is sent again until the client holds `want`, as a player presses again.
async function pukeFrom(client, sc, script, want, tries = 5) {
  for (let i = 0; i < tries; i++) {
    await cap.exec(client.c, `puke ${script}`);
    await cap.waitTics(sc, 35);
    if (!fogFaults(await statesOf(client), want, "").length) return;
  }
}

const EVERYONE_1 = { everyone: { state: "on", rgb: 0x102030, start: 128, end: 256 } };
const OWN_2 = { own: { state: "on", rgb: 0x405060, start: 64, end: 128 } };
const NO_OWN = { own: { state: "off" } };
const LOCAL_3 = { everyone: { state: "on", rgb: 0x708090, start: 96, end: 192 } };
const EVERYONE_4 = { everyone: { state: "on", rgb: 0xa0b0c0, start: 32, end: 64 } };

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const [p0, p1] = set.clients;
  const faults = [];
  const check = async (when, rows) => { for (const [client, who, want] of rows) faults.push(...fogFaults(await statesOf(client), want, `${when}, ${who}`)); };
  await cap.waitTics(sc, 35);
  await check("on entering", [[p0, "player 0", { everyone: { state: "off" }, ...NO_OWN }], [p1, "player 1", { everyone: { state: "off" }, ...NO_OWN }]]);
  const first = await sentWhile(sc, label, "puke 1", 35);
  if (first !== set.clients.length) faults.push(`everyone's fog went out as ${first} commands, not one per client (${set.clients.length})`);
  await check("after the server's fog", [[p0, "player 0", EVERYONE_1], [p1, "player 1", EVERYONE_1]]);
  await pukeFrom(p0, sc, 2, OWN_2);
  await check("after player 0's own fog", [[p0, "player 0", { ...EVERYONE_1, ...OWN_2 }], [p1, "player 1", { ...EVERYONE_1, ...NO_OWN }]]);
  const p0Drawing = (await statesOf(p0)).drawing;
  if (p0Drawing !== "own") faults.push(`player 0 draws ${p0Drawing}, not its own fog`);
  await cap.exec(p1.c, "puke 3");
  await cap.waitTics(sc, 35);
  await check("after player 1's CLIENTSIDE fog", [[p0, "player 0", EVERYONE_1], [p1, "player 1", LOCAL_3]]);
  const fade = await sentWhile(sc, label, "puke 4", 90);
  if (fade !== set.clients.length) faults.push(`a two-second fade went out as ${fade} commands, not one per client (${set.clients.length})`);
  await check("after the server's fade", [[p0, "player 0", EVERYONE_4], [p1, "player 1", EVERYONE_4]]);
  const again = await sentWhile(sc, label, "puke 5", 20);
  if (again !== 0) faults.push(`the same fog set again sent ${again} commands, not 0`);
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(late.c, 35);
  await check("on joining late", [[late, `late joiner (player ${late.player})`, { ...EVERYONE_4, ...NO_OWN }]]);
  // [Doruk-Aksoy] Ten tics in, every client thins the fog as the server's clear asked.
  const thinning = async () => {
    await cap.waitTics(sc, 10);
    for (const [client, who] of [[p0, "player 0"], [p1, "player 1"], [late, "the late joiner"]]) {
      const text = await cap.exec(client.c, "fua_viewfog", { quietMs: 300 });
      if (!/everyone's: clearing .*, clearing thin \d+ of \d+ tics/.test(text)) faults.push(`mid-clear, ${who} is not thinning everyone's fog: ${text.split(/\r?\n/)[0]}`);
    }
  };
  const clear = await sentWhile(sc, label, "puke 6", 120, thinning);
  if (clear !== set.clients.length) faults.push(`a clear over three seconds went out as ${clear} commands, not one per client (${set.clients.length})`);
  await check("after the clear", [[p0, "player 0", { everyone: { state: "off" } }], [p1, "player 1", { everyone: { state: "off" } }], [late, "the late joiner", { everyone: { state: "off" } }]]);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: everyone's fog reached every client, an own fog only its player's, a CLIENTSIDE one only its client; a fade and a thin clear were one command each per client, the clear thinning on every client, the same fog again none, and a late joiner got everyone's but no one's own`, failed: 0 };
}

// [Doruk-Aksoy] Two players, on the snapshot netcode at its default level and with the legacy commands off (level 3) at 100 ms.
export const CONFIGS = onSnapshots([
  { name: "lan", players: 2 },
  { name: "nolegacy3-ping100", players: 2, lag: "100", serverCvars: { fua_snap_nolegacy: 3 } },
]);

runScenarioIfMain(import.meta.url, () => ({ name: "netviewfog", wad: buildNetViewFogPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
