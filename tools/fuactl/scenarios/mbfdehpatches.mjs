// [Doruk-Aksoy] DeHackEd's tables shared by every patch until the last (uzdoom@f1017ef36): exit 0 when one patch's [SPRITES] rename of sprite 145
// reaches a frame another patch in the same load gives a thing, offline and on a server and its clients.
//
// usage:  node scenarios/mbfdehpatches.mjs
import { UdmfMap, wad, mapLumps, pk3, doomPicture } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

const HEADER = ["Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", ""];
// [Doruk-Aksoy] Two DEHACKED lumps, which the engine loads one after the other; either order needs the rename to reach the frame.
export const RENAMING_PATCH = [...HEADER, "[SPRITES]", "145 = ZXSP", ""].join("\n");
export const FRAME_PATCH = [...HEADER, "Thing 157", "ID # = 20397", "Bits = SOLID", "Initial frame = 1150", "",
  "Frame 1150", "Sprite number = 145", "Sprite subnumber = 0", "Duration = -1", "Next frame = 1150", ""].join("\n");
// [Doruk-Aksoy] DeHackEd thing 157 is the pool's Deh_Actor_156.
export const THING_CLASS = "Deh_Actor_156", THING_SPRITE = "ZXSPA";

export function buildPatchesMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 45, type: 1 });
  addPlayerStarts(m, [[256, 128], [128, 256]]);
  m.thing({ x: 512, y: 512, angle: 0, type: 20397 });
  return m;
}

export function buildPatchesPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildPatchesMap())) },
    { name: "dehacked.deh", data: FRAME_PATCH },
    { name: "dehacked.txt", data: RENAMING_PATCH },
    // [Doruk-Aksoy] The renamed sprite's picture, since a thing whose sprite has no frames spawns as Unknown.
    { name: "sprites/ZXSPA0.lmp", data: doomPicture(32, 32, 176) },
  ]);
}

// [Doruk-Aksoy] Where the thing on one instance does not draw the renamed sprite.
export function judgeThing(rows, when) {
  const copies = rows.filter((r) => r.c === THING_CLASS);
  if (!copies.length) return [`${when}: no ${THING_CLASS}`];
  return copies.filter((r) => r.sprite !== THING_SPRITE).map((r) => `${when}: ${THING_CLASS} draws ${r.sprite}, not the renamed ${THING_SPRITE}`);
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows } = deps;
  await waitTics(c, 10);
  const faults = judgeThing(await rows(c), "the game");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: one patch's sprite rename reached the other's frame`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows } = deps;
  await waitTics(set.server.c, 10);
  const faults = judgeThing(await rows(set.server.c), "the server");
  for (const m of set.clients) faults.push(...judgeThing(await rows(m.c, { mirrors: 1 }), who(m)));
  return result(label, faults, "on every instance one patch's sprite rename reached the other's frame");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfdehpatches", wad: buildPatchesPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
