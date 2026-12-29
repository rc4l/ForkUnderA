// [Doruk-Aksoy] The commands that draw the backend's scene, run after a wait and so inside a tic, while the player turns: exit 0 when every shot wrote its own picture and reported it, no renderer seam was entered off the main thread, and a shot just before a map change or a quit still lands.
//
// usage:  node scenarios/waitedshot.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline } from "../src/template.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";
import { exited } from "../src/launch.mjs";
import { parseSeamReport } from "../src/seams.mjs";
import { decodePNG } from "../src/pngcore.mjs";
import { KEY, tap } from "./keyinput.mjs";
import * as cap from "../src/capture.mjs";

const WALLS = ["STARTAN2", "BIGDOOR2", "BRICK7", "COMPUTE2"];

// [Doruk-Aksoy] A room whose four walls differ, so a turning player's shots do too.
export function buildWaitedShotWad() {
  const m = new UdmfMap();
  let wall = 0;
  m.room(0, 0, 768, 768, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 200 },
    () => ({ side: { texturemiddle: WALLS[wall++ % WALLS.length] } }));
  m.thing({ x: 384, y: 384, angle: 0, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] Twenty shots, as many as the crash needed at most two of.
export const SHOTS = 20;
// [Doruk-Aksoy] What each other command that touches the device or a lump prints once it has run, the texture being one the map never shows so its lump is still unread.
export const OTHERS = [
  { command: "fua_dg_texalpha SW1GARG", printed: /SW1GARG: \d+x\d+, alpha/ },
  { command: "fua_dg_slots 4", printed: /slots \d+, batches \d+/ },
  { command: "fua_diligent_bench 5", printed: /Diligent: \d+ frames/ },
  { command: "fua_diligent_scale 2", printed: /Diligent scale probe: / },
  { command: "fua_dg_flushtextures", printed: /texture cache and every binding dropped/ },
  { command: "fua_diligent_scene", printed: /uploaded \d+ verts/ },
];

// [Doruk-Aksoy] Every command after a wait of its own, in one console line.
export function waitedLine(commands, tics = 3) {
  return commands.map((c) => `wait ${tics}; ${c}`).join("; ");
}

export function shotCommand(file) { return `fua_diligent_shot "${file}"`; }

// [Doruk-Aksoy] A shot's file as the judge reads it: whether it decodes, and its pixels' sum to tell pictures apart.
export function readShot(file) {
  try {
    const img = decodePNG(file);
    let sum = 0;
    for (let i = 0; i < img.data.length; i += 97) sum = (sum * 31 + img.data[i]) >>> 0;
    return { file, valid: img.w > 0 && img.h > 0, sum };
  } catch { return { file, valid: false, sum: 0 }; }
}

// [Doruk-Aksoy] What is wrong with a run: a crash first, then each shot's file and its one report, the pictures all alike, and any seam of the renderer or the archives entered by another thread.
export function judgeShots({ crashed, out, shots, seams, others = [] }) {
  if (crashed) return ["the engine crashed"];
  const faults = [];
  for (const s of shots) {
    const reports = out.split(`wrote ${s.file} (`).length - 1;
    if (!s.valid) faults.push(`${path.basename(s.file)} is not a whole picture`);
    if (reports !== 1) faults.push(`${path.basename(s.file)} was reported ${reports} times`);
  }
  if (shots.length > 1 && new Set(shots.map((s) => s.sum)).size < 2) faults.push("every shot of a turning player is the same picture");
  for (const o of others) if (!o.printed.test(out)) faults.push(`${o.command} reported nothing`);
  const refused = /FAILED: .*/.exec(out);
  if (refused) faults.push(`a command printed "${refused[0]}"`);
  if (!seams.found) faults.push("fua_seams listed nothing");
  faults.push(...seams.sites.filter((s) => /^(render|wad)\//.test(s)).map((s) => `ran off the main thread: ${s}`));
  return faults;
}

function shotFiles(tag, n) {
  const dir = os.tmpdir().replace(/\\/g, "/");
  const files = Array.from({ length: n }, (_, i) => `${dir}/fua-waitedshot-${process.pid}-${tag}-${i}.png`);
  for (const f of files) fs.rmSync(f, { force: true });
  return files;
}

// [Doruk-Aksoy] Waits for done(), or for the engine's crash file or the timeout, whichever is first.
async function settle(inst, done, timeoutMs = 20000) {
  const crash = `${inst.log}.crash`;
  for (const end = Date.now() + timeoutMs; Date.now() < end && !done() && !fs.existsSync(crash);) await cap.sleep(100);
  return fs.existsSync(crash);
}

// [Doruk-Aksoy] The shots, then the other commands, all from one line while the player turns.
async function shootWhileTurning(c, inst, tag) {
  const files = shotFiles(tag, SHOTS);
  await cap.waitTics(c, 35);
  // [Doruk-Aksoy] The report clears what it printed, so the level's start is not judged.
  await cap.exec(c, "fua_seams", { maxMs: 6000 });
  const heard = cap.listen(c);
  await cap.send(c, `+left; ${waitedLine([...files.map(shotCommand), ...OTHERS.map((o) => o.command)])}; -left`).catch(() => {});
  const crashed = await settle(inst, () => files.every((f) => heard.text().includes(`wrote ${f} (`)) && OTHERS.every((o) => o.printed.test(heard.text())));
  await cap.sleep(crashed ? 0 : 500);
  heard.off();
  const seams = parseSeamReport(crashed ? "" : await cap.exec(c, "fua_seams", { quietMs: 400, maxMs: 6000 }).catch(() => ""));
  const shots = files.map(readShot);
  for (const f of files) fs.rmSync(f, { force: true });
  return judgeShots({ crashed, out: heard.text(), shots, seams, others: OTHERS });
}

// [Doruk-Aksoy] A shot typed with no wait and one from a key, both outside a tic, which act at once; what is wrong with them.
async function shootOutsideTics(c) {
  const files = shotFiles("outside", 2);
  const heard = cap.listen(c);
  await cap.exec(c, shotCommand(files[0]), cap.SLOW_COMMAND);
  await cap.exec(c, `bind l "${shotCommand(files[1]).replace(/"/g, '\\"')}"`);
  await tap(c, KEY.l);
  for (const end = Date.now() + 5000; Date.now() < end && !heard.text().includes(`wrote ${files[1]} (`);) await cap.sleep(50);
  heard.off();
  const faults = files.flatMap((f, i) => (readShot(f).valid && heard.text().includes(`wrote ${f} (`) ? [] : [`a shot ${i ? "from a key" : "with no wait"} wrote or reported nothing`]));
  for (const f of files) fs.rmSync(f, { force: true });
  return faults;
}

// [Doruk-Aksoy] One shot and then `next` in the same tic, the shot still to land; what is wrong with it.
async function shootBefore(c, inst, next, done) {
  const [file] = shotFiles(next.split(" ")[0], 1);
  await cap.send(c, `wait 5; ${shotCommand(file)}; ${next}`).catch(() => {});
  await done();
  const crashed = fs.existsSync(`${inst.log}.crash`);
  const { valid } = readShot(file);
  fs.rmSync(file, { force: true });
  if (crashed) return [`the engine crashed on a shot before ${next}`];
  return valid ? [] : [`a shot before ${next} wrote no picture`];
}

export async function judgeLaunch(c, inst, label) {
  const faults = await shootWhileTurning(c, inst, label.replace(/\W+/g, "-"));
  if (!faults.length) faults.push(...await shootOutsideTics(c));
  if (!faults.length) faults.push(...await shootBefore(c, inst, "map MAP01", async () => { await cap.sleep(1500); await cap.waitInLevel(c); await cap.waitTics(c, 35); }));
  if (!faults.length) faults.push(...await shootBefore(c, inst, "quit", async () => { if (!await exited(inst.proc, 15000)) throw new Error("quit after a shot left the engine running"); }));
  return result(label, faults, `${SHOTS} waited shots, ${OTHERS.length} other commands ran on the main thread, a shot with no wait and one from a key still act, and a shot before a map change and a quit landed`);
}

export async function judgeNetplay(set, label) {
  const client = set.clients[0];
  await cap.waitTics(set.server.c, 35);
  return result(label, await shootWhileTurning(client.c, client.inst, "client"), `${SHOTS} waited shots and the other commands ran on a client's main thread`);
}

// [Doruk-Aksoy] Tics on the game thread, and inline, where the commands act at once.
export const SIDES = [{ name: "vk" }, { name: "inline", cvars: { fua_gamethread: 0 } }];
export const CONFIGS = onSnapshots([{ name: "lan", players: 1 }]);

runScenarioIfMain(import.meta.url, () => ({ name: "waitedshot", wad: buildWaitedShotWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch, configs: CONFIGS, judgeNetplay }), compareOfflineAndOnline);
