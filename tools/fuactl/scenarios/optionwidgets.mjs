// [rc4l] The option menus' scroll bar, sliders and text fields (features/menu-widgets): exit 0 when a long list follows the wheel, its bar, the arrow and page keys and a
// click lands on the row under it, a slider takes a typed number and refuses anything else, text fields edit with selection and undo, the search completes with Tab,
// and the saves list and a freeform field do the same.
//
// usage:  node scenarios/optionwidgets.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readMenu, typeText, chords, click, drag, wheel, menuNav, mouseMoveEvent, mouseButtonEvent, findLabel } from "../src/ui.mjs";
import { searchRowOf } from "./optionssearch.mjs";
import { near } from "./browserpictures.mjs";
import { pixelOf } from "./headerstyle.mjs";
import { encodePNG, decodePNG } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import path from "node:path";

const LONG = "FuaLongMenu", FIELDS = "FuaFieldMenu", FREEFORM = "FuaFieldFree", ROWS = 60;
const row = (i) => `Row ${String(i).padStart(2, "0")}`;

export const menudef = () => `OptionMenu "${LONG}"
{
	Title "LONG"
${Array.from({ length: ROWS }, (_, i) => `\tCommand "${row(i)}", "set zx_ow_row ${i}"\n`).join("")}}
OptionMenu "${FIELDS}"
{
	Title "FIELDS"
	Slider "Fraction", "zx_ow_fraction", 0, 1, 0.1, 1
	Slider "Whole", "zx_ow_whole", 0, 2000, 50, 0
	TextField "Words", "zx_ow_words"
}
FreeformMenu "${FREEFORM}"
{
	TextField
	{
		Pos 40, 60
		Size 200, 16
		CVar "zx_ow_free"
	}
}
`;
const CVARINFO = `user int zx_ow_row = -1;
user float zx_ow_fraction = 0.5;
user int zx_ow_whole = 100;
user string zx_ow_words = "old words";
user string zx_ow_free = "free";
`;

// [rc4l] What the mod restyles: the fill through MAPINFO and the knob by its picture's name.
export const KNOB = [255, 0, 255];
const MAPINFO = 'gameinfo\n{\n\tmenuslidercolor = "Green"\n}\n';

export function buildOptionWidgetsWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "MENUDEF", data: menudef() }, { name: "CVARINFO", data: CVARINFO },
    { name: "MAPINFO", data: MAPINFO }, { name: "FUA_SLIK", data: encodePNG(6, 6, Buffer.from(Array(36).fill(KNOB).flat())) }]);
}

// [rc4l] The long menu's rows on screen, top to bottom, as { n, x, y, w }.
export const rowsOf = (texts) => texts.map((t) => ({ ...t, n: Number(/^Row (\d+)$/.exec(t.text.trim())?.[1] ?? NaN) })).filter((t) => !Number.isNaN(t.n)).sort((a, b) => a.y - b.y);
export const spanOf = (rows) => (rows.length ? [rows[0].n, rows.at(-1).n] : [NaN, NaN]);

// [rc4l] How many pixels right of a label, on its row, are the knob's colour and how many are green.
export function sliderColours(img, label) {
  const knob = near(KNOB, 40);
  const count = { knob: 0, green: 0 };
  for (let y = label.y; y < label.y + 16; y++) for (let x = label.x + label.w; x < img.w; x++) {
    const px = pixelOf(img, x, y);
    if (knob(px)) count.knob++;
    if (px[1] > 60 && px[1] > px[0] * 1.6 && px[1] > px[2] * 1.6) count.green++;
  }
  return count;
}

// [rc4l] One line per thing that went wrong, from [what, got, wanted] readings.
export const faultsOf = (checks) => checks.filter(([, got, want]) => (want instanceof RegExp ? !want.test(String(got)) : typeof want === "function" ? !want(got) : got !== want))
  .map(([what, got, want]) => `${what}: ${JSON.stringify(got)}${typeof want === "function" ? "" : `, not ${want}`}`);

export function judgeOptionWidgetsFrom(label, checks) {
  const faults = faultsOf(checks);
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `${checks.length} readings of the long list, sliders, text fields, search and saves are as they should be`}`, failed: faults.length ? 1 : 0 };
}

const settle = () => cap.sleep(350);
const value = async (c, name) => cap.echoedCvar(await cap.exec(c, name, { until: new RegExp(`"${name}" is "[^"]*"`) }), name);
const open = (c, menu) => cap.exec(c, `closemenu;openmenu ${menu}`, { quietMs: 300 });

async function longList(c, checks) {
  const rows = async () => rowsOf((await readMenu(c)).texts);
  await open(c, LONG);
  const start = await rows(), shown = start.length, [, last] = spanOf(start);
  checks.push(["the list starts at its first row", start[0]?.n, 0], ["and does not fit whole", last < ROWS - 1, true]);
  const pitch = start[1].y - start[0].y, x = start[0].x + 4, top = start[0].y;

  await wheel(c, x, top + pitch * 4, "down", 2);
  await settle();
  const wheeled = await rows();
  checks.push(["the wheel moves the list by two rows a notch", wheeled[0]?.n, 4]);
  await click(c, x, wheeled[3].y + 3);
  await settle();
  checks.push(["a click after scrolling runs the row under it", await value(c, "zx_ow_row"), String(wheeled[3].n)]);

  await open(c, LONG);
  await menuNav(c, Array(last + 6).fill("down"), { delay: 25 });
  await settle();
  const down = await rows();
  await menuNav(c, ["enter"]);
  await cap.sleep(120);
  const chosen = Number(await value(c, "zx_ow_row"));
  checks.push(["the arrow keys bring the chosen row into view", down.some((r) => r.n === chosen) && chosen > last, true], ["with the row after it", spanOf(down)[1] > chosen, true]);

  await menuNav(c, ["pgdn", "pgdn", "pgdn", "pgdn"], { delay: 60 });
  await settle();
  checks.push(["Page Down ends at the last row", spanOf(await rows())[1], ROWS - 1]);
  await menuNav(c, ["enter"]);
  await cap.sleep(120);
  checks.push(["and chooses it", await value(c, "zx_ow_row"), String(ROWS - 1)]);
  await menuNav(c, Array(5).fill("pgup"), { delay: 60 });
  await settle();
  checks.push(["Page Up ends at the first row", (await rows())[0]?.n, 0]);

  // [rc4l] The bar is five menu pixels wide, four from the right edge, and a row is eight or nine high.
  const s = Math.max(1, Math.floor(pitch / 8)), menu = await readMenu(c);
  const bar = menu.images.filter((i) => /^fua_scrh$/i.test(i.name)).sort((a, b) => a.y - b.y)[0];
  checks.push(["the scroll bar is drawn", Boolean(bar), true]);
  if (!bar) return;
  await drag(c, bar.x + 2 * s, top + 6 * s, bar.x + 2 * s, top + pitch * shown + 60);
  await settle();
  checks.push(["the bar dragged to its end shows the last row", spanOf(await rows())[1], ROWS - 1]);
  await c.rpc("input.event", mouseMoveEvent(bar.x, top));
  await settle();
  checks.push(["and lets go of the pointer", spanOf(await rows())[1], ROWS - 1]);

  // [rc4l] Halfway through a row the list is cut at its edges, and rows are drawn for both parts.
  await drag(c, bar.x + 2 * s, top + pitch * shown - 8 * s, bar.x + 2 * s, top);
  await c.rpc("input.event", mouseMoveEvent(bar.x + 2 * s, top + 6 * s));
  await c.rpc("input.event", mouseButtonEvent(bar.x + 2 * s, top + 6 * s, { down: true }));
  let between = false;
  for (let i = 1; i <= 12 && !between; i++) {
    await c.rpc("input.event", mouseMoveEvent(bar.x + 2 * s, top + 6 * s + i));
    await cap.sleep(120);
    between = ((await rows())[0]?.y - top) % pitch !== 0;
  }
  await c.rpc("input.event", mouseButtonEvent(bar.x + 2 * s, top + 20 * s, { down: false }));
  checks.push(["a dragged list stops between rows too", between, true]);
}

async function fields(c, checks) {
  await open(c, FIELDS);
  const { captureVulkan } = await import("../src/shot.mjs");
  const colours = sliderColours(decodePNG(await captureVulkan(c, path.join(tempDir("optionwidgets-"), "sliders.png"))), await findLabel(c, "Whole"));
  checks.push(["the mod's knob picture is drawn", colours.knob, (n) => n > 20], ["the fill takes menuslidercolor", colours.green, (n) => n > 5]);

  const type = async (keys, text, after = ["enter"]) => { await menuNav(c, keys, { delay: 80 }); if (text) await typeText(c, text); await cap.sleep(80); await menuNav(c, after, { delay: 80 }); await cap.sleep(120); };
  await type(["enter"], "0.525");
  checks.push(["a typed number is kept past the slider's digits", await value(c, "zx_ow_fraction"), "0.525"]);
  await type(["enter"], "7");
  checks.push(["one past the end stops there", Number(await value(c, "zx_ow_fraction")), 1]);
  await type(["enter"], "0.2x");
  checks.push(["letters leave the old value", Number(await value(c, "zx_ow_fraction")), 1]);
  await type(["enter"], "0.3", ["back"]);
  checks.push(["Escape leaves the old value", Number(await value(c, "zx_ow_fraction")), 1]);
  await type(["enter", "backspace"], "");
  checks.push(["nothing at all leaves the old value", Number(await value(c, "zx_ow_fraction")), 1]);
  await type(["down", "enter"], "321");
  checks.push(["a whole slider takes one typed", await value(c, "zx_ow_whole"), "321"]);

  const whole = (await readMenu(c)).texts.find((t) => t.text.trim() === "321");
  checks.push(["the number is drawn beside its bar", Boolean(whole), true]);
  if (whole) {
    await click(c, whole.x + 4, whole.y + 4);
    await cap.sleep(150);
    await typeText(c, "45");
    await menuNav(c, ["enter"]);
    await cap.sleep(120);
    checks.push(["a click on the number opens it selected", await value(c, "zx_ow_whole"), "45"]);
  }

  await type(["down", "enter"], " more", ["end"]);
  await chords(c, ["ctrl+shift+left"]);
  await typeText(c, "x");
  await chords(c, ["ctrl+z", "ctrl+backspace"]);
  await typeText(c, "yet");
  await menuNav(c, ["enter"]);
  await cap.sleep(120);
  checks.push(["a text field selects, undoes and deletes words", await value(c, "zx_ow_words"), "old words yet"]);

  await open(c, FREEFORM);
  await menuNav(c, ["down", "enter"], { delay: 100 });
  await chords(c, ["ctrl+a"]);
  await typeText(c, "placed");
  await menuNav(c, ["enter"]);
  await cap.sleep(120);
  checks.push(["a freeform field does too", await value(c, "zx_ow_free"), "placed"]);
}

async function search(c, checks) {
  const typed = async () => { const r = searchRowOf(await readMenu(c)); return r?.value?.text.trim() ?? ""; };
  await open(c, "OptionsMenu");
  await typeText(c, "am_rot");
  await cap.sleep(150);
  await menuNav(c, ["tab"]);
  await cap.sleep(150);
  checks.push(["Tab finishes the word", await typed(), "am_rotate"]);
  await chords(c, ["ctrl+z"]);
  checks.push(["Ctrl+Z takes it back", await typed(), "am_rot"]);
  await chords(c, ["ctrl+a"]);
  await typeText(c, "zzz");
  await cap.sleep(150);
  checks.push(["nothing found is said", (await readMenu(c)).texts.some((t) => t.text.trim() === "Nothing found"), true]);
  const cross = (await readMenu(c)).images.find((i) => /^fua_clr$/i.test(i.name));
  if (cross) await click(c, cross.x + 2, cross.y + 2);
  await cap.sleep(150);
  checks.push(["the cross empties the search", await typed(), ""]);

  await typeText(c, "e");
  await cap.sleep(150);
  // [rc4l] The results' labels below the box, which move as the chosen one goes down; the game's own numbers behind them are shorter.
  const { label } = searchRowOf(await readMenu(c));
  const labels = async () => (await readMenu(c)).texts.filter((t) => t.y > label.y + 6 && t.text.trim().length > 4).map((t) => `${t.y} ${t.text.trim()}`).join();
  const down = (subtype) => c.rpc("input.event", { evtype: 4, subtype, data1: 10, data2: 0 });
  const top = await labels();
  await down(1);
  await cap.sleep(2500);
  await down(3);
  await settle();
  const held = await labels();
  await cap.sleep(500);
  checks.push(["Down held from the search box keeps going", held !== top, true], ["and stops when let go", await labels(), held]);
}

async function saves(c, checks) {
  await open(c, "SaveGameMenu");
  await menuNav(c, ["enter"], { delay: 150 });
  await typeText(c, "first two");
  await chords(c, ["ctrl+backspace"]);
  await typeText(c, "save");
  await cap.sleep(120);
  checks.push(["a save's name edits like any text", (await readMenu(c)).texts.some((t) => t.text.trim() === "first save"), true]);
  await menuNav(c, ["back", "back"], { delay: 100 });
}

export async function judgeOptionWidgets(c, inst, label) {
  const checks = [];
  for (const part of [longList, fields, search, saves]) await part(c, checks);
  await cap.exec(c, "closemenu");
  return judgeOptionWidgetsFrom(label, checks);
}

runScenarioIfMain(import.meta.url, () => ({ name: "optionwidgets", wad: buildOptionWidgetsWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeOptionWidgets }), compareEachLaunch);
