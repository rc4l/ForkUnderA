// [Doruk-Aksoy] UZDoom's colour render styles (Multiply, InverseMultiply, ColorBlend, Source and ColorAdd) on sprites, UZDoom against ours: exit 0 when each pillar draws as UZDoom's does.
//
// usage:  node scenarios/renderstyles.mjs [port]
import { runScenarioIfMain, UZDOOM_VS_OURS } from "../src/template.mjs";
import { buildStationsWad, stationVantages, stationBoxes } from "./spritelook.mjs";

// [Doruk-Aksoy] InverseMultiply and Source have no DECORATE name in UZDoom either, so A_SetRenderStyle sets them; their plain twins keep the plain states.
const styled = (style, alpha = "1.0") => [`ELEC A -1 NoDelay A_SetRenderStyle(${alpha}, ${style})`, "Stop"];
const PLAIN = ["ELEC A -1", "Stop"];

// [Doruk-Aksoy] Each pillar's plain twin is a normal pillar, but half-alpha Source's is a half-alpha translucent one, since Source overwrites the screen where that blends.
export const STATIONS = [
  { name: "multiply", pillars: [
    { props: ["RenderStyle Multiply"], plain: [], differs: true },
    { props: [], plain: [], states: styled("STYLE_InverseMultiply"), plainStates: PLAIN, differs: true, floor: 0.3 },
    { props: ["RenderStyle ColorBlend"], plain: [], differs: true }] },
  { name: "add", pillars: [
    { props: ["RenderStyle ColorAdd"], plain: [], differs: true },
    { props: [], plain: ["RenderStyle Translucent", "Alpha 0.5"], states: styled("STYLE_Source", "0.5"), plainStates: PLAIN, differs: true },
    { props: ["RenderStyle Multiply", "Alpha 0.25"], plain: [], differs: true }] },
];

const LOOK = { prefix: "ZxStyle", firstNum: 15120 };
export const buildRenderStylesWad = (plain = false) => buildStationsWad(STATIONS, { ...LOOK, plain });
export const VANTAGES = stationVantages(STATIONS);

export const BOXES = stationBoxes(STATIONS);

export const SIDES = [...UZDOOM_VS_OURS, { name: "plain", uzdoom: true, wad: buildRenderStylesWad(true) }];

runScenarioIfMain(import.meta.url, () => ({ name: "renderstyles", wad: buildRenderStylesWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
