// [Doruk-Aksoy] Wall decals with no sprite in view, an alpha-mask scorch and an additive glow, on the path with a binding per material: exit 0 when every decal drew from the sprite atlas
// (its clipped corners' UVs moved onto the page) and the atlas changed the frame no more than repeating it does, as Complex Doom's scorches and splats between its sprites need.
//
// usage:  node scenarios/decalatlas.mjs [port], or fuactl scenarios decalatlas [--opengl]
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { buildWallDecalWad, VANTAGES } from "./walldecal.mjs";
import { SIDES } from "./spriteatlas.mjs";
import { judgeAtlasLaunch } from "./atlastaken.mjs";

// [Doruk-Aksoy] The atlas draws, with no sprite in view, are the decals'.
export function judgeLaunch(c, inst, label) {
  return judgeAtlasLaunch(c, label, { at: VANTAGES[0].at, tag: "decalatlas", what: "decals", missKey: "shape",
    drawn: async (_, stats) => stats.atlasDraws + (stats.misses.shape || 0) + (stats.misses.decal || 0) });
}

runScenarioIfMain(import.meta.url, () => ({ name: "decalatlas", wad: buildWallDecalWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }),
  compareEachLaunch);
