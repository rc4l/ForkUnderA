// [Doruk-Aksoy] The Options menu's search across option menus (features/controls-search): exit 0 when the Options menu has a search row, a cvar's name finds its row
// in a submenu under that menu's title, the row found changes the cvar, Escape restores the menu, a submenu opened from the results returns to them, and Customize Controls
// still searches only its own rows. A mod's menu with fua_Search has the box on that line, finds a row of its submenu and scrolls the rows below.
//
// usage:  node scenarios/optionssearch.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { menuNav, typeText, readMenu } from "../src/ui.mjs";
import * as cap from "../src/capture.mjs";

// [rc4l] A mod's menus: two rows above the box, more below it than fit, a submenu whose row only its cvar's name finds, and a menu with a box redefined as one without.
export const MOD_ROWS = 60;
export const modMenudef = () => `OptionMenu "FuaSearchMod"
{
	Title "MOD SEARCH"
	StaticText "First line"
	StaticText "Second line"
	IfOption(fua)
	{
		fua_Search
	}
	Submenu "Deeper", "FuaSearchDeep"
${Array.from({ length: MOD_ROWS }, (_, i) => `\tCommand "Entry ${i + 1}", "zx_none"\n`).join("")}}
OptionMenu "FuaSearchDeep"
{
	Title "DEEPER ROWS"
	Option "Buried choice", "zx_os_buried", "OnOff"
}
OptionMenu "FuaSearchRedone"
{
	fua_Search
	Command "Old row", "zx_none"
}
OptionMenu "FuaSearchRedone"
{
	Command "New row", "zx_none"
}
`;

export function buildOptionsSearchWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "MENUDEF", data: modMenudef() }, { name: "CVARINFO", data: "user bool zx_os_buried = false;\n" }]);
}

const { sleep } = cap;
// [Doruk-Aksoy] Whether a line starts with `start`, spaces aside, since a row's label and value are read as one line however far apart they are drawn.
const squeezed = (s) => s.toLowerCase().replace(/\s+/g, "");
const has = (lines, start) => lines.some((l) => squeezed(l).startsWith(squeezed(start)));
// [Doruk-Aksoy] A cvar's value from what the console prints for it.
export const cvarValue = (text) => { const m = /is "([^"]*)"/.exec(String(text)); return m ? m[1] : null; };

// [Doruk-Aksoy] Queries typed one key at a time while the search row and the labels left on screen must hold still; each pulls menus of different label widths in and out.
export const STILL_QUERIES = ["rotate", "sound", "mouse"];

// [rc4l] The search row: its magnifier, the typed text right of it unless that is the hint, and the number of rows found; null when no magnifier is drawn.
export function searchRowOf({ texts, images }) {
  const label = images.find((i) => /^fua_find$/i.test(i.name));
  if (!label) return null;
  const line = texts.filter((t) => t.text.trim() && Math.abs(t.y - label.y) <= 3 && t.x > label.x).sort((a, b) => a.x - b.x);
  const found = line.at(-1) && /^\d+$/.test(line.at(-1).text.trim()) ? Number(line.at(-1).text) : null;
  return { label, value: line[0] && line[0].text !== "Search" ? line[0] : null, found };
}

// [rc4l] How far from the search row a text still belongs to it, since the Tab key's small letters sit lower than the typed ones.
export const SEARCH_ROW_PX = 8;

// [Doruk-Aksoy] A read's lines off the search row that it draws once, keyed by their texts joined, each with where its first text starts; blank texts (arrows, slider tracks) aside.
export function onceLines(texts, searchRow) {
  const lines = [];
  for (const t of [...texts].filter((t) => t.text.trim() && (!searchRow || Math.abs(t.y - searchRow.label.y) > SEARCH_ROW_PX)).sort((a, b) => a.y - b.y || a.x - b.x)) {
    const line = lines.find((l) => Math.abs(l.y - t.y) <= 3);
    if (line) line.parts.push(t); else lines.push({ y: t.y, parts: [t] });
  }
  const keyed = lines.map((l) => ({ key: l.parts.map((p) => p.text.trim()).join(" | "), x: l.parts[0].x }));
  const count = new Map();
  for (const l of keyed) count.set(l.key, (count.get(l.key) || 0) + 1);
  return new Map(keyed.filter((l) => count.get(l.key) === 1).map((l) => [l.key, l.x]));
}

// [Doruk-Aksoy] What moved between reads one key apart: the search row's label or text anywhere, or a line drawn once in both reads off the search row sideways.
export function stillFaults(runs) {
  const faults = [];
  for (const reads of runs) {
    const rows = reads.map(searchRowOf);
    const first = rows[0];
    const firstValue = rows.find((r) => r && r.value)?.value;
    reads.forEach((r, i) => {
      const row = rows[i], at = `after "${r.typed}"`;
      if (!row) { faults.push(`no search row ${at}`); return; }
      if (first && (row.label.x !== first.label.x || row.label.y !== first.label.y)) faults.push(`the search box moved from ${first.label.x},${first.label.y} to ${row.label.x},${row.label.y} ${at}`);
      if (firstValue && row.value && row.value.x !== firstValue.x) faults.push(`the typed text moved from x ${firstValue.x} to ${row.value.x} ${at}`);
      if (i === 0) return;
      const before = onceLines(reads[i - 1].texts, rows[i - 1]), now = onceLines(r.texts, row);
      const moved = [...now].filter(([key, x]) => before.has(key) && before.get(key) !== x).map(([key, x]) => `"${key}" ${before.get(key)}->${x}`);
      if (moved.length) faults.push(`${moved.length} lines moved sideways ${at} (${moved.slice(0, 3).join(", ")})`);
    });
  }
  return faults;
}

// [rc4l] What is wrong with the mod's menu: as opened, scrolled to its end, with its buried row found and that row changed.
export function modMenuFaults({ opened, scrolled, found, buried, redone }) {
  const y = (read, text) => read.texts.find((t) => squeezed(t.text) === squeezed(text))?.y, box = searchRowOf(opened)?.label.y;
  const faults = [];
  if (!(y(opened, "First line") < y(opened, "Second line") && y(opened, "Second line") < box && box < y(opened, "Deeper"))) faults.push("the mod's search box is not between its second line and its first row");
  if (searchRowOf(scrolled)?.label.y !== box || y(scrolled, "Second line") !== y(opened, "Second line")) faults.push("the mod's rows above the box scrolled");
  if (y(scrolled, `Entry ${MOD_ROWS}`) === undefined || y(scrolled, "Deeper") !== undefined) faults.push("the mod's rows below the box did not scroll to the last");
  if (!has(found, "DEEPER ROWS") || !has(found, "Buried choice") || has(found, "Entry 1")) faults.push(`the mod's search did not find its submenu's row (${found.join(" | ")})`);
  if (!y(redone, "New row") || y(redone, "Old row") || searchRowOf(redone)) faults.push("the mod's menu with a search box could not be redefined");
  if (buried !== "true") faults.push(`the found row left the mod's cvar at ${buried}`);
  return faults;
}

// [Doruk-Aksoy] The verdict from the menu lines read at each step and the cvar's value before and after the found row was changed.
export function judgeOptionsSearchFrom(label, s) {
  const faults = [...stillFaults(s.still || []), ...(s.mod ? modMenuFaults(s.mod) : [])];
  if (!s.openedRow) faults.push("the Options menu has no search row");
  if (!has(s.found, "AUTOMAP OPTIONS") || !has(s.found, "Rotate automap")) faults.push(`am_rotate did not find Rotate automap under AUTOMAP OPTIONS (${s.found.join(" | ")})`);
  if (s.count !== 1) faults.push(`the search row counted ${s.count} found, not 1`);
  if (has(s.found, "Customize Controls")) faults.push("the Options menu's own rows stayed beside the results");
  if (s.before === null || s.after === null || s.before === s.after) faults.push(`the found row left am_rotate at ${s.after} (was ${s.before})`);
  if (!has(s.cleared, "Customize Controls") || has(s.cleared, "Rotate automap")) faults.push("Escape on the search row did not bring the Options menu back");
  if (!has(s.submenu, "Field of View") || s.submenuRow) faults.push("Enter on a found submenu did not open it");
  if (s.backQuery !== "field of view" || !has(s.back, "FIELD OF VIEW")) faults.push(`leaving the submenu did not return to the results (${s.back.join(" | ")})`);
  if (!has(s.controls, "Next weapon") || has(s.controls, "Rotate automap") || has(s.controls, "AUTOMAP OPTIONS")) faults.push("Customize Controls did not keep to its own rows");
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : "found am_rotate under its menu, changed it, came back from a submenu, controls stayed local, nothing moved while typing, and a mod's own menu searched too"}`, failed: faults.length ? 1 : 0 };
}

export async function judgeOptionsSearch(c, inst, label) {
  const read = async () => (await readMenu(c)).lines.map((l) => l.text);
  const s = { still: [] };
  for (const query of STILL_QUERIES) {
    await cap.exec(c, "openmenu OptionsMenu", { quietMs: 400 });
    const reads = [{ typed: "", ...await readMenu(c) }];
    for (let i = 1; i <= query.length; i++) {
      await typeText(c, query[i - 1]);
      await sleep(150);
      reads.push({ typed: query.slice(0, i), ...await readMenu(c) });
    }
    s.still.push(reads);
    await cap.exec(c, "closemenu");
  }
  await cap.exec(c, "openmenu OptionsMenu", { quietMs: 400 });
  s.openedRow = searchRowOf(await readMenu(c));
  await typeText(c, "am_rotate");
  await sleep(200);
  s.count = searchRowOf(await readMenu(c))?.found;
  s.found = await read();
  s.before = cvarValue(await cap.exec(c, "am_rotate"));
  await menuNav(c, ["enter", "right"], { delay: 200 });
  s.after = cvarValue(await cap.exec(c, "am_rotate"));
  await menuNav(c, ["up", "back"], { delay: 200 });
  s.cleared = await read();
  await typeText(c, "field of view");
  await menuNav(c, ["enter", "enter"], { delay: 300 });
  s.submenu = await read();
  s.submenuRow = searchRowOf(await readMenu(c));
  await menuNav(c, ["back"], { delay: 300 });
  s.back = await read();
  s.backQuery = searchRowOf(await readMenu(c))?.value?.text.trim();
  await cap.exec(c, "closemenu");
  await cap.exec(c, `am_rotate ${s.before ?? 0}`);
  await cap.exec(c, "openmenu CustomizeControls", { quietMs: 400 });
  await typeText(c, "weapnext");
  await sleep(200);
  s.controls = await read();
  await cap.exec(c, "closemenu");
  await cap.exec(c, "openmenu FuaSearchMod", { quietMs: 400 });
  s.mod = { opened: await readMenu(c) };
  await menuNav(c, ["down", ...Array(6).fill("pgdn")], { delay: 60 });
  await sleep(300);
  s.mod.scrolled = await readMenu(c);
  await typeText(c, "os_buried");
  await sleep(200);
  s.mod.found = await read();
  await menuNav(c, ["enter", "right"], { delay: 200 });
  s.mod.buried = cvarValue(await cap.exec(c, "zx_os_buried"));
  await cap.exec(c, "closemenu");
  await cap.exec(c, "openmenu FuaSearchRedone", { quietMs: 400 });
  s.mod.redone = await readMenu(c);
  await cap.exec(c, "closemenu");
  return judgeOptionsSearchFrom(label, s);
}

runScenarioIfMain(import.meta.url, () => ({ name: "optionssearch", wad: buildOptionsSearchWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeOptionsSearch }), compareEachLaunch);
