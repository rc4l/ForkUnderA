// [rc4l] GLDEFS skybox parity with UZDoom: six-face, wrapped and fliptop boxes as the level's sky and given by a 271-style transfer line, each of seven views held to UZDoom's by its mean and worst-block pixel difference.

// usage: node uzdoom/skyboxparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan] [--only SKY01,SKT02] [--keep]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawn, spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG } from "../src/pngcore.mjs";

const CLI = fileURLToPath(new URL("../src/cli.mjs", import.meta.url));
const ROOT = fileURLToPath(new URL("../../../", import.meta.url));

// [rc4l] [yaw, pitch] in turns, negative pitch up: the horizon, 30, 60 and 86 degrees up, a corner, the far wall and a little down.
export const VIEWS = [[0, 0], [0, -0.083], [0, -0.167], [0, -0.24], [0.125, -0.1], [0.5, -0.05], [0.25, 0.04]];
// [rc4l] Each view is held this many tics and taken this many tics into its hold.
export const HOLD = 70, AT = 35;
export const BOXES = ["ZXBOX6", "ZXBOX3", "ZXBOXF"];
const FACE = { N: [200, 40, 40], E: [40, 200, 40], S: [40, 40, 200], W: [200, 200, 40], T: [200, 40, 200], B: [40, 200, 200] };
// [rc4l] A mean difference both engines' filtering and edge rounding stay under (measured 0.0 to 1.8), far below a wrong box's.
export const TOLERANCE = 6;
// [rc4l] The worst 32-pixel block's mean difference, measured 0 to 6, which a square of another sky through a gap overhead takes to 117.
export const BLOCK_TOLERANCE = 30;
const BLOCK = 32;

// [rc4l] Each map: SKYnn shows box n as the level's sky over a ring, SKTnn gives box n to a closed room by a transfer line under FreeDoom's SKY1.
export const MAPS = [...BOXES.map((sky, i) => ({ map: `SKY0${i + 1}`, sky })), ...BOXES.map((sky, i) => ({ map: `SKT0${i + 1}`, sky, transfer: true }))];

// [rc4l] A face: its colour (several side by side for a wrapped face), a darker grid every 16 pixels and a white square at its top left, so a turned or flipped face shows.
export function facePng(w, h, colours) {
  const buf = Buffer.alloc(w * h * 3);
  const part = w / colours.length;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const c = colours[Math.floor(x / part)], lx = x % part;
    const v = lx < 20 && y < 20 ? [255, 255, 255] : lx % 16 === 0 || y % 16 === 0 ? c.map((k) => k >> 1) : c;
    buf.set(v, (y * w + x) * 3);
  }
  return encodePNG(w, h, buf);
}

// [rc4l] The ACS that turns the player through VIEWS, one per HOLD tics, since a launch costs more than a view.
export function viewScript() {
  return `#include "zcommon.acs"
int ang[${VIEWS.length}] = { ${VIEWS.map((v) => v[0].toFixed(4)).join(", ")} };
int pit[${VIEWS.length}] = { ${VIEWS.map((v) => v[1].toFixed(4)).join(", ")} };
script 1 ENTER
{
  for (int i = 0; i < ${VIEWS.length}; i++)
  {
    SetActorAngle(0, ang[i]);
    SetActorPitch(0, pit[i]);
    Delay(${HOLD});
  }
}
`;
}

// [rc4l] One map: the level's sky over a ring whose low sky ceiling leaves the horizon open, or a closed room whose own walls carry the sky a transfer line (Static_Init tag, 255, 0) gives it, since sky is cut out by walls.
export function skyMap(transfer, sky) {
  const m = new UdmfMap();
  const flat = { heightfloor: 0, texturefloor: "FLOOR0_1", textureceiling: "F_SKY1", lightlevel: 192 };
  if (transfer) {
    m.room(-4096, -4096, 4096, 4096, { ...flat, heightceiling: 128, id: 5 },
      (e) => ({ side: { texturemiddle: "STARTAN2", ...(e === "north" ? { texturetop: sky } : {}) }, line: e === "north" ? { special: 190, arg0: 5, arg1: 255, arg2: 0 } : {} }));
  } else {
    const ring = m.room(-8192, -8192, 8192, 8192, { ...flat, heightceiling: 8 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
    m.block(-4096, -4096, 4096, 4096, { ...flat, heightceiling: 2048 }, ring);
  }
  m.thing({ x: 0, y: 0, angle: 0, type: 1 });
  return m;
}

export function buildSkyboxPk3(behavior) {
  const files = MAPS.map(({ map, sky, transfer }) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, skyMap(transfer, sky), { behavior })) }));
  files.push({ name: "mapinfo.txt", data: MAPS.map((m) => `map ${m.map} "${m.sky}"\n{\n\tsky1 = "${m.transfer ? "SKY1" : m.sky}", 0\n\tnointermission\n}\n`).join("\n") });
  for (const [k, c] of Object.entries(FACE)) files.push({ name: `textures/ZXF${k}.png`, data: facePng(128, 128, [c]) });
  files.push({ name: "textures/ZXFWRAP.png", data: facePng(512, 128, [FACE.N, FACE.E, FACE.S, FACE.W]) });
  files.push({ name: "gldefs.txt", data: ["Skybox ZXBOX6 { ZXFN ZXFE ZXFS ZXFW ZXFT ZXFB }", "Skybox ZXBOX3 { ZXFWRAP ZXFT ZXFB }",
    "Skybox ZXBOXF fliptop { ZXFN ZXFE ZXFS ZXFW ZXFT ZXFB }", ""].join("\n") });
  return pk3(files);
}

// [rc4l] The mean absolute difference of two same-sized pictures' colour channels, or NaN when their sizes differ.
export function meanDifference(a, b) {
  if (a.w !== b.w || a.h !== b.h) return NaN;
  let s = 0;
  const n = a.w * a.h;
  for (let i = 0; i < n; i++) for (let k = 0; k < 3; k++) s += Math.abs(a.data[i * a.channels + k] - b.data[i * b.channels + k]);
  return s / (n * 3);
}

// [rc4l] The largest mean difference of any BLOCK by BLOCK square of two same-sized pictures, which a small wrong patch raises where the whole picture's mean barely moves.
export function worstBlock(a, b) {
  let worst = 0;
  for (let by = 0; by + BLOCK <= a.h; by += BLOCK) for (let bx = 0; bx + BLOCK <= a.w; bx += BLOCK) {
    let s = 0;
    for (let y = by; y < by + BLOCK; y++) for (let x = bx; x < bx + BLOCK; x++) {
      const i = y * a.w + x;
      for (let k = 0; k < 3; k++) s += Math.abs(a.data[i * a.channels + k] - b.data[i * b.channels + k]);
    }
    worst = Math.max(worst, s / (BLOCK * BLOCK * 3));
  }
  return worst;
}

// [rc4l] Each view whose mean or worst block differs from UZDoom's past its tolerance, or whose picture is another size, as a fault line.
export function judgeViews(map, views, tol = TOLERANCE, blockTol = BLOCK_TOLERANCE) {
  return views.flatMap(({ mean, block }, v) => {
    if (!Number.isFinite(mean)) return [`${map} view ${v} differs by a picture size`];
    if (mean > tol) return [`${map} view ${v} differs by ${mean.toFixed(1)}`];
    return block > blockTol ? [`${map} view ${v} has a block differing by ${block.toFixed(0)}`] : [];
  });
}

// [rc4l] UZDoom's picture of every view of `map`, one launch: the chain takes a screenshot each hold.
async function uzdoomViews(file, map, dir, backend) {
  const { runUzdoom, uzdoomEntered, MATCHED_FRAMING, MATCHED_LIGHTING } = await import("../src/uzdoom.mjs");
  const { uzdoomExtra } = await import("./shots.mjs");
  const chain = [`wait ${AT}`, ...VIEWS.flatMap((_, i) => (i ? [`wait ${HOLD}`, "screenshot"] : ["screenshot"])), "wait 35", "quit"].join(";");
  const log = runUzdoom({ pk3: file, map, dir, chain, backend, extra: uzdoomExtra({ ...MATCHED_FRAMING, ...MATCHED_LIGHTING.uzdoom }), tries: 1, timeoutMs: 120000 });
  if (!uzdoomEntered(log, map)) throw new Error(`UZDoom never entered ${map} (${dir})`);
  const shots = fs.readdirSync(dir, { recursive: true }).filter((f) => String(f).endsWith(".png")).sort().map((f) => path.join(dir, String(f)));
  if (shots.length !== VIEWS.length) throw new Error(`UZDoom took ${shots.length} pictures of ${map}, not ${VIEWS.length} (${dir})`);
  return shots;
}

// [rc4l] Our picture of every view of `map` on `api`: the sim paused and stepped to each view's tic, then the backend's own capture.
async function ourViews(file, map, dir, { port, api }) {
  const { FREEDOOM2 } = await import("../src/template.mjs");
  const { attach } = await import("../src/session.mjs");
  const { PARITY_SIZE, MATCHED_FRAMING, MATCHED_LIGHTING } = await import("../src/uzdoom.mjs");
  const { oursCvarList } = await import("./shots.mjs");
  fs.mkdirSync(dir, { recursive: true });
  const launcher = spawn("node", [CLI, "launch", "--port", String(port), "--map", map, "--no-focus", "--iwad", FREEDOOM2, "--file", file,
    "--res", `${PARITY_SIZE.width}x${PARITY_SIZE.height}`, "--cvar", oursCvarList({ ...MATCHED_FRAMING, ...MATCHED_LIGHTING.ours }), "--arg", `-${api}`],
    { cwd: ROOT, env: { ...process.env, FUACTL_NO_FOCUS: "1" } });
  const token = await new Promise((resolve, reject) => {
    let said = "";
    const timer = setTimeout(() => reject(new Error(`our launch never said its token:\n${said}`)), 90000);
    launcher.stdout.on("data", (d) => { said += d; const m = /token=([0-9a-f]+)/.exec(said); if (m) { clearTimeout(timer); resolve(m[1]); } });
    launcher.on("exit", () => { clearTimeout(timer); reject(new Error(`our launch ended:\n${said}`)); });
  });
  const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
  let c = null;
  try {
    // [rc4l] The launch says its token before the engine's bridge listens, so this retries until it does.
    c = await attach({ port, token });
    let tic;
    for (let i = 0; i < 600; i++) { tic = await c.rpc("sim.tic", {}); if (tic.inlevel && tic.map === map) break; await sleep(50); }
    await c.rpc("sim.pause", { on: true });
    const shots = [];
    for (let v = 0; v < VIEWS.length; v++) {
      tic = await c.rpc("sim.tic", {});
      const want = v * HOLD + AT;
      if (tic.leveltime < want) { const done = c.waitEvent("stepped", 30000).catch(() => null); await c.rpc("sim.step", { tics: want - tic.leveltime }); await done; }
      await sleep(300);
      const shot = path.join(dir, `v${v}.png`).split(path.sep).join("/");
      fs.rmSync(shot, { force: true });
      await c.rpc("console.exec", { text: `fua_diligent_shot ${shot}` });
      for (let k = 0; k < 50 && !fs.existsSync(shot); k++) await sleep(100);
      if (!fs.existsSync(shot)) throw new Error(`no ${api} picture of ${map} view ${v}`);
      await sleep(200);
      shots.push(shot);
    }
    return shots;
  } finally {
    if (c) c.close();
    spawnSync("node", [CLI, "quit", "--port", String(port), "--token", token], { encoding: "utf8", cwd: ROOT });
    launcher.kill();
  }
}

async function main(args) {
  const { compileBcs, bccPaths } = await import("../src/docexamples.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const only = flag("--only");
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "skyboxparity-"));
  const file = path.join(out, "skyboxparity.pk3");
  fs.writeFileSync(file, buildSkyboxPk3(compileBcs(viewScript(), "skyview", path.join(out, "acs"), { ...bccPaths(), target: "zandronum" })));
  const backend = parityUzdoomBackend(args);
  let failed = 0;
  for (const { map, sky } of MAPS.filter((m) => !only || only.split(",").includes(m.map))) {
    const uz = await uzdoomViews(file, map, path.join(out, `uzdoom-${backend}-${map}`), backend);
    for (const api of parityApis(args)) {
      const ours = await ourViews(file, map, path.join(out, `ours-${api}-${map}`), { port, api });
      const views = ours.map((f, v) => {
        const a = decodePNG(uz[v]), b = decodePNG(f);
        const mean = meanDifference(a, b);
        return { mean, block: Number.isFinite(mean) ? worstBlock(a, b) : NaN };
      });
      const faults = judgeViews(map, views);
      console.log(`${faults.length ? "FAIL" : "PASS"} ${map} ${sky} ${api}: ${views.map((d) => `${d.mean.toFixed(1)}/${Math.round(d.block)}`).join(" ")}`);
      for (const f of faults) console.log(`  ${f}`);
      failed += faults.length ? 1 : 0;
    }
  }
  console.log(`pictures in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
