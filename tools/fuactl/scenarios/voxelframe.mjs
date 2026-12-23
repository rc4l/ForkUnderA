// [Doruk-Aksoy] A map thing whose sprite has no picture, only a voxel for its frame A: exit 0 when it spawns as its own class, as ZDCMP2's forklift spawned as Unknown since MAX<int>(-1, 0u) compared unsigned and its sprite kept no frames.
//
// usage:  node scenarios/voxelframe.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { kvxBox, voxelLumps } from "../src/kvx.mjs";

export const PROP = { name: "ZxVoxProp", ednum: 20390, sprite: "ZXVP" };

export const DECORATE = [`actor ${PROP.name} ${PROP.ednum}`, "{", "\tRadius 16", "\tHeight 32", "\t+SOLID", "\tStates", "\t{", "\tSpawn:",
  `\t\t${PROP.sprite} A -1`, "\t\tStop", "\t}", "}", ""].join("\n");

// [Doruk-Aksoy] One room, the prop in front of the player, and the prop's voxel named for its sprite's frame A.
export function buildVoxelFrameWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  m.thing({ x: 256, y: 256, angle: 180, type: PROP.ednum });
  return wad([{ name: "DECORATE", data: DECORATE }, ...voxelLumps(`${PROP.sprite}A`, kvxBox(16, 16, 32)), ...mapLumps("MAP01", m)]);
}

// [Doruk-Aksoy] The verdict: the map's prop stands as its class, and nothing spawned as Unknown.
export function judgeVoxelFrame(label, classes) {
  if (!Array.isArray(classes)) return { line: `FAIL ${label}: no actor list`, failed: 1 };
  const unknown = classes.filter((c) => c === "Unknown").length;
  const props = classes.filter((c) => c === PROP.name).length;
  if (unknown > 0 || props !== 1) return { line: `FAIL ${label}: ${props} ${PROP.name} and ${unknown} Unknown, as a voxel-only frame left its sprite with no frames`, failed: 1 };
  return { line: `PASS ${label}: the voxel-only prop spawned as ${PROP.name}`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  const { actors } = await c.rpc("state.actors", { limit: 100000 });
  return judgeVoxelFrame(label, Array.isArray(actors) ? actors.map((a) => a.c) : null);
}

runScenarioIfMain(import.meta.url, () => ({ name: "voxelframe", wad: buildVoxelFrameWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
