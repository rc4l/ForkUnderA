// [Doruk-Aksoy] Two maps of one hub, each with a GLDEFS shader of its own, the second with hundreds of sectors, gone between and back twice, then a crowd summoned that grows the level's buffers mid-level:
// exit 0 when the first map looks as it first did on each return, no pipeline is made once both maps were seen, the growth replaced buffers without making pipelines, and no binding held a stale level buffer.
//
// usage:  node scenarios/hubreturn.mjs [port], or fuactl scenarios hubreturn [--opengl]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, grab, assertLaunchMode, sideApi, sideApiArgs } from "../src/template.mjs";
import { launchMode } from "../src/play.mjs";
import { worstBlock, PICTURE_CEILING } from "./netonetime.mjs";

export const CVARS = { vid_maxfps: 0, vid_vsync: 0, i_pauseinbackground: 0, fua_render_in_background: 1, snd_sfxvolume: 0, snd_musicvolume: 0,
  show_messages: 0, r_drawplayersprites: 0, fua_dg_check_level_bindings: 1 };

// [Doruk-Aksoy] One shader a map, neither reading the clock, so a picture taken on a return is the first one.
const GLDEFS = `HardwareShader Texture "STARTAN2"
{
\tShader "shaders/red.fp"
}
HardwareShader Texture "BRICK1"
{
\tShader "shaders/green.fp"
}
`;
const shader = (rgb) => `vec4 ProcessTexel()
{
\tvec4 t = getTexel(vTexCoord.st);
\treturn vec4(${rgb}, t.a);
}
`;

// [Doruk-Aksoy] A hub of the two maps, so a return finds the map as it was left.
const MAPINFO = `cluster 1 { hub }
map MAP01 "Hub A" { cluster = 1 }
map MAP02 "Hub B" { cluster = 1 }
`;

// [Doruk-Aksoy] Summoned mid-level, since things the map starts with size the buffers at its first frame, and past the 4096 dynamic pieces a level's piece buffer always holds (kDynamicRecordsAtLeast).
export const CROWD = 6000;
// [Doruk-Aksoy] The console lines that summon `n` health bonuses, `per` to a line.
export function crowdLines(n = CROWD, per = 100) {
  const lines = [];
  for (let done = 0; done < n; done += per) lines.push(Array(Math.min(per, n - done)).fill("summon HealthBonus").join(";"));
  return lines;
}

// [Doruk-Aksoy] Each line summoned from its own spot across the far room, ten to a row, since thousands of things on one spot each check every other there and a tic takes seconds.
export function crowdSteps(n = CROWD, per = 100) {
  return crowdLines(n, per).map((line, i) => ({ at: { x: 2620 + (i % 10) * 96, y: 400 + Math.floor(i / 10) * 220, z: 0, angle: 90, pitch: 0 }, line }));
}
// [Doruk-Aksoy] Where the first map is judged from, its red wall ahead, and where its crowd is summoned, a far room the start never sees.
export const LOOK = { x: 256, y: 128, z: 0, angle: 90, pitch: 0 };
export const CROWD_LOOK = { x: 3072, y: 128, z: 0, angle: 90, pitch: 0 };
// [Doruk-Aksoy] The second map's sectors, past what the first map's sector lights hold, so loading it replaces that buffer.
export const SECTORS_B = 400;

export function buildHubReturnPk3() {
  const a = new UdmfMap();
  const room = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  a.room(0, 0, 512, 512, room, (edge) => ({ side: { texturemiddle: edge === "north" ? "STARTAN2" : "COMPBLUE" } }));
  a.room(2560, 0, 3584, 2048, room, () => ({ side: { texturemiddle: "STONE2" } }));
  a.thing({ x: 256, y: 128, angle: 90, type: 1 });
  const b = new UdmfMap();
  const outer = b.room(0, 0, 2048, 2048, room, () => ({ side: { texturemiddle: "BRICK1" } }));
  for (let i = 0; i < SECTORS_B; i++) {
    const x = 64 + (i % 20) * 96, y = 256 + Math.floor(i / 20) * 88;
    b.block(x, y, x + 48, y + 48, { ...room, heightfloor: 8, lightlevel: 128 + (i % 8) * 16 }, outer);
  }
  b.thing({ x: 1024, y: 64, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", a)) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", b)) },
    { name: "mapinfo.txt", data: MAPINFO },
    { name: "gldefs.txt", data: GLDEFS },
    { name: "shaders/red.fp", data: shader("t.r, 0.0, 0.0") },
    { name: "shaders/green.fp", data: shader("0.0, t.g, 0.0") },
  ]);
}

// [Doruk-Aksoy] The verdict over what was read: each return's picture against the first, the pipelines made at each step, the buffers the growth replaced and the stale bindings found.
export function judgeHubReturn({ returns, made, replaced, stale }) {
  const lines = [];
  let failed = 0;
  const say = (ok, line) => { lines.push(`${ok ? "PASS" : "FAIL"} ${line}`); if (!ok) failed++; };
  returns.forEach((r, i) => say(r.worst <= PICTURE_CEILING, `return ${i + 1}: the first map drawn ${r.worst <= PICTURE_CEILING ? "as" : "otherwise than"} at first (worst block ${r.worst.toFixed(1)})`));
  say(made.returns === 0, `${made.returns} pipelines made going back and forth once both maps were seen (${made.first} on the first round)`);
  say(replaced > 0, `the summoned crowd replaced ${replaced} level buffers mid-level`);
  say(made.growth === 0, `${made.growth} pipelines made by that growth`);
  say(stale === 0, `${stale} bindings committed holding a stale level buffer`);
  return { lines, failed };
}

export async function runHubReturn({ port, engine, outDir, api = "vulkan", apiArgs = [] }) {
  const { launchInstance, stopInstance, resolveEngine, slashed } = await import("../src/launch.mjs");
  const { attach } = await import("../src/session.mjs");
  const cap = await import("../src/capture.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");
  const { parseConsoleJson } = await import("../src/telemetry.mjs");
  const pk3Path = path.join(outDir, "hubreturn.pk3");
  fs.writeFileSync(pk3Path, buildHubReturnPk3());
  const exe = slashed(engine || resolveEngine());
  const inst = await launchInstance({ port, engine, map: "MAP01", iwad: FREEDOOM2, focus: false, cvars: CVARS, extraArgs: [...apiArgs, "-file", pk3Path] });
  const c = await attach(inst);
  const gauge = async (name) => (parseConsoleJson(await cap.exec(c, `fua_stats json ${name}`, cap.SLOW_COMMAND)).find((r) => r.name === name) || {}).last ?? NaN;
  const go = async (map) => { await cap.exec(c, `changemap ${map}`, cap.SLOW_COMMAND); await cap.waitInLevel(c); await cap.waitTics(c, 35); };
  const look = async (tag) => decodePNG(await grab(c, exe, `hubreturn_${api}_${tag}`, LOOK, {}));
  try {
    await cap.waitInLevel(c);
    await assertLaunchMode(c, api, launchMode({ api }));
    await cap.exec(c, "god", { quietMs: 100 });
    await cap.waitTics(c, 35);
    const first = await look("first");
    await go("MAP02");
    await go("MAP01");
    const afterRound = await gauge("gpu/made/pipelines");
    const returns = [{ worst: worstBlock(first, await look("return1")).d }];
    await go("MAP02");
    await go("MAP01");
    returns.push({ worst: worstBlock(first, await look("return2")).d });
    const afterReturns = await gauge("gpu/made/pipelines");
    const replacedBefore = await gauge("gpu/level_buffers_replaced");
    for (const step of crowdSteps()) { await c.rpc("player.setpos", step.at); await cap.exec(c, step.line, { quietMs: 100 }); }
    await grab(c, exe, `hubreturn_${api}_crowd`, CROWD_LOOK, {});
    await cap.waitTics(c, 35);
    const afterGrowth = await gauge("gpu/made/pipelines");
    const replaced = (await gauge("gpu/level_buffers_replaced")) - replacedBefore;
    const stale = await gauge("gpu/stale_level_bindings");
    return judgeHubReturn({ returns, made: { first: afterRound, returns: afterReturns - afterRound, growth: afterGrowth - afterReturns }, replaced, stale });
  } finally {
    c.close();
    await stopInstance(inst);
  }
}

// [Doruk-Aksoy] Run by `fuactl scenarios hubreturn` on the API its side asks for, or directly, each run's pictures kept in a temp folder named in its last line.
export async function compareHubReturn(opts = {}) {
  const outDir = fs.mkdtempSync(path.join(os.tmpdir(), "hubreturn-"));
  const r = await runHubReturn({ port: opts.port ?? 7796, engine: process.env.FUACTL_ENGINE, outDir, api: sideApi(opts), apiArgs: sideApiArgs(opts) });
  return { lines: [...r.lines, `pictures in ${outDir}`], failed: r.failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "hubreturn" }), compareHubReturn);
