// [Doruk-Aksoy] UZDoom's sprite looks from DECORATE (LightLevel and +ADDLIGHTLEVEL, +MASKROTATION with VisibleAngles and VisiblePitch, LeanRoll's angled roll, +ISOMETRICSPRITES), UZDoom against ours: exit 0 when each station draws as UZDoom's does.
//
// usage:  node scenarios/spritelook.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, UZDOOM_VS_OURS } from "../src/template.mjs";

export const ROW_Y = 448, VIEW_Y = 192, STATION_WIDTH = 512, SPREAD = 96;

const MASKED = ["+MASKROTATION", "VisibleAngles -45, 45", "VisiblePitch -90, 90"];
const PLAIN_ROLL = ["+ROLLSPRITE", "+STRETCHPIXELS"];
const rolled = (deg) => [`ELEC A -1 NoDelay A_SetRoll(${deg})`, "Stop"];

// [Doruk-Aksoy] Each station's pillars, left to right: `props` with the feature, `plain` without it, and `differs` where that shows.
export const STATIONS = [
  { name: "light", pillars: [
    { props: ["LightLevel 255"], plain: [], differs: true },
    { props: ["+ADDLIGHTLEVEL", "LightLevel 64"], plain: [], differs: true },
    { props: ["LightLevel 32"], plain: [], differs: true }] },
  // [Doruk-Aksoy] Facing the viewer and shown, facing away and hidden, and seen level where only a raised view would show it.
  { name: "mask", pillars: [
    { props: MASKED, plain: [], angle: 270 },
    { props: MASKED, plain: [], angle: 90, differs: true },
    { props: ["+MASKROTATION", "VisibleAngles -180, 180", "VisiblePitch 10, 30"], plain: [], angle: 270, differs: true }] },
  // [Doruk-Aksoy] The same roll leaning toward the viewer, across it, and with its lean turned back round by AngledRollOffset.
  { name: "lean", pillars: [
    { props: ["LeanRoll"], plain: PLAIN_ROLL, angle: 270, states: rolled(30) },
    { props: ["LeanRoll"], plain: PLAIN_ROLL, angle: 0, states: rolled(30), differs: true },
    { props: ["LeanRoll", "AngledRollOffset 90"], plain: PLAIN_ROLL, angle: 0, states: rolled(30), differs: true }] },
  // [Doruk-Aksoy] +ISOMETRICSPRITES drawn its radius times the square root of two nearer the viewer, more for a wider actor, and a plain pillar as it was.
  { name: "iso", pillars: [
    { props: ["+ISOMETRICSPRITES"], plain: [], differs: true },
    { props: ["+ISOMETRICSPRITES", "Radius 48"], plain: ["Radius 48"], differs: true },
    { props: [], plain: [] }] },
];

// [Doruk-Aksoy] Every pillar's DECORATE, a tech pillar by default, each with its `props` or, `plain`, its `plain` ones (and `plainStates` where given); numbered from `firstNum` three to a station.
export function stationsDecorate(stations, prefix, firstNum, plain = false) {
  return stations.flatMap((st, s) => st.pillars.map((pl, p) => {
    const props = (plain ? pl.plain : pl.props).map((x) => `  ${x}\n`).join("");
    const states = ((plain && pl.plainStates) || pl.states || ["ELEC A -1", "Stop"]).map((x) => `    ${x}\n`).join("");
    return `actor ${prefix}_${st.name}${p} : TechPillar ${firstNum + s * 3 + p}\n{\n${props}  States\n  {\n  Spawn:\n${states}  }\n}\n`;
  })).join("");
}

// [Doruk-Aksoy] A room with each station's pillars in a row before its own vantage, a pillar with a `height` placed that far above the floor.
export function buildStationsWad(stations, { prefix, firstNum, plain = false, lightlevel = 160 }) {
  const m = new UdmfMap();
  m.room(0, 0, stations.length * STATION_WIDTH, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  stations.forEach((st, s) => st.pillars.forEach((pl, p) =>
    m.thing({ x: stationX(s) + (p - 1) * SPREAD, y: ROW_Y, angle: pl.angle ?? 270, type: firstNum + s * 3 + p, ...(pl.height ? { height: pl.height } : {}) })));
  m.thing({ x: stationX(0), y: VIEW_Y, angle: 90, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "DECORATE", data: stationsDecorate(stations, prefix, firstNum, plain) }]);
}

const stationX = (s) => STATION_WIDTH / 2 + s * STATION_WIDTH;
export const stationVantages = (stations) => stations.map((st, s) => ({ name: st.name, at: { x: stationX(s), y: VIEW_Y, z: 0, angle: 90, pitch: 0 } }));

// [Doruk-Aksoy] A pillar's part of the frame by its place, wide enough for a leaning one's top.
const COLUMNS = [[0.22, 0.4], [0.44, 0.56], [0.6, 0.78]];
export const pillarBox = (p) => [COLUMNS[p][0], 0.15, COLUMNS[p][1], 0.7];

const LOOK = { prefix: "ZxLook", firstNum: 15100 };
export const buildSpriteLookWad = (plain = false) => buildStationsWad(STATIONS, { ...LOOK, plain });
export const VANTAGES = stationVantages(STATIONS);

// [Doruk-Aksoy] Each pillar's box, ours within `ceiling` of UZDoom, and where it `differs` UZDoom at least `floor` (or the pillar's own) off without the feature, so a feature drawn wrong fails and a box blind to it does too.
export const stationBoxes = (stations, { floor = 0.6, ceiling = 0.4 } = {}) => ({ MAP01: Object.fromEntries(stations.flatMap((st) => st.pillars.flatMap((pl, p) => {
  const box = pillarBox(p), name = `${st.name}${p}`;
  const same = [name, { box, vantage: st.name, ceiling }];
  return pl.differs ? [same, [`${name}-feat`, { box, vantage: st.name, pair: ["uz", "plain"], floor: pl.floor ?? floor }]] : [same];
}))) });

// [Doruk-Aksoy] Ours within 0.15 of UZDoom, and UZDoom 0.91 to 4.59 off without each feature.
export const BOXES = stationBoxes(STATIONS);

export const SIDES = [...UZDOOM_VS_OURS, { name: "plain", uzdoom: true, wad: buildSpriteLookWad(true) }];

runScenarioIfMain(import.meta.url, () => ({ name: "spritelook", wad: buildSpriteLookWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
