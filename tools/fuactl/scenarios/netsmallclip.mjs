// [rc4l] A light pebble a server drops into a TERRAIN liquid whose small splash sinks 12 units (zandronum@7e0d5383e6ab), hosted with a player and an observer: exit 0 when each client holds the splash at the server's floorclip.
//
// usage:  node scenarios/netsmallclip.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

const POOL = { heightfloor: 0, heightceiling: 256, texturefloor: "FWATER1", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const DROP_SPOT = 10;
export const SMALL_CLIP = 12;

// [rc4l] A liquid whose small splash, for anything under 10 mass, sinks SMALL_CLIP units and never goes away.
export const TERRAIN = `splash ZXClipped
{
	smallclass ZXSmallSplash
	smallclip ${SMALL_CLIP}
	baseclass None
	chunkclass None
}
terrain ZXClippedWater
{
	splash ZXClipped
	liquid
}
floor FWATER1 ZXClippedWater
`;

export const DECORATE = `
Actor ZXSmallSplash
{
  +NOINTERACTION
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  }
}

Actor ZXPebble
{
  Radius 4
  Height 4
  Mass 5
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  }
}
`;

// [rc4l] A 1024x512 pool holding the starts, and the drop spot 128 units above its middle.
export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, POOL, () => ({ side: WALL }));
  m.thing({ x: 512, y: 256, height: 128, angle: 0, type: THING.MapSpot, id: DROP_SPOT });
  for (const [type, x] of [[1, 128], [2, 256], [3, 384]]) m.thing({ x, y: 64, angle: 90, type });
  return m;
}

// [rc4l] Script 1, puked on the server, drops the pebble.
export function behavior() {
  const code = [...callFunc(ACSF.SpawnSpotForced, [0, DROP_SPOT, 0, 0]), PCD.DROP, PCD.TERMINATE];
  return acsScripts([{ code, open: false, number: 1 }], ["ZXPebble"], { enhanced: true });
}

export function buildNetSmallClipPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: behavior() })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "terrain.txt", data: TERRAIN },
    { name: "mapinfo.txt", data: `map MAP01 "Clipped pool"\n{\n}\n` },
  ]);
}

// [rc4l] What is wrong with an instance's splashes: none, no clip reported, or a clip other than SMALL_CLIP.
// [Kaori-Chani] With `mirror`, a snapshot client's, the mirror it draws the splash with is held to the clip too, and must be there.
export function judgeSplash(actors, { mirror = false } = {}) {
  const splashes = (actors || []).filter((a) => a.c === "ZXSmallSplash");
  if (!splashes.length) return ["holds no small splash"];
  const faults = [];
  if (mirror && !splashes.some((s) => s.mirror === 1)) faults.push("holds no mirror of the small splash");
  for (const s of splashes) {
    if (typeof s.clip !== "number") faults.push(`splash ${s.netid} reports no floorclip`);
    else if (Math.abs(s.clip - SMALL_CLIP) > 0.01) faults.push(`splash ${s.netid} sinks ${s.clip} units, not ${SMALL_CLIP}`);
  }
  return faults;
}

// [rc4l] Long enough for the pebble to fall 128 units and its splash to reach every client.
export const SETTLE_TICS = 105;

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];

export async function judgeNetplay(set, label = "MAP01", { config = {} } = {}, deps = {}) {
  const { rows = actorsOf } = deps;
  // [Kaori-Chani] The snapshot is on unless a config turns it off, as the engine's own default is: a config with no cvars is not legacy.
  const mirror = (config.serverCvars || {}).fua_snap !== 0;
  const sc = set.server.c;
  await cap.exec(sc, "puke 1");
  await cap.waitTics(sc, SETTLE_TICS);
  const lines = [];
  let failed = 0;
  const report = (name, faults) => {
    lines.push(faults.length ? `FAIL ${label} ${name}: ${faults.join("; ")}` : `PASS ${label} ${name}: its splash sinks ${SMALL_CLIP} units`);
    if (faults.length) failed++;
  };
  report("server", judgeSplash(await rows(sc)));
  for (const c of set.clients) report(`${c.role} player ${c.player}`, judgeSplash(await rows(c.c, mirror ? { mirrors: 1 } : {}), { mirror }));
  return { lines, failed };
}

// [Kaori-Chani] Legacy, and the snapshot netcode at levels 2 and 3, where the splash a client draws is a mirror.
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netsmallclip", wad: buildNetSmallClipPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
