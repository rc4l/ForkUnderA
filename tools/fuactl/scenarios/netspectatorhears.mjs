// [MGOOOOOO] What a client hears where it looks from and not where its own body stands: a spectator who flew 3,000 units off, and a player who watches a teammate that far away, each hear a thing that beeps there once a second. A player who only says it looks from there is told nothing of it (fua_csnap_debug_viewpoint, a client that lies).
//
// usage:  node scenarios/netspectatorhears.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";
import { channelsIn, heard } from "./netsoundonce.mjs";

const RATE = 11025, FAR = 3400, TICS = 140;
const DECORATE = 'ACTOR ZxBeeper 30510 { +NOGRAVITY Radius 8 Height 8 States { Spawn: BAL1 A 34 Bright | BAL1 A 1 Bright A_PlaySound("zx/beep", CHAN_BODY) | Loop } }'.replaceAll(" | ", "\n");

export function buildEarsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 4096, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 256, angle: 0, type: 1 });
  m.thing({ x: FAR, y: 256, angle: 0, type: 2 });
  for (const [type, y] of [[3, 64], [4, 448]]) m.thing({ x: 128, y, angle: 0, type });
  m.thing({ x: FAR, y: 128, height: 32, angle: 0, type: 30510 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: "decorate.txt", data: DECORATE },
    { name: "sndinfo.txt", data: "zx/beep zxbeep\n$limit zx/beep 0\n" }, { name: "sounds/zxbeep.wav", data: silentWav(0.5, RATE) }]);
}

async function beeps(c, tics) {
  const reads = [], end = Date.now() + tics * 1000 / 35;
  while (Date.now() < end) reads.push({ ms: Date.now(), channels: channelsIn(await cap.exec(c, "listsoundchannels", { quietMs: 40 })) });
  return heard(reads, "zx/beep").starts;
}

// [MGOOOOOO] Whose eyes a server's fua_snap_eyes says it goes by for a player, and how far along the hall they are; null where it names none.
export function eyesIn(text, player) {
  const m = new RegExp(`eyes of ${player}: (own|watched|told) at (-?\\d+) `).exec(text);
  return m && { whose: m[1], x: Number(m[2]) };
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, eye = set.clients.find((c) => c.role === "observer"), [home, away] = set.clients.filter((c) => c.role === "player"), lines = [];
  const line = (ok, what, says) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${what}: ${says}`);
  await cap.waitTics(sc, 35);
  const near = await beeps(away.c, TICS);
  line(near >= 3 && near <= 5, "the player beside it", `heard ${near} of 4 beeps`);
  await cap.exec(eye.c, "spectate", { quietMs: 60 });
  await cap.waitTics(sc, 35);
  await cap.exec(eye.c, "+speed; +forward", { quietMs: 30 });
  let at = null;
  for (const end = Date.now() + 15000; Date.now() < end;) { at = await eye.c.rpc("player.camera"); if (at.x > FAR - 200) break; await cap.waitTics(sc, 3); }
  await cap.exec(eye.c, "-forward; -speed", { quietMs: 30 });
  await cap.waitTics(sc, 35);
  at = await eye.c.rpc("player.camera");
  const flown = await beeps(eye.c, TICS);
  const left = (await sc.rpc("world.actors", { limit: 100000, all: true })).actors.find((a) => a.player === eye.player);
  line(at.x > FAR - 400 && flown >= 3 && flown <= 5, "a spectator who flew there", `at x ${Math.round(at.x)}, its body at the server at ${left ? Math.round(left.x) : "none"}, heard ${flown} of 4 beeps`);
  // [MGOOOOOO] A server without snapshots goes by no eyes.
  const eyes = async (client, whose, x, what) => {
    if (/legacy/.test(label)) return;
    const e = eyesIn(await cap.exec(sc, "fua_snap_eyes", { quietMs: 60 }), client.player);
    line(e?.whose === whose && Math.abs(e.x - x) < 200, what, e ? `the server goes by ${e.whose} eyes at x ${e.x}` : "the server names no eyes");
  };
  await eyes(eye, "told", at.x, "the spectator's own word counts");
  await cap.exec(home.c, `fua_csnap_debug_viewpoint "${FAR} 128 32"`, { quietMs: 60 });
  await cap.waitTics(sc, 35);
  await eyes(home, "own", 128, "a player who says it looks from there");
  await cap.exec(home.c, "spynext", { quietMs: 60 });
  await cap.waitTics(sc, 35);
  await eyes(home, "watched", FAR, "the same one, watching the teammate there");
  await cap.exec(home.c, 'fua_csnap_debug_viewpoint ""', { quietMs: 60 });
  const spied = await beeps(home.c, TICS);
  line(spied >= 3 && spied <= 5, "a player watching that one", `heard ${spied} of 4 beeps`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 2, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 2, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 2, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netspectatorhears", wad: buildEarsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
