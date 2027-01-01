// [rc4l] MENUDEF's fua_MouseStep: exit 0 when a slider with it is dragged only to that step and to both its ends, its arrow keys keep their own step, a slider without it is dragged as before, and IfOption(fua) is read while another port's block is skipped (features/slider-mouse-step).
//
// usage:  node scenarios/slidermousestep.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { click, drag, findLabel, menuNav } from "../src/ui.mjs";
import * as cap from "../src/capture.mjs";

const MENU = "FuaMouseStep", FREEFORM = "FuaMouseStepFree";

// [rc4l] Each slider: its label, cvar and range, the step its arrow keys move by and the one the mouse lands on, 0 for one dragged freely.
export const SLIDERS = [
  { menu: MENU, label: "Plain", cvar: "zx_ms_plain", min: 0, max: 1, step: 0.05, mouse: 0 },
  { menu: MENU, label: "Halved", cvar: "zx_ms_halved", min: 0, max: 1, step: 0.05, mouse: 0.025, fua: true },
  { menu: MENU, label: "Coarse", cvar: "zx_ms_coarse", min: 0.3, max: 2.9, step: 0.1, mouse: 0.5 },
  { menu: MENU, label: "Whole", cvar: "zx_ms_whole", min: 0, max: 100, step: 5, mouse: 25, int: true },
  { menu: FREEFORM, label: "Free plain", cvar: "zx_ms_fplain", min: 0, max: 1, step: 0.25, mouse: 0.25, unset: true },
  { menu: FREEFORM, label: "Free fine", cvar: "zx_ms_ffine", min: 0, max: 1, step: 0.25, mouse: 0.125 },
  { menu: FREEFORM, label: "Free zero", cvar: "zx_ms_fzero", min: 0, max: 1, step: 0.25, mouse: 0, zero: true },
];

const stepLine = (s) => (s.unset || (!s.mouse && !s.zero) ? "" : s.fua ? `\tIfOption(fua)\n\t{\n\t\tfua_MouseStep ${s.mouse}\n\t}\n` : `\tfua_MouseStep ${s.mouse}\n`);

// [rc4l] A keyword no engine has, in a block for a port that is not this one: reading it would stop the game from loading.
const OTHER_PORT = "\tIfOption(zxotherport)\n\t{\n\t\tzx_NoSuchKeyword 1\n\t}\n";

export function mouseStepMenudef() {
  const option = SLIDERS.filter((s) => s.menu === MENU).map((s) => `\tSlider "${s.label}", "${s.cvar}", ${s.min}, ${s.max}, ${s.step}, 3\n${stepLine(s)}`);
  const free = SLIDERS.filter((s) => s.menu === FREEFORM).map((s, i) =>
    `\tLabel\n\t{\n\t\tText "${s.label}"\n\t\tPos 20, ${40 + i * 30}\n\t}\n\tSlider\n\t{\n\t\tPos 140, ${40 + i * 30}\n\t\tCVar "${s.cvar}"\n\t\tRange ${s.min}, ${s.max}, ${s.step}\n\t}\n${stepLine(s)}`);
  return `OptionMenu "${MENU}"\n{\n\tTitle "MOUSE STEP"\n${OTHER_PORT}${option.join("")}}\nFreeformMenu "${FREEFORM}"\n{\n${free.join("")}}\n`;
}

export const mouseStepCvarinfo = () => SLIDERS.map((s) => `user ${s.int ? "int" : "float"} ${s.cvar} = ${s.max};\n`).join("");

export function buildMouseStepWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "MENUDEF", data: mouseStepMenudef() }, { name: "CVARINFO", data: mouseStepCvarinfo() }]);
}

const near = (a, b) => Math.abs(a - b) < 1e-4;
const onStep = (v, s) => near(v, s.min) || near(v, s.max) || near(v / s.mouse, Math.round(v / s.mouse));

// [rc4l] What is wrong with one slider's reading: the values clicked across it, both far drags and an arrow key from `from` to `to`.
export function sliderProblems(s, { clicked, low, high, from, to }) {
  const problems = [], stops = new Set(clicked);
  if (stops.size < 3) problems.push(`${s.label} took only ${stops.size} values from the mouse`);
  const off = s.mouse ? [...stops].filter((v) => !onStep(v, s)) : [];
  if (off.length) problems.push(`${s.label} was dragged to ${off.join(", ")}, off its step of ${s.mouse}`);
  if (!s.mouse && [...stops].every((v) => near(v / s.step, Math.round(v / s.step)))) problems.push(`${s.label} landed only on its keyboard step`);
  if (!near(low, s.min) || !near(high, s.max)) problems.push(`${s.label} was dragged from ${low} to ${high}, not ${s.min} to ${s.max}`);
  if (from !== undefined && !near(to - from, s.step)) problems.push(`${s.label}'s arrow key moved it by ${(to - from).toFixed(4)}, not ${s.step}`);
  return problems;
}

export function judgeMouseStepFrom(label, readings) {
  const problems = SLIDERS.flatMap((s, i) => (readings[i] ? sliderProblems(s, readings[i]) : [`${s.label} was not on screen`]));
  return { line: `${problems.length ? "FAIL" : "PASS"} ${label}: ${problems.length ? problems.join("; ") : `${SLIDERS.length} sliders moved by their own steps`}`, failed: problems.length ? 1 : 0 };
}

const value = async (c, s) => Number(cap.echoedCvar(await cap.exec(c, s.cvar, { until: new RegExp(`"${s.cvar}" is "[^"]*"`) }), s.cvar));

// [rc4l] Clicks along the slider's row to find it, then drags it past both ends and, in the option menu, presses right from its low end.
async function readSlider(c, s, row) {
  const at = await findLabel(c, s.label);
  if (!at) return null;
  const clicked = [];
  let grip = null, last = await value(c, s);
  // [rc4l] A slider starts at its top value, so the first click that changes it is the first one on it, and ten that don't are past its end.
  for (let x = at.x + at.w + 4, still = 0; x < 1100 && still < 10; x += 9) {
    await click(c, x, at.y + 4, { delay: 15 });
    const v = await value(c, s);
    if (v !== last) { grip ??= x; clicked.push(v); still = 0; } else if (grip !== null) still++;
    last = v;
  }
  if (grip === null) return { clicked, low: NaN, high: NaN };
  await drag(c, grip, at.y + 4, 1270, at.y + 4);
  const high = await value(c, s);
  await drag(c, grip, at.y + 4, 2, at.y + 4);
  const low = await value(c, s);
  if (row < 0) return { clicked, low, high };
  await menuNav(c, ["right"], { delay: 120 });
  return { clicked, low, high, from: low, to: await value(c, s) };
}

export async function judgeMouseStep(c, inst, label) {
  const readings = [];
  let open = null;
  for (const s of SLIDERS) {
    if (open !== s.menu) { await cap.exec(c, "closemenu"); await cap.exec(c, `openmenu ${s.menu}`); await cap.sleep(300); open = s.menu; }
    readings.push(await readSlider(c, s, s.menu === MENU ? 1 : -1));
  }
  await cap.exec(c, "closemenu");
  return { ...judgeMouseStepFrom(label, readings), readings };
}

runScenarioIfMain(import.meta.url, () => ({ name: "slidermousestep", wad: buildMouseStepWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeMouseStep }), compareEachLaunch);
