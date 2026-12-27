// [Doruk-Aksoy] skyboxmany's maps with the first sky view unmakeable, as when memory runs out: exit 0 when every skybox still draws from the views that could be made.
// The build before lost every skybox, the main sky's too, once one picture failed.
//
// usage:  node scenarios/skyboxmanyfail.mjs [port]
import { runScenarioIfMain } from "../src/template.mjs";
import { VANTAGES, BOXES, buildSkyboxManyWad } from "./skyboxmany.mjs";

// [Doruk-Aksoy] At launch, since the views are made on the first frame and kept.
export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk", launchCvars: { fua_dg_skyportal_failview: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "skyboxmanyfail", wad: buildSkyboxManyWad(), maps: ["MAP01", "MAP02"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
