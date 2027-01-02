// [rc4l] features/iwad-startup on games under names of their own: exit 0 when an .ipk3, an .ipk7, an .iwad and a .wad marked as an IWAD are each found and started,
// HOST > NEW offers them as games and not as mods, a mod stays a mod, and a game hosted on the .ipk3 is joined by its host and by a player who has the file.
//
// usage:  node scenarios/gamefiles.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { wad, pk3, pk7, readWad } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { launchInstance, stopInstance, slashed } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { readMenu, click, typeText } from "../src/ui.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { labelSpot } from "./browserreplies.mjs";
import { seenList, loads } from "./iwadsearch.mjs";

// [rc4l] With settings only UZDoom has, one of each shape, and an unknown compatibility flag.
export const iwadinfo = (name) => `IWAD
{
	Name = "${name}"
	Autoname = "fua.test.${name.toLowerCase().replace(/ /g, "")}"
	IWADName = "other.ipk3", 20
	NoKeyboardCheats
	Game = "Doom"
	Config = "Doom"
	Mapinfo = "mapinfo/doom2.txt"
	Compatibility = "Shorttex", "nosectionmerge"
	DeleteLumps = "DEMO1", "DEMO2"
	StartupType = "Doom"
	LoadLights = 1
	BannerColors = "ff ff ff", "20 60 a0"
}
`;

const marked = (lumps) => { const out = wad(lumps); out.write("IWAD", 0, "latin1"); return out; };
const files = (name, base) => [{ name: "iwadinfo.txt", data: iwadinfo(name) }, { name: "base.wad", data: base }];
const MAP = [{ name: "MAP01", data: "" }];

export const GAMES = {
  "zxone.v1.ipk3": (base) => pk3(files("Zx One", base)),
  "zxtwo.ipk7": (base) => pk7(files("Zx Two", base)),
  "zxthree.iwad": (base) => marked([{ name: "IWADINFO", data: iwadinfo("Zx Three") }, ...readWad(base)]),
  "zxfour.wad": (base) => base,
};
// [rc4l] A map, an .ipk3 that doesn't say what it is, and a base without a palette, as some mods ship theirs.
export const MODS = { "zxmap.wad": () => wad(MAP), "zxplain.ipk3": () => pk3([{ name: "maps/MAP01.wad", data: wad(MAP) }]), "zxbase.wad": () => marked(MAP) };

// [rc4l] What is wrong with the lists a launch made, or null: `found` is what it searched up, `games` and `mods` what HOST > NEW offers.
export function judgeLists({ found, games, mods }) {
  const faults = [], own = Object.keys(GAMES), other = Object.keys(MODS);
  const check = (what, list, wanted, unwanted) => {
    for (const n of wanted) if (!list.includes(n)) faults.push(`${what} misses ${n}`);
    for (const n of unwanted) if (list.includes(n)) faults.push(`${what} has ${n}`);
  };
  check("the startup list", found, own, other);
  if (games) check("the game list", games, own, other);
  if (mods) check("the mod list", mods, other, own);
  return faults.length ? faults.join("; ") : null;
}

const LAUNCHED = Object.keys(GAMES), HOSTED = "Zx hosted";
const press = async (c, words) => { const { x, y } = labelSpot((await readMenu(c)).texts, words); await click(c, x, y); await cap.sleep(600); };
const ours = (texts) => { const all = texts.map((t) => t.text.trim().toLowerCase()); return [...LAUNCHED, ...Object.keys(MODS)].filter((n) => all.includes(n)); };
const until = async (is, ms) => { for (const end = Date.now() + ms; Date.now() < end; await cap.sleep(300)) if (await is()) return true; return false; };
const joined = (c) => async () => (await c.rpc("net.state", {}).catch(() => null))?.connection === "active";

// [rc4l] HOST > NEW's two lists, the games' read from the box it opens.
async function hostLists(c, running) {
  await cap.exec(c, "openmenu fua_PlayOnline", { quietMs: 600 });
  await press(c, "HOST");
  await press(c, "NEW");
  // [rc4l] Found by their shared start, since the list holds the machine's own files too.
  await press(c, "SEARCH YOUR WADS");
  await typeText(c, "zx");
  let mods = [];
  await until(async () => (mods = ours((await readMenu(c)).texts).filter((n) => n !== running)).length >= Object.keys(MODS).length, 15000);
  // [rc4l] One letter more empties that list, which the box opens over.
  await typeText(c, "q");
  await press(c, running);
  let games = [];
  await until(async () => (games = ours((await readMenu(c)).texts)).length >= LAUNCHED.length, 8000);
  return { games, mods };
}

export async function compareGameFiles({ port = 7797 }) {
  const folder = tempDir("gamefiles"), base = fs.readFileSync(FREEDOOM2), gamePort = port + 24;
  for (const [name, make] of Object.entries({ ...GAMES, ...MODS })) fs.writeFileSync(path.join(folder, name), make(base));
  const known = seenList(fs.readFileSync(new URL("../../../src/zandronum/wadsrc/static/iwadinfo.txt", import.meta.url), "latin1"));
  // [rc4l] Started by the saved pick, which no launch is told where to find, and with nothing new to open the modal dialog for.
  const start = (name, at, extraArgs = []) => launchInstance({ port: at, map: "MAP01", iwad: null, extraArgs: ["-useip", "127.0.0.1", ...extraArgs], cvars: MUTE,
    startCvars: { queryiwad: "false", defaultiwad: name, fua_iwads_seen: [known, ...LAUNCHED].join(";") },
    iniSections: { "IWADSearch.Directories": { Path: slashed(folder) }, "FileSearch.Directories": { Path: slashed(folder) } } });
  const lines = [];
  let failed = 0;
  const judge = async (label, run) => {
    let fault;
    try { fault = await run(); } catch (e) { fault = e.message; }
    lines.push(fault ? `FAIL MAP01 ${label}: ${fault}` : `PASS MAP01 ${label}`);
    if (fault) failed++;
  };
  for (const name of LAUNCHED) await judge(`${name} is found and started`, async () => {
    const inst = await start(name, port);
    try {
      const c = await attach(inst);
      await cap.waitInLevel(c, c.scaled(60000));
      const found = String(await cap.exec(c, "get fua_iwads_seen", { quietMs: 300 })).match(/"([^"]*)"\s*$/m)?.[1].split(";") ?? [];
      if (!loads(readEngineLog(inst), folder, name)) return "another game started";
      return judgeLists({ found, ...(name === LAUNCHED[0] ? await hostLists(c, name) : {}) });
    } finally { await stopInstance(inst); }
  });
  await judge(`${LAUNCHED[0]} is hosted and joined`, async () => {
    const insts = [];
    try {
      insts.push(await start(LAUNCHED[0], port), await start(LAUNCHED[3], port + 1));
      const [host, guest] = [await attach(insts[0]), await attach(insts[1])];
      await cap.waitInLevel(host, host.scaled(60000));
      await cap.exec(host, `fua_hostmap MAP01 name "${HOSTED}" port ${gamePort}`, { quietMs: 800 });
      if (!(await until(joined(host), 45000))) return "its host never joined it";
      await cap.waitInLevel(guest, guest.scaled(60000));
      // [rc4l] By JOIN, which starts the player's game again on the server's.
      await guest.rpc("browser.add", { address: `127.0.0.1:${gamePort}` });
      await cap.exec(guest, "openmenu fua_PlayOnline", { quietMs: 600 });
      if (!(await until(async () => (await readMenu(guest)).texts.some((t) => t.text.trim() === HOSTED), 15000))) return "a second player never saw it listed";
      await press(guest, HOSTED);
      await press(guest, "JOIN");
      await typeText(guest, "j");
      if (!(await until(() => loads(readEngineLog(insts[1]), folder, LAUNCHED[0]) > 0, 30000))) return "the second player never started its game";
      return (await until(joined(guest), 45000)) ? null : "the second player never joined it";
    } finally { for (const i of insts) await stopInstance(i); }
  });
  return { lines, failed };
}

// [rc4l] No sides, so the suite's OpenGL pass leaves it: nothing here is judged by its picture.
runScenarioIfMain(import.meta.url, () => ({ name: "gamefiles", sides: [] }), compareGameFiles);
