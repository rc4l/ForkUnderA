// [rc4l] The online menu's lists on their way to a row (features/menu-widgets/scrollglide): exit 0 when the servers, the experiences, the player's presets and a server's maps each move by less than a row on the wheel,
// stand between two rows while their bar is held there, take a press as the row seen under it, and then rest.
//
// usage:  node scenarios/browserglide.mjs
import fs from "node:fs";
import path from "node:path";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addOffline } from "../src/netplay.mjs";
import { launchInstance } from "../src/launch.mjs";
import { readMenu, click, mouseMoveEvent, mouseButtonEvent, wheel } from "../src/ui.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG } from "../src/pngcore.mjs";
import { wad } from "../src/udmf.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { buildBrowserPicturesWad } from "./browserpictures.mjs";
import { STYLE, findBars } from "./browserwidgets.mjs";
import { healthy, madeUp } from "./browserreplies.mjs";
import { engineWithPresets } from "./hostfromgame.mjs";
import * as cap from "../src/capture.mjs";

const named = (word) => Array.from({ length: 26 }, (_, i) => `${word} ${String(i).padStart(2, "0")}`);
export const SERVERS = named("Server"), ROOMS = named("Room"), PRESETS = named("Preset");

// [rc4l] The labels that open each list, and what its rows read. A map is pressed on its light `aside` of its name, and the line over the list then names it; the others show the chosen row's name beside it. The experiences are not all one height, so they stop `anywhere`.
export const LISTS = [
  { name: "server", open: ["MULTIPLAYER", "PUBLIC"], row: /^Server \d\d$/ },
  { name: "experience", open: ["HOST"], row: /^Room \d\d$/, anywhere: true },
  { name: "preset", open: ["CUSTOM"], row: /^Preset \d\d$/ },
  { name: "map", open: ["NEW", "MAPS", "DESELECT ALL", "DESELECT ALL"], row: /^MAP\d\d$/, told: /^Starts on (MAP\d\d)$/, aside: -15 },
];

// [rc4l] Where a list stands between its rows, in rows from -0.5 to 0.5, from its first row's place at rest and now.
export function rowsOff(rest, now, pitch) {
  const off = (now - rest) / pitch;
  return off - Math.round(off);
}

// [rc4l] Where to press in the row drawn at `y`, which is where its neighbour is once the list rests.
export const pressAt = (y, pitch, off) => Math.round(y + pitch * (0.2 + 0.3 * Math.sign(off)));

export function listFaults(name, { missing, shown, bar, moving, off, wanted, chosen, rest }) {
  if (missing) return [`no "${missing}" on the way to the ${name} list`];
  if (shown !== undefined) return [`the ${name} list shows ${shown} rows`];
  if (!bar) return [`the ${name} list has no bar`];
  const faults = [];
  if (!moving) faults.push(`the wheel moved the ${name} list a whole row at a time`);
  if (off === null) faults.push(`the held ${name} list only ever stood on a row`);
  else if (chosen !== wanted) faults.push(`a press on "${wanted}" in the moving ${name} list chose "${chosen}"`);
  if (rest !== undefined && Math.abs(rest) > 0.1) faults.push(`the ${name} list came to rest ${rest.toFixed(2)} rows off`);
  return faults;
}

export function judgeBrowserGlideFrom(label, faults) {
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `the ${LISTS.map((l) => l.name).join(", ")} lists glide, take a press where the row is seen, and rest`}`, failed: faults.length ? 1 : 0 };
}

async function playList(c, { name, open, row, told, aside = 10, anywhere }, dir) {
  const texts = async (settle = 60) => (await readMenu(c, { settle })).texts;
  // [rc4l] The topmost of the same words, as a question is asked over the button that led to it.
  for (const label of open) {
    const at = (await texts(300)).filter((t) => t.text.trim().toUpperCase() === label).sort((a, b) => a.y - b.y)[0];
    if (!at) return { missing: label };
    await click(c, at.x + 10, at.y + 4);
    await cap.sleep(500);
  }
  // [rc4l] The rows share their left edge, which the chosen row's name beside them does not.
  const rowsIn = (all) => { const named = all.filter((t) => row.test(t.text.trim())), x = Math.min(...named.map((t) => t.x)); return named.filter((t) => t.x < x + 40).sort((a, b) => a.y - b.y); };
  const rows = async () => rowsIn(await texts());

  const start = await rows();
  if (start.length < 6) return { shown: start.length };
  const pitch = (start.at(-1).y - start[0].y) / (start.length - 1), top = start[0].y, x = start[0].x + aside;
  const bar = findBars(decodePNG(await captureVulkan(c, path.join(dir, `${name}.png`)))).sort((a, b) => a.x - b.x)[0];
  if (!bar) return { bar };

  let moving = false;
  await c.rpc("input.event", mouseMoveEvent(x, top + pitch * 3));
  for (const way of ["down", "up", "down", "up"]) {
    await wheel(c, x, top + pitch * 3, way, 2);
    for (let i = 0; i < 3 && !moving; i++) moving = Math.abs(rowsOff(top, (await rows())[0].y, pitch)) > 0.1;
    await cap.sleep(500);
  }

  const middle = Math.round((bar.thumbTop + bar.thumbBottom) / 2);
  await c.rpc("input.event", mouseMoveEvent(bar.x, middle));
  await c.rpc("input.event", mouseButtonEvent(bar.x, middle, { down: true }));
  let off = null, seen = [];
  for (let i = 0; i < 16 && off === null; i++) {
    // [rc4l] The list glides to where the bar has it, and then stands there.
    await c.rpc("input.event", mouseMoveEvent(bar.x, middle + 20 + i));
    await cap.sleep(300);
    seen = await rows();
    const at = rowsOff(top, seen[0].y, pitch);
    if (Math.abs(at) > 0.25 && Math.abs(at) < 0.45) off = at;
  }
  const target = seen[4], y = pressAt(target.y, pitch, off ?? 0);
  await c.rpc("input.event", mouseButtonEvent(x, y, { down: true }));
  await cap.sleep(100);
  await c.rpc("input.event", mouseButtonEvent(x, y, { down: false }));
  await cap.sleep(700);

  const after = await texts(300);
  const chosen = told ? after.map((t) => told.exec(t.text.trim())?.[1]).find(Boolean) : after.find((t) => row.test(t.text.trim()) && t.x > x + 200)?.text.trim();
  return { bar, moving, off, wanted: target.text.trim(), chosen, rest: anywhere ? undefined : rowsOff(top, rowsIn(after)[0].y, pitch) };
}

export async function judgeNetplay(set, label, { wadPath }) {
  const dir = tempDir("browserglide-"), userDir = path.join(dir, "profile"), servers = [];
  for (const name of PRESETS) {
    const folder = path.join(userDir, "custompresets", name);
    fs.mkdirSync(folder, { recursive: true });
    fs.writeFileSync(path.join(folder, "addon.json"), JSON.stringify({ name, iwad: "freedoom2.wad", kind: "pve", files: [{ name: "zxglide.wad", md5: "0".repeat(32) }] }));
    fs.writeFileSync(path.join(folder, "server.cfg"), "cooperative 1\naddmap MAP01\n");
  }
  const rooms = ROOMS.map((name, i) => ({ id: `zxglide${i + 10}`, name, wad: () => wad([{ name: `ZXG${i + 10}`, data: name }]) }));
  const engine = engineWithPresets(set.server.inst.engine, [wadPath, set.iwad], rooms);
  const { c } = await addOffline(set, { args: ["+map", "MAP01"] }, { launch: (o) => launchInstance({ ...o, engine, userDir }) });
  await cap.waitInLevel(c);
  try {
    for (const name of SERVERS) {
      const server = await madeUp(() => healthy("another", name));
      servers.push(server);
      await c.rpc("browser.add", { address: server.address });
    }
    await cap.sleep(1000);
    await cap.exec(c, "openmenu fua_PlayOnline", { quietMs: 600 });
    const faults = [];
    for (const list of LISTS) faults.push(...listFaults(list.name, await playList(c, list, dir)));
    return judgeBrowserGlideFrom(label, faults);
  } finally { for (const s of servers) s.close(); }
}

export const CONFIGS = [{ name: "lists", players: 0 }];

runScenarioIfMain(import.meta.url, () => ({ name: "browserglide", wad: buildBrowserPicturesWad(STYLE, {}), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), (opts) => compareNetplay(opts));
