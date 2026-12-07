// [Doruk-Aksoy] UZDoom's interpolation flags, ours at a tic's start, middle and end: exit 0 when a flagged pillar's scale, alpha, roll and angle blend across the tic, an unflagged one's hold, and +DONTINTERPOLATE's mover stands at the tic's end.
//
// usage:  node scenarios/spriteinterp.mjs [port]
import { runScenarioIfMain } from "../src/template.mjs";
import { buildStationsWad, stationVantages, pillarBox } from "./spritelook.mjs";

// [Doruk-Aksoy] Two tics of a look that flips each tic, as Spawn states.
const flips = (sprite, a, b) => [`${sprite} A 1 ${a}`, `${sprite} A 1 ${b}`, "Loop"];
const MOVER = ["+NOGRAVITY", "+NOINTERACTION"];

// [Doruk-Aksoy] Each station's flagged pillar, then the same unflagged; `blends` where the tic's middle is neither end, `still` where the flag holds it instead.
export const STATIONS = [
  { name: "scale", blends: true, pillars: [
    { props: ["+INTERPOLATESCALE"], states: flips("ELEC", "A_SetScale(1.0)", "A_SetScale(0.5)") },
    { props: [], states: flips("ELEC", "A_SetScale(1.0)", "A_SetScale(0.5)") }] },
  { name: "alpha", blends: true, pillars: [
    { props: ["RenderStyle Translucent", "+INTERPOLATEALPHA"], states: flips("ELEC", "A_SetTranslucent(1.0)", "A_SetTranslucent(0.2)") },
    { props: ["RenderStyle Translucent"], states: flips("ELEC", "A_SetTranslucent(1.0)", "A_SetTranslucent(0.2)") }] },
  { name: "roll", blends: true, pillars: [
    { props: ["+ROLLSPRITE", "+INTERPOLATEANGLES"], states: flips("ELEC", "A_SetRoll(0)", "A_SetRoll(40)") },
    { props: ["+ROLLSPRITE"], states: flips("ELEC", "A_SetRoll(0)", "A_SetRoll(40)") }] },
  // [Doruk-Aksoy] A zombieman's rotations, so its turn shows as another frame.
  { name: "angle", pillars: [
    { props: ["+INTERPOLATEANGLES"], states: flips("POSS", "A_SetAngle(0)", "A_SetAngle(135)") },
    { props: [], states: flips("POSS", "A_SetAngle(0)", "A_SetAngle(135)") }] },
  { name: "move", still: true, pillars: [
    { props: [...MOVER, "+DONTINTERPOLATE"], states: flips("ELEC", "A_ChangeVelocity(24, 0, 0, CVF_REPLACE)", "A_ChangeVelocity(-24, 0, 0, CVF_REPLACE)") },
    { props: MOVER, states: flips("ELEC", "A_ChangeVelocity(24, 0, 0, CVF_REPLACE)", "A_ChangeVelocity(-24, 0, 0, CVF_REPLACE)") }] },
];

export const buildSpriteInterpWad = () => buildStationsWad(STATIONS, { prefix: "ZxInterp", firstNum: 15200 });
export const VANTAGES = stationVantages(STATIONS);

// [Doruk-Aksoy] The same pinned tic pictured at its start, middle and end.
export const SIDES = [0, 500, 1000].map((f) => ({ name: `t${f}`, cvars: { fua_debug_ticfrac: f } }));

// [Doruk-Aksoy] A held pillar reads 0.00 between fractions and a moving one 0.5 to 3.5, so FLOOR and CEILING sit well between.
const FLOOR = 0.3, CEILING = 0.1;
const moves = (box, vantage, pair) => ({ box, vantage, pair, floor: FLOOR });
const holds = (box, vantage, pair) => ({ box, vantage, pair, ceiling: CEILING });
export const BOXES = { MAP01: Object.fromEntries(STATIONS.flatMap((st) => {
  const [flagged, plain] = [pillarBox(0), pillarBox(1)], ends = ["t0", "t1000"];
  const out = [[`${st.name}-flag`, (st.still ? holds : moves)(flagged, st.name, ends)], [`${st.name}-plain`, (st.still ? moves : holds)(plain, st.name, ends)]];
  if (st.blends) out.push([`${st.name}-mid0`, moves(flagged, st.name, ["t500", "t0"])], [`${st.name}-mid1`, moves(flagged, st.name, ["t500", "t1000"])]);
  return out;
})) };

runScenarioIfMain(import.meta.url, () => ({ name: "spriteinterp", wad: buildSpriteInterpWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
