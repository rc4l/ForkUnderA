// [Doruk-Aksoy] UZDoom's sprite shadows (+CASTSPRITESHADOW, +NOSPRITESHADOW, r_actorspriteshadow 2 and its fade height), UZDoom against ours: exit 0 when each floating pillar's shadow draws as UZDoom's does.
//
// usage:  node scenarios/spriteshadows.mjs [port]
import { runScenarioIfMain } from "../src/template.mjs";
import { buildStationsWad, stationVantages, stationBoxes } from "./spritelook.mjs";

const FLOAT = "+NOGRAVITY";
const HIGH = 48;

// [Doruk-Aksoy] Pillars floating over the floor, so each shadow lies clear of its pillar; every side runs r_actorspriteshadow 2.
export const STATIONS = [
  // [Doruk-Aksoy] A flagged pillar, a monster, and a monster that refuses one.
  { name: "cast", pillars: [
    { props: [FLOAT, "+CASTSPRITESHADOW"], plain: [FLOAT], height: HIGH, differs: true },
    { props: [FLOAT, "+ISMONSTER"], plain: [FLOAT, "+ISMONSTER", "+NOSPRITESHADOW"], height: HIGH, differs: true },
    { props: [FLOAT, "+ISMONSTER", "+NOSPRITESHADOW"], plain: [FLOAT, "+ISMONSTER", "+NOSPRITESHADOW"], height: HIGH }] },
  // [Doruk-Aksoy] An additive monster casts none unless flagged, and a translucent one casts a fainter one.
  { name: "style", pillars: [
    { props: [FLOAT, "+ISMONSTER", "RenderStyle Add"], plain: [FLOAT, "+ISMONSTER", "RenderStyle Add"], height: HIGH },
    { props: [FLOAT, "RenderStyle Add", "+CASTSPRITESHADOW"], plain: [FLOAT, "RenderStyle Add"], height: HIGH, differs: true },
    { props: [FLOAT, "+ISMONSTER", "RenderStyle Translucent", "Alpha 0.5"], plain: [FLOAT, "+ISMONSTER", "+NOSPRITESHADOW", "RenderStyle Translucent", "Alpha 0.5"],
      height: HIGH, differs: true, floor: 0.3 }] },
  // [Doruk-Aksoy] Flagged pillars at three heights, which the fade sides thin by height.
  { name: "fade", pillars: [16, 64, 112].map((height) => ({ props: [FLOAT, "+CASTSPRITESHADOW"], plain: [FLOAT], height, differs: true })) },
  // [Doruk-Aksoy] Casters shown as nothing (a TNT1 frame, alpha 0 translucent and additive) cast nothing, where their visible twins cast one.
  { name: "hide", pillars: [
    { props: [FLOAT, "+CASTSPRITESHADOW"], plain: [FLOAT, "+CASTSPRITESHADOW"], states: ["TNT1 A -1", "Stop"], plainStates: ["ELEC A -1", "Stop"], height: HIGH, differs: true },
    { props: [FLOAT, "+ISMONSTER", "RenderStyle Translucent", "Alpha 0"], plain: [FLOAT, "+ISMONSTER", "RenderStyle Translucent", "Alpha 1"], height: HIGH, differs: true },
    { props: [FLOAT, "+CASTSPRITESHADOW", "RenderStyle Add", "Alpha 0"], plain: [FLOAT, "+CASTSPRITESHADOW", "RenderStyle Add", "Alpha 1"], height: HIGH, differs: true, floor: 0.3 }] },
];

const LOOK = { prefix: "ZxShadow", firstNum: 15140 };
export const buildSpriteShadowsWad = (plain = false) => buildStationsWad(STATIONS, { ...LOOK, plain });
export const VANTAGES = stationVantages(STATIONS);

// [Doruk-Aksoy] The floor under a pillar's place, where its shadow lies, as narrow as the shadow so it is not lost in bare floor.
const SHADOW_X = [0.36, 0.5, 0.64];
export const shadowBox = (p) => [SHADOW_X[p] - 0.05, 0.55, SHADOW_X[p] + 0.05, 0.66];

const ALWAYS = { r_actorspriteshadow: 2 };
const FADE = { ...ALWAYS, r_actorspriteshadowfadeheight: 128 };

// [Doruk-Aksoy] Each pillar's box and its shadow's, ours within 0.4 of UZDoom, and where a shadow `differs` UZDoom without it at least `floor` off; the fade station's shadows also between the fade sides, those fading against UZDoom's unfaded.
function buildBoxes() {
  const judged = STATIONS.filter((st) => st.name !== "fade");
  const boxes = stationBoxes(judged).MAP01;
  for (const st of judged)
    st.pillars.forEach((pl, p) => {
      boxes[`${st.name}${p}-shadow`] = { box: shadowBox(p), vantage: st.name, ceiling: 0.4 };
      if (pl.differs) boxes[`${st.name}${p}-feat`] = { box: shadowBox(p), vantage: st.name, pair: ["uz", "plain"], floor: pl.floor ?? 0.6 };
    });
  STATIONS.find((st) => st.name === "fade").pillars.forEach((pl, p) => {
    boxes[`fade${p}`] = { box: shadowBox(p), vantage: "fade", ceiling: 0.4 };
    boxes[`fade${p}-faded`] = { box: shadowBox(p), vantage: "fade", pair: ["uzfade", "vkfade"], ceiling: 0.4 };
    boxes[`fade${p}-feat`] = { box: shadowBox(p), vantage: "fade", pair: ["uz", "plain"], floor: 0.6 };
  });
  // [Doruk-Aksoy] 64 and 112 units up the 128 fade thins a shadow to nothing, where UZDoom's unfaded one stands out.
  for (const p of [1, 2]) boxes[`fade${p}-fades`] = { box: shadowBox(p), vantage: "fade", pair: ["uz", "uzfade"], floor: 0.6 };
  return { MAP01: boxes };
}
export const BOXES = buildBoxes();

// [Doruk-Aksoy] Ours launch offline with sv_nomonsters 1, which would leave out the +ISMONSTER pillars.
const MONSTERS = { sv_nomonsters: 0 };
export const SIDES = [
  { name: "uz", uzdoom: true, cvars: ALWAYS },
  { name: "vk", cvars: ALWAYS, launchCvars: MONSTERS },
  { name: "plain", uzdoom: true, cvars: ALWAYS, wad: buildSpriteShadowsWad(true) },
  { name: "uzfade", uzdoom: true, cvars: FADE },
  { name: "vkfade", cvars: FADE, launchCvars: MONSTERS },
];

runScenarioIfMain(import.meta.url, () => ({ name: "spriteshadows", wad: buildSpriteShadowsWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
