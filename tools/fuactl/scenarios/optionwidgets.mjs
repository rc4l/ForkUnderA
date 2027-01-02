// [rc4l] The option menus' scroll bar, sliders and text fields (features/menu-widgets): exit 0 when a long list follows the wheel, its bar, the arrow and page keys and a
// click lands on the row under it, a slider takes a typed number and refuses anything else, text fields edit with selection and undo, the search completes with Tab,
// the saves list and a freeform field do the same, and the colour sliders in Select Color and Player Setup show the colours each of their places would give.
//
// usage:  node scenarios/optionwidgets.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readMenu, typeText, chords, click, drag, wheel, menuNav, mouseMoveEvent, mouseButtonEvent, findLabel, clickLabel } from "../src/ui.mjs";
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
	ColorPicker "Glow", "zx_ow_glow"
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
user color zx_ow_glow = "40 90 f0";
`;

// [rc4l] What the mod restyles: the fill through MAPINFO and the knobs by their pictures' names.
export const KNOB = [255, 0, 255];
const MAPINFO = 'gameinfo\n{\n\tmenuslidercolor = "Green"\n}\n';

export function buildOptionWidgetsWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "MENUDEF", data: menudef() }, { name: "CVARINFO", data: CVARINFO },
    { name: "MAPINFO", data: MAPINFO }, { name: "FUA_SLIK", data: encodePNG(6, 6, Buffer.from(Array(36).fill(KNOB).flat())) },
    { name: "FUA_COLC", data: encodePNG(7, 7, Buffer.from(Array(49).fill(KNOB).flat())) }]);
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

// [rc4l] The colour bars top to bottom, each with the colours just inside its two ends and its knob's picture.
export function colourBars(img, images) {
  const knobs = images.filter((i) => /^fua_col[kc]$/i.test(i.name));
  const frames = images.filter((i) => /^fua_colb$/i.test(i.name)).sort((a, b) => a.y - b.y), last = frames.at(-1), outline = near([9, 10, 14], 12);
  // [rc4l] A menu pixel is as big as the last bar's outline is thick.
  let s = 0;
  for (let y = last?.y; last && y < last.y + 16 && (!s || outline(pixelOf(img, last.x + 10, y))); y++) if (outline(pixelOf(img, last.x + 10, y))) s++;
  return frames.map((bar) => {
    const at = (x) => pixelOf(img, Math.floor(bar.x + (x + 0.5) * s), Math.floor(bar.y + 2.5 * s));
    const knob = knobs.find((k) => k.y === bar.y && k.x >= bar.x && k.x < bar.x + 92 * s);
    return { x: bar.x, y: bar.y, s, ends: [at(2), at(89)], knob, under: knob ? Math.round((knob.x - bar.x) / s) : NaN, middle: at(knob ? (knob.x - bar.x) / s + 3 : 0) };
  });
}

// [rc4l] How many menu pixels wide the box of that picture is: its 7 are drawn at each end, and once stretched, from further left.
export function boxWidth(images, name, s) {
  const [right, left] = [...new Set(images.filter((i) => i.name.toLowerCase() === name).map((i) => i.x))].sort((a, b) => b - a);
  return (right - left) / s + 7;
}

// [rc4l] What is off in those three bars for a colour: each runs from none to all of its part with the other two as they are, and its knob is where the part is.
export function colourFaults(bars, colour) {
  if (bars.length !== 3) return `${bars.length} colour bars`;
  const part = (i, v) => colour.map((c, k) => (k === i ? v : c));
  return bars.flatMap((b, i) => [[0, 0], [1, 255]].filter(([end, v]) => !near(part(i, v), 8)(b.ends[end])).map(([end, v]) => `bar ${i} shows ${b.ends[end]}, not ${part(i, v)}`)
    .concat(b.under === Math.round((colour[i] / 255) * 85) ? [] : [`bar ${i}'s knob is ${b.under} along`])).join(", ");
}

// [rc4l] One line per thing that went wrong, from [what, got, wanted] readings.
export const faultsOf = (checks) => checks.filter(([, got, want]) => (want instanceof RegExp ? !want.test(String(got)) : typeof want === "function" ? !want(got) : got !== want))
  .map(([what, got, want]) => `${what}: ${JSON.stringify(got)}${typeof want === "function" ? "" : `, not ${want}`}`);

export function judgeOptionWidgetsFrom(label, checks) {
  const faults = faultsOf(checks);
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `${checks.length} readings of the long list, sliders, text fields, colours, search and saves are as they should be`}`, failed: faults.length ? 1 : 0 };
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

  const words = (await readMenu(c)).texts.find((t) => t.text.trim() === "old words");
  checks.push(["a text field shows its text", Boolean(words), true]);
  if (words) {
    // [rc4l] The click that opens it takes all of it, as three in a row do; two take the word under them.
    const at = Math.round(words.x + words.w * 0.7);
    for (const [times, typed, want] of [[1, "red green", "red green"], [3, "blue sky", "blue sky"], [2, "red", "blue red"]]) {
      await cap.sleep(600);
      for (let i = 0; i < times; i++) await click(c, at, words.y + 4);
      await typeText(c, typed);
      await menuNav(c, ["enter"]);
      await cap.sleep(120);
      checks.push([`${times} click(s) on a text field take ${times === 2 ? "the word" : "all of it"}`, await value(c, "zx_ow_words"), want]);
    }
    await cap.exec(c, 'set zx_ow_words "old words"', { quietMs: 200 });
  }
  await menuNav(c, ["enter"], { delay: 80 });
  await typeText(c, " more");
  await menuNav(c, ["end"], { delay: 80 });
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
  const placed = (await readMenu(c)).texts.find((t) => t.text.trim() === "placed");
  if (placed) await click(c, placed.x + 6, placed.y + 6);
  await typeText(c, "clicked");
  await menuNav(c, ["enter"]);
  await cap.sleep(120);
  checks.push(["and is all selected by a click", await value(c, "zx_ow_free"), "clicked"]);
}

async function colours(c, checks) {
  const { captureVulkan } = await import("../src/shot.mjs");
  const dir = tempDir("optionwidgets-");
  const look = async (name) => { const menu = await readMenu(c); return { menu, bars: colourBars(decodePNG(await captureVulkan(c, path.join(dir, `${name}.png`))), menu.images) }; };
  await open(c, FIELDS);
  await clickLabel(c, "Glow");
  await settle();
  const first = await look("picker");
  checks.push(["Select Color's bars show what each place gives", colourFaults(first.bars, [0x40, 0x90, 0xf0]), ""]);
  if (first.bars.length !== 3) return;
  const [red] = first.bars, x = red.knob.x + 3 * red.s, y = red.y + 3 * red.s;
  checks.push(["with the mod's knob on the chosen row", near(KNOB)(red.middle), true]);
  // [rc4l] Three menu pixels on each side of the widest number, in both menus and while typing.
  const widest = first.menu.texts.find((t) => t.text.trim() === "240").w / red.s + 6;
  checks.push(["its number's box fits the widest one", boxWidth(first.menu.images, "fua_boxr", red.s), widest]);
  await menuNav(c, ["enter"]);
  await typeText(c, "240");
  checks.push(["and is as wide while typing", boxWidth((await readMenu(c)).images, "fua_boxt", red.s), widest]);
  await menuNav(c, ["back"]);
  await settle();

  await c.rpc("input.event", mouseMoveEvent(x, y));
  await c.rpc("input.event", mouseButtonEvent(x, y, { down: true }));
  await c.rpc("input.event", mouseMoveEvent(x + 31 * red.s, y));
  await settle();
  const held = await look("held"), now = Number(held.menu.texts.find((t) => t.x > red.x + 92 * red.s && Math.abs(t.y - red.y) < 4 * red.s)?.text.trim());
  checks.push(["a dragged part is a whole number", Number.isInteger(now) && now > 0x40, true], ["and recolours the other bars while held", colourFaults(held.bars, [now, 0x90, 0xf0]), ""]);
  await c.rpc("input.event", mouseButtonEvent(x + 31 * red.s, y, { down: false }));
  await menuNav(c, ["back"]);
  await settle();
  checks.push(["leaving keeps the colour", await value(c, "zx_ow_glow"), `${now.toString(16)} 90 f0`]);

  await cap.exec(c, "color 4090f0", { quietMs: 200 });
  await open(c, "PlayerMenu");
  const player = await look("player");
  checks.push(["Player Setup's bars do the same", colourFaults(player.bars, [0x40, 0x90, 0xf0]), ""]);
  const green = player.menu.texts.find((t) => t.text.trim() === "144");
  checks.push(["with their numbers beside them", Boolean(green), true]);
  if (!green) return;
  await click(c, green.x + 6, green.y + 6);
  await cap.sleep(150);
  await typeText(c, "20");
  await cap.sleep(80);
  checks.push(["in a box as wide as Select Color's", boxWidth((await readMenu(c)).images, "fua_boxt", player.bars[0].s), widest]);
  await menuNav(c, ["enter"]);
  await settle();
  checks.push(["a typed number sets the player's colour", await value(c, "color"), "40 14 f0"], ["and recolours the bars", colourFaults((await look("typed")).bars, [0x40, 20, 0xf0]), ""]);
}

// [rc4l] Whether a typed colour code is on screen with what it colours right after it.
export function codeBeside(texts) {
  const code = texts.find((t) => t.text === "\\cv");
  return Boolean(code) && texts.some((t) => t.text === "Name" && t.y === code.y && Math.abs(code.x + code.w - t.x) <= 3);
}

async function playerName(c, checks) {
  await cap.exec(c, 'name "Plain"', { quietMs: 200 });
  await open(c, "PlayerMenu");
  const shown = async () => (await readMenu(c)).texts;
  const plain = (await shown()).find((t) => t.text === "Plain");
  checks.push(["the player's name is drawn", Boolean(plain), true]);
  if (!plain) return;
  // [rc4l] The dump stretches clean text over the height of the screen, which is not where it is drawn.
  const { h, w } = decodePNG(await (await import("../src/shot.mjs")).captureVulkan(c, path.join(tempDir("optionwidgets-"), "name.png")));
  const scale = Math.min(Math.floor(w / 320), Math.floor(h / 200));
  const y = Math.round(h / 2 + ((plain.y * 200) / h - 100 + 3) * scale);

  // [rc4l] The pointer moves on afterwards, which selects nothing once the button is up.
  await click(c, plain.x + 2, y);
  await c.rpc("input.event", mouseMoveEvent(plain.x + 20 * scale, y));
  await cap.sleep(80);
  await typeText(c, "\\cvName");
  await cap.sleep(120);
  checks.push(["its colour code stands beside what it colours", codeBeside(await shown()), true]);
  await click(c, plain.x, y + 60 * scale);
  await settle();
  checks.push(["a press elsewhere takes the name", (await shown()).some((t) => t.text === "Name" && t.x === plain.x), true], ["in its colour", (await value(c, "name")).replace(/[^ -~]/g, ""), "vName-"]);
  await click(c, plain.x + 2, y);
  await cap.sleep(150);
  checks.push(["opened again, the code is there to change", codeBeside(await shown()), true]);
  await menuNav(c, ["back"]);
}

async function search(c, checks) {
  const typed = async () => { const r = searchRowOf(await readMenu(c)); return r?.value?.text.trim() ?? ""; };
  await open(c, "CustomizeControls");
  const around = (await readMenu(c)), box = searchRowOf(around)?.label, lines = [...new Set(around.texts.filter((t) => t.text.trim()).map((t) => t.y))].sort((a, b) => a - b);
  const above = lines.filter((y) => y < box.y - 4).at(-1), [below, next, after] = lines.filter((y) => y > box.y + 4);
  const pitch = Math.min(next - below, after - next);
  checks.push(["the rows around the search box stand close to it", [box.y - above, below - box.y].every((gap) => gap > pitch && gap < pitch * 1.6), true]);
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
  for (const part of [longList, fields, colours, playerName, search, saves]) await part(c, checks);
  await cap.exec(c, "closemenu");
  return judgeOptionWidgetsFrom(label, checks);
}

runScenarioIfMain(import.meta.url, () => ({ name: "optionwidgets", wad: buildOptionWidgetsWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeOptionWidgets }), compareEachLaunch);
