// [Doruk-Aksoy] A row of mirrors side by side (mirrorrow's MAP01): exit 0 when they share pictures, as SSNX MAP16's mirrors each holding a full-screen one took 591 MB of the GPU's memory at 1920x1080.
//
// usage:  node scenarios/mirrorsharing.mjs [port]
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { buildMirrorRowWad, PANELS, VANTAGES } from "./mirrorrow.mjs";
import { judgeMirrorRooms, readMirrorCosts, SIZE } from "./mirrorrooms.mjs";

// [Doruk-Aksoy] Every panel in sight reflected once, neighbours in two pictures by turns since the texels kept to spare round each overlap.
export const WANT = { passes: PANELS, pictures: 2 };

export async function judgeLaunch(c, inst, label) {
  return judgeMirrorRooms(label, await readMirrorCosts(c, VANTAGES[0].at), SIZE, WANT);
}

runScenarioIfMain(import.meta.url, () => ({ name: "mirrorsharing", wad: buildMirrorRowWad(), maps: ["MAP01"], size: SIZE,
  sides: [{ name: "vk", launchCvars: { r_mirror_recursions: 1 } }], judgeLaunch }), compareEachLaunch);
