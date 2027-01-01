// [MGOOOOOO] A respawned player's protection as others see it: they flicker between a quarter, a half and three quarters see-through while it lasts, and stand solid once it is over; exit 0 when the watching player's client draws both.
//
// usage:  node scenarios/netrespawnlook.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { repliesEachTic, actorRows } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { drawnBody } from "./netplayerseen.mjs";

// [MGOOOOOO] The tics read once they are back, inside the 105 the protection lasts, and the wait past its end.
const TICS = 40, OVER = 130;
const LOOKS = [0.25, 0.5, 0.75];

export function buildRespawnWad() {
  const m = new UdmfMap();
  m.room(0, 0, 768, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 45, type: 1 });
  for (const [x, y] of [[128, 128], [640, 640], [128, 640], [640, 128]]) m.thing({ x, y, angle: 45, type: 11 });
  return wad(mapLumps("MAP01", m));
}

const near = (a, b) => Math.abs(a - b) < 0.02;

export async function judgeNetplay(set, label) {
  const sc = set.server.c, [a, b] = set.clients;
  await cap.waitTics(sc, 120);
  await cap.exec(a.c, "kill", { quietMs: 30 });
  await cap.waitTics(sc, 45);
  await cap.exec(a.c, "+use", { quietMs: 30 });
  await cap.waitTics(sc, 6);
  await cap.exec(a.c, "-use", { quietMs: 30 });
  await cap.waitTics(sc, 6);
  const live = drawnBody(await actorRows(sc, { all: true }), a.player);
  const seen = (await repliesEachTic(b.c, TICS, [["world.actors", { limit: 100000, all: true, mirrors: true }]]))
    .flatMap(({ replies: [r] }) => { const row = drawnBody(r?.actors || [], a.player); return row ? [row.alpha ?? 1] : []; });
  await cap.waitTics(sc, OVER);
  const after = drawnBody(await actorRows(b.c, { all: true, mirrors: true }), a.player);
  const looks = LOOKS.map((l) => seen.filter((s) => near(s, l)).length), ok = live?.health > 0 && looks.every((n) => n > 0) && looks.reduce((x, y) => x + y) === seen.length;
  const solid = after !== undefined && near(after.alpha ?? 1, 1);
  return { lines: [`${ok ? "PASS" : "FAIL"} ${label} protected: drawn at a quarter, a half and three quarters in ${looks.join(", ")} of ${seen.length} tics (health ${live?.health})`,
    `${solid ? "PASS" : "FAIL"} ${label} over: drawn at ${after?.alpha ?? 1}`], failed: (ok ? 0 : 1) + (solid ? 0 : 1) };
}

export const CONFIGS = [
  { name: "level2", players: 2, observers: 0, serverCvars: { deathmatch: 1, ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 2, observers: 0, serverCvars: { deathmatch: 1, ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 2, observers: 0, serverCvars: { deathmatch: 1, ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netrespawnlook", wad: buildRespawnWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
