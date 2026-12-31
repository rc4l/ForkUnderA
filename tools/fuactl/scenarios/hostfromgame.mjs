// [MGOOOOOO] A player who hosts from inside the game (fua_hostmap), playing a wad loaded by a path with ".." in it and giving the server a coloured name in dashes: exit 0 when the game joins the server it started, both run the wad, the server has the name that was typed, and a second player is told when the host stops it, by leaving it or by closing the game.
// [MGOOOOOO] And when a server started from the HOST tab ends for good by STOP SERVER, gives way to one other by SWITCH TO THIS, starts once more by the Disconnect button, which leads back to the last game played here, and leaves its host on the server it was stopped for.
//
// The server is held to this machine because its game is (-useip); an engine without that opens it to the network, so give this scenario to a build that has it.
//
// usage:  node scenarios/hostfromgame.mjs [port]
import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addOffline, readEngineLog, udpPortFree } from "../src/netplay.mjs";
import { launchInstance, slashed } from "../src/launch.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { click, readMenu, typeText } from "../src/ui.mjs";
import * as cap from "../src/capture.mjs";
import { labelSpot } from "./browserreplies.mjs";
import { buildUpdatedWad, buildWadDownloadWad } from "./waddownload.mjs";

export const TYPED = "-=[\\cgRed\\c-]=- DM";

// [MGOOOOOO] A name as the bridge hands it over, which leaves out the character a colour code begins with.
export const plainName = (name) => String(name ?? "").replace(/\\c|\x1c/g, "").trim();

// [MGOOOOOO] How long a second player may wait to hear that the server is gone.
export const TOLD_MS = 4000;

// [MGOOOOOO] The verdict from the game's connection, the wads each side holds, the name in the list, and how long the second player waited for the server's goodbye (null where none came).
// [MGOOOOOO] `again` is whether Continue started it once more after the host left it, for a host that asked.
export function judgeHosted(label, { connected, said, wad, held, name, admin, joined, told, again }) {
  if (!connected) return `FAIL ${label}: the game never joined the server it started (${said || "nothing said"})`;
  const faults = [];
  if (!held) faults.push(`the server runs without ${wad}`);
  if (plainName(name) !== plainName(TYPED)) faults.push(`it is listed as "${plainName(name)}", not "${plainName(TYPED)}"`);
  if (!admin) faults.push("the game that started it isn't its administrator");
  if (!joined) faults.push("a second player couldn't join it");
  else if (told === null || told > TOLD_MS) faults.push(`the second player was left waiting when the host stopped it (${told === null ? "never told" : `told after ${told} ms`})`);
  if (again === false) faults.push("Continue didn't start it again");
  return faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the game joined the server it started, which runs ${wad} under the name that was typed and told the second player it was closing after ${told} ms`;
}

const joinedWithin = async (c, ms) => {
  for (const end = Date.now() + ms; Date.now() < end; await cap.sleep(500)) if ((await c.rpc("net.state", {}).catch(() => null))?.connection === "active") return true;
  return false;
};

// [MGOOOOOO] The two servers the HOST tab offers, the second in another wad.
export const PRESETS = [{ id: "zxone", name: "Room One", wad: buildWadDownloadWad }, { id: "zxtwo", name: "Room Two", wad: buildUpdatedWad }];

// [MGOOOOOO] The engine in a folder of its own with PRESETS in its catalogue and `files` beside it, linked rather than copied where that can be done.
export function engineWithPresets(engine, files) {
  const dir = tempDir("hostfromgame-"), from = path.dirname(engine);
  const parts = fs.readdirSync(from).filter((f) => /\.(pk3|wad|dll|dylib)$|\.so(\.\d+)*$/i.test(f)).map((f) => path.join(from, f));
  for (const f of [engine, ...parts, ...files]) {
    const to = path.join(dir, path.basename(f));
    if (fs.existsSync(to)) continue;
    try { fs.linkSync(fs.realpathSync(f), to); } catch { fs.copyFileSync(f, to); }
  }
  for (const { id, name, wad } of PRESETS) {
    const lump = wad(), folder = path.join(dir, "catalogue", id), file = `${id}.wad`;
    fs.mkdirSync(folder, { recursive: true });
    fs.writeFileSync(path.join(dir, file), lump);
    fs.writeFileSync(path.join(folder, "server.cfg"), "");
    fs.writeFileSync(path.join(folder, "addon.json"), JSON.stringify({ name, summary: "A room.", iwad: "freedoom2.wad", kind: "pve", gamemode: "cooperative", map: "MAP01",
      files: [{ name: file, md5: crypto.createHash("md5").update(lump).digest("hex") }] }));
  }
  return path.join(dir, path.basename(engine));
}

// [MGOOOOOO] How long the game is watched after the button, in which a server that comes back has pulled its host onto it.
export const WATCHED_MS = 8000;

// [MGOOOOOO] The verdict on a button, from how many servers the game started in all, whether it is on one, whether its own still holds its port, and whether the server it went to has it.
export function judgeButton(label, { button, ready, starts, connected, held, there }, want) {
  if (!ready) return `FAIL ${label}: the game never got as far as ${button}`;
  const faults = [];
  if (starts !== want.starts) faults.push(`the game started ${starts} servers, not ${want.starts}`);
  if (connected !== want.connected) faults.push(connected ? "it is back on a server" : "it is on no server");
  if (held !== want.held) faults.push(held ? "its own server still runs" : "its own server is gone");
  if (there !== want.there) faults.push(there ? "it is on the other server" : "it isn't on the server it asked for");
  const place = there ? "the server it asked for" : connected ? "its new server" : "no server";
  return faults.length ? `FAIL ${label}: after ${button} ${faults.join("; ")}` : `PASS ${label}: ${button} left the game on ${place}, with ${starts} started in all`;
}

const press = async (c, words) => { const { x, y } = labelSpot((await readMenu(c)).texts, words); await click(c, x, y); await cap.sleep(600); };
const until = async (is, ms) => { for (const end = Date.now() + ms; Date.now() < end; await cap.sleep(250)) if (await is()) return true; return false; };

// [MGOOOOOO] What each button is, by the names and keys a player presses, once the game is on the server it started.
const BUTTONS = {
  "STOP SERVER": async (c) => { await press(c, "HOST"); await press(c, "STOP SERVER"); },
  "SWITCH TO THIS": async (c) => { await press(c, "HOST"); await press(c, PRESETS[1].name); await press(c, "SWITCH TO THIS"); },
  "Disconnect": async (c) => { await cap.send(c, "fua_continue"); },
  "JOIN on another server": async (c, elsewhere) => {
    await c.rpc("browser.add", { address: elsewhere });
    await until(async () => (await readMenu(c)).texts.some((t) => t.text.trim() === ELSEWHERE), 8000);
    await press(c, ELSEWHERE);
    await press(c, "JOIN");
    await typeText(c, "j");
  },
};
export const ELSEWHERE = "Somewhere else";

async function judgeButtons(set, label, { wadPath, config }) {
  const port = set.gamePort + 24, button = config.button, files = set.files;
  set.files = [];
  const engine = engineWithPresets(set.server.inst.engine, [wadPath, set.iwad]);
  // [MGOOOOOO] For this network alone, as a public server asks the router for its port.
  const { c } = await addOffline(set, { cvars: { cl_fua_hostport: port, cl_fua_hostpublic: 0 } }, { launch: (o) => launchInstance({ ...o, engine }) });
  set.files = files;
  await cap.waitInLevel(c);
  const heard = cap.listen(c), times = (line) => heard.text().split("\n").filter((l) => l.startsWith(line)).length;
  const open = () => cap.exec(c, "openmenu ZA_Browser", { quietMs: 600 }), admin = "You are the administrator of this server";
  await open();
  await press(c, "HOST");
  await press(c, "PLAY NOW!");
  const got = { button, ready: await until(() => times(admin) === 1, 45000) };
  if (got.ready) {
    await cap.waitInLevel(c);
    await open();
    await BUTTONS[button](c, `127.0.0.1:${set.gamePort}`);
    if (config.want.connected) await until(() => (config.want.there ? times("Connecting to") : times(admin)) > 1, 45000);
    await cap.sleep(WATCHED_MS);
    got.starts = times("hosting: -iwad");
    got.connected = await joinedWithin(c, 1);
    got.held = !(await udpPortFree(port));
    got.there = (await set.server.c.rpc("net.clients", {})).connected > 0;
    if (process.env.ZX_CHANGES_LOG) console.log(heard.text().split("\n").filter((l) => !/^(text|msg|\S+hud) /.test(l)).slice(-(Number(process.env.ZX_CHANGES_LOG) || 60)).join("\n"));
  }
  const line = judgeButton(label, got, config.want);
  return { line, failed: line.startsWith("FAIL") ? 1 : 0 };
}

export async function judgeNetplay(set, label, { wadPath, config }) {
  if (config.button) return judgeButtons(set, label, { wadPath, config });
  const port = set.gamePort + 24, address = `127.0.0.1:${port}`, wad = path.basename(wadPath);
  // [MGOOOOOO] From the engine's folder, where the game starts, as a batch file beside it names a mod.
  const relative = slashed(path.relative(path.dirname(set.server.inst.engine), wadPath));
  const files = set.files;
  set.files = [];
  const start = (useip = "127.0.0.1") => addOffline(set, { args: ["-file", relative, "+map", "MAP01"] },
    { launch: (o) => launchInstance({ ...o, extraArgs: o.extraArgs.map((a, i, all) => (all[i - 1] === "-useip" ? useip : a)) }) });
  const [host, guest] = [await start(config.useip), await start()];
  set.files = files;
  await cap.waitInLevel(host.c);
  await cap.exec(host.c, `fua_hostmap MAP01 name "${TYPED}" port ${port}`, { quietMs: 800 });
  const connected = await joinedWithin(host.c, 45000);
  const log = readEngineLog(host.inst);
  const got = { connected, wad, said: log.split("\n").filter((l) => /could not|can't|authentic|error/i.test(l)).pop()?.trim() };
  if (connected) {
    await cap.waitInLevel(host.c);
    await host.c.rpc("browser.add", { address });
    await cap.sleep(1500);
    got.name = ((await host.c.rpc("browser.list", {}))?.servers || []).find((s) => s.address === address)?.name;
    // [MGOOOOOO] The server writes its start into the same log, having been started with this launch's settings.
    got.admin = /You are the administrator of this server/.test(readEngineLog(host.inst));
    got.held = log.split("\n").some((l) => /^\s*adding /.test(l) && l.includes(`/${wad}`) && !l.includes("../"));
    await cap.send(guest.c, `connect ${address}`);
    got.joined = await joinedWithin(guest.c, 30000);
    got.told = null;
    if (got.joined) {
      await cap.waitInLevel(guest.c);
      const heard = () => /server is shutting down/i.test(readEngineLog(guest.inst));
      const t0 = Date.now();
      await cap.send(host.c, config.leave).catch(() => {});
      while (got.told === null && Date.now() - t0 < 12000) { await cap.sleep(100); if (heard()) got.told = Date.now() - t0; }
      if (config.again) {
        await cap.sleep(3000);
        const starts = () => readEngineLog(host.inst).split("\n").filter((l) => l.startsWith("You are the administrator of this server")).length, before = starts();
        await cap.send(host.c, "fua_continue").catch(() => {});
        got.again = await until(() => starts() > before, 45000);
      }
      if (process.env.ZX_CHANGES_LOG) console.log(readEngineLog(guest.inst).split("\n").slice(-12).join("\n"), JSON.stringify(await guest.c.rpc("net.state", {}).catch((e) => String(e))));
    }
  }
  const line = judgeHosted(label, got);
  return { line, failed: line.startsWith("FAIL") ? 1 : 0 };
}

// [MGOOOOOO] How the host goes: a game that closes can't look on as its server ends, so it waits for that.
// [MGOOOOOO] "address" writes the loopback address the short way, which the server binds and a client on it reads as 127.0.0.1.
// [MGOOOOOO] The other server answers late, so the goodbye of the one that was stopped comes before it does.
export const CONFIGS = [{ name: "host", players: 0, leave: "disconnect", again: true }, { name: "quit", players: 0, leave: "quit" }, { name: "address", players: 0, leave: "disconnect", useip: "127.1" },
  { name: "stop", players: 0, button: "STOP SERVER", want: { starts: 1, connected: false, held: false, there: false } },
  { name: "switch", players: 0, button: "SWITCH TO THIS", want: { starts: 2, connected: true, held: true, there: false } },
  { name: "again", players: 0, button: "Disconnect", want: { starts: 2, connected: true, held: true, there: false } },
  { name: "elsewhere", players: 0, button: "JOIN on another server", serverCvars: { sv_hostname: ELSEWHERE, fua_net_fakeping: 600 }, want: { starts: 1, connected: true, held: false, there: true } }];

runScenarioIfMain(import.meta.url, () => ({ name: "hostfromgame", wad: buildWadDownloadWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
