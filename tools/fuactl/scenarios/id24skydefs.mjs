// [Doruk-Aksoy] ID24's SKYDEFS (features/id24-skydefs) in a Doom-format map, ours only since UZDoom has none: exit 0 when the level's sky takes its entry's mid, scales
// and scroll, a mapped flat turns sky and shows its mapping's fire sky, an MBF transfer line's sky gets its entry's foreground, the fire steps in its palette
// and burns on a wall naming its texture, offline and on every client of a server and a late joiner. The build before reads no SKYDEFS.
//
// usage:  node scenarios/id24skydefs.mjs
import { UdmfMap, wad, doomMapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { resolveEngine } from "../src/launch.mjs";
import { decodePNG } from "../src/pngcore.mjs";
import { addPlayerStarts, result, who } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import * as ui from "../src/ui.mjs";

const ROOM = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const MAPPED_FLAT = "FLOOR7_1";
const TRANSFER_TAG = 30;

// [Doruk-Aksoy] Legacy of Rust's SKYX4 palette, so the fire burns in the colours id gave it.
export const FIRE_PALETTE = [0, 47, 191, 187, 235, 234, 232, 167, 166, 165, 223, 221, 220, 219, 217, 216, 215, 214, 213, 164, 163, 162, 161, 160, 231, 230, 229, 228, 227, 226, 225, 224];

const layer = (name, mid = 100, scrollx = 0, scalex = 1, scaley = 1) => ({ name, mid, scrollx, scrolly: 0, scalex, scaley });

// [Doruk-Aksoy] SKY1 (the level's) raised, stretched and scrolling; SKY2 a fire; SKY3 under SKY2 as its foreground; FLOOR7_1 drawn as SKY2.
export const SKYDEFS = {
  type: "skydefs",
  version: "1.0.0",
  metadata: {},
  data: {
    skies: [
      { type: 0, ...layer("SKY1", 120, 64, 2, 0.5), fire: null, foregroundtex: null },
      { type: 1, ...layer("SKY2"), fire: { updatetime: 0.05715, palette: FIRE_PALETTE }, foregroundtex: null },
      { type: 2, ...layer("SKY3"), fire: null, foregroundtex: layer("SKY2", 90, 32) },
    ],
    flatmapping: [{ flat: MAPPED_FLAT, sky: "SKY2" }],
  },
};

// [Doruk-Aksoy] What each probed sky shows: the level's, the mapped flat's sector and the transfer line's sector, each layer's texture, raise, scales and wrap, and whether its turn moves.
export const LOOKS = [
  { name: "the level's sky", sector: () => -1, first: { tex: "SKY1", y: 20, xs: 0.5, ys: 2, wrap: 0, turns: true }, second: { tex: "-" } },
  { name: "the mapped flat's sky", sector: (m) => m.mapped, first: { tex: "SKY2", y: 0, xs: 1, ys: 1, wrap: 0, turns: false }, second: { tex: "-" } },
  { name: "the transfer line's sky", sector: (m) => m.transfer, first: { tex: "SKY3", y: 0, xs: 1, ys: 1, wrap: 0, turns: false },
    second: { tex: "SKY2", y: -10, xs: 1, ys: 1, wrap: 0, turns: true } },
];

// [Doruk-Aksoy] A room walled in SKY2 the player faces from close by, a block whose ceiling is the mapped flat, and a sky block an MBF 271 line gives SKY3.
export function buildMap() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 1024, ROOM, () => ({ side: { texturemiddle: "SKY2" } }));
  m.mapped = m.block(128, 128, 384, 384, { ...ROOM, textureceiling: MAPPED_FLAT }, room);
  m.transfer = m.block(640, 128, 896, 384, { ...ROOM, textureceiling: "F_SKY1", id: TRANSFER_TAG }, room);
  m.opening(448, 448, 576, 448, room, room, { texturetop: "SKY3" }, {}, { special: 271, tag: TRANSFER_TAG });
  m.thing({ x: 512, y: 960, angle: 90, type: 1 });
  addPlayerStarts(m, [[448, 960], [576, 960], [640, 960]]);
  return m;
}

export function buildWad(map = buildMap()) {
  return wad([...doomMapLumps("MAP01", map), { name: "SKYDEFS", data: Buffer.from(JSON.stringify(SKYDEFS, null, 2)) }]);
}

// [Doruk-Aksoy] fua_skylook's line read back: each layer's texture, turn, raise, scales and wrap.
export function parseSkyLook(text) {
  const m = /skylook (-?\d+): (\S+) x (-?[\d.]+) y (-?[\d.]+) xs (-?[\d.]+) ys (-?[\d.]+) wrap (\d) \| (\S+) x (-?[\d.]+) y (-?[\d.]+) xs (-?[\d.]+) ys (-?[\d.]+) wrap (\d)/.exec(String(text));
  if (!m) return null;
  const layerOf = (i) => ({ tex: m[i], x: Number(m[i + 1]), y: Number(m[i + 2]), xs: Number(m[i + 3]), ys: Number(m[i + 4]), wrap: Number(m[i + 5]) });
  return { sector: Number(m[1]), first: layerOf(2), second: layerOf(8) };
}

// [Doruk-Aksoy] fua_skyfires' lines read back by texture.
export function parseSkyFires(text) {
  const fires = {};
  for (const m of String(text).matchAll(/skyfire (\S+): (\d+)x(\d+) steps (\d+) hash ([0-9a-f]+) stray (\d+)/g))
    fires[m[1]] = { w: Number(m[2]), h: Number(m[3]), steps: Number(m[4]), hash: m[5], stray: Number(m[6]) };
  const at = /skyfires: \d+ at tic (-?\d+)/.exec(String(text));
  fires.tic = at ? Number(at[1]) : null;
  return fires;
}

const near = (a, b) => typeof a === "number" && Math.abs(a - b) <= 0.01;

// [Doruk-Aksoy] What a pair of a probe's reads, a second apart, get wrong of what it should show.
export function judgeLook(probe, before, after) {
  if (!before || !after) return [`${probe.name}: fua_skylook gave nothing`];
  return ["first", "second"].flatMap((k) => {
    const want = probe[k], [a, b] = [before[k], after[k]];
    const faults = [];
    if (a.tex !== want.tex) return [`${probe.name}'s ${k} layer shows ${a.tex}, not ${want.tex}`];
    if (want.tex === "-") return [];
    for (const f of ["y", "xs", "ys", "wrap"]) if (!near(a[f], want[f])) faults.push(`${probe.name}'s ${k} layer has ${f} ${a[f]}, not ${want[f]}`);
    if (want.turns === (a.x === b.x)) faults.push(`${probe.name}'s ${k} layer ${want.turns ? "stands still" : "turns"} (${a.x} then ${b.x})`);
    return faults;
  });
}

// [Doruk-Aksoy] What two fua_skyfires reads get wrong: SKY2 burning, a step each 2 tics of the clock the fires stepped by, its pixels changing and all in its palette.
export function judgeFires(before, after) {
  const [a, b] = [before?.SKY2, after?.SKY2];
  if (!a || !b) return ["SKY2 has no fire"];
  const faults = [];
  const tics = after.tic - before.tic, steps = b.steps - a.steps, want = tics / 2;
  if (!(tics > 0) || Math.abs(steps - want) > 1) faults.push(`SKY2's fire stepped ${steps} times in ${tics} tics, not ${want}`);
  if (a.hash === b.hash) faults.push("SKY2's fire did not change");
  if (b.stray !== 0) faults.push(`SKY2's fire has ${b.stray} pixels outside its palette`);
  if (b.w !== 256 || b.h !== 128) faults.push(`SKY2's fire is ${b.w}x${b.h}, not SKY2's 256x128`);
  return faults;
}

// [Doruk-Aksoy] Of the middle of two pictures, the share differing by more than 24 in any channel (a burning wall moves, a still one does not) and of those the share whose red is at least its blue, as every colour of the fire's palette has it.
export function fireChange(a, b) {
  if (!a || !b || a.w !== b.w || a.h !== b.h) return { moved: 0, warm: 0 };
  let changed = 0, warm = 0, total = 0;
  for (let y = Math.floor(a.h * 0.3); y < Math.floor(a.h * 0.7); y++) {
    for (let x = Math.floor(a.w * 0.3); x < Math.floor(a.w * 0.7); x++) {
      const i = (y * a.w + x) * a.channels;
      total++;
      if (![0, 1, 2].some((k) => Math.abs(a.data[i + k] - b.data[i + k]) > 24)) continue;
      changed++;
      if (b.data[i] >= b.data[i + 2]) warm++;
    }
  }
  return { moved: total ? changed / total : 0, warm: changed ? warm / changed : 0 };
}

// [Doruk-Aksoy] What a machine's sector rows get wrong of the mapped flat's sector: its ceiling sky, its floor left as it was.
export function judgeMappedSector(rows, map) {
  const r = (rows || []).find((s) => s.i === map.mapped);
  if (!r) return ["the mapped flat's sector was not read"];
  const faults = [];
  if (r.ceilingTex !== "F_SKY1") faults.push(`the mapped flat's sector's ceiling is ${r.ceilingTex}, not F_SKY1`);
  if (r.floorTex !== ROOM.texturefloor) faults.push(`the mapped flat's sector's floor is ${r.floorTex}, not ${ROOM.texturefloor}`);
  return faults;
}

const sectorRows = async (c, map) => ((await c.rpc("world.sectorstate", { first: 0, count: map.transfer + 1 }).catch(() => null)) || { sectors: [] }).sectors;

// [Doruk-Aksoy] Everything a machine that draws shows of the skies: each probe's look twice a second apart, and its fire twice.
async function judgeDrawn(c, map, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics } = deps;
  const look = async (probe) => parseSkyLook(await exec(c, `fua_skylook ${probe.sector(map)}`));
  const before = [], fires = [];
  for (const probe of LOOKS) before.push(await look(probe));
  fires.push(parseSkyFires(await exec(c, "fua_skyfires")));
  await waitTics(c, 35);
  fires.push(parseSkyFires(await exec(c, "fua_skyfires")));
  const faults = [];
  for (let i = 0; i < LOOKS.length; i++) faults.push(...judgeLook(LOOKS[i], before[i], await look(LOOKS[i])));
  faults.push(...judgeFires(fires[0], fires[1]));
  return faults;
}

// [Doruk-Aksoy] No weapon, crosshair or status bar over the burning wall.
export const VIEW = ["r_drawplayersprites 0", "crosshair 0", "screenblocks 12"];

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const map = buildMap();
  await cap.waitTics(c, 10);
  const faults = judgeMappedSector(await sectorRows(c, map), map);
  faults.push(...(await judgeDrawn(c, map, deps)));
  for (const line of VIEW) await cap.exec(c, line);
  await cap.waitTics(c, 5);
  const a = decodePNG((await ui.screenshot(c, resolveEngine(), ui.shotName("id24skydefs-a", label))).path);
  await cap.waitTics(c, 18);
  const b = decodePNG((await ui.screenshot(c, resolveEngine(), ui.shotName("id24skydefs-b", label))).path);
  const { moved, warm } = fireChange(a, b);
  if (moved < 0.05) faults.push(`the SKY2 wall changed ${(moved * 100).toFixed(1)}% between two pictures half a second apart, so it does not burn`);
  else if (warm < 0.9) faults.push(`only ${(warm * 100).toFixed(1)}% of the burning wall's changed pixels are warm, so the fire is not in its palette's colours`);
  return result(label, faults, `the skies take their SKYDEFS entries, the mapped flat is sky, and SKY2 burns on the wall (${(moved * 100).toFixed(0)}% moved, ${(warm * 100).toFixed(0)}% warm)`);
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { waitTics = cap.waitTics, join = addClient } = deps;
  const map = buildMap();
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(set.server.c, 10);
  const faults = judgeMappedSector(await sectorRows(set.server.c, map), map).map((f) => `the server: ${f}`);
  for (const m of [...set.clients, joiner]) {
    faults.push(...judgeMappedSector(await sectorRows(m.c, map), map).map((f) => `${who(m)}: ${f}`));
    faults.push(...(await judgeDrawn(m.c, map, deps)).map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, "the mapped flat is sky on the server, and every client and a late joiner draws each sky's entry and the fire");
}

export const SIDES = [{ name: "vk", launchCvars: MUTE }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "id24skydefs", wad: buildWad(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
