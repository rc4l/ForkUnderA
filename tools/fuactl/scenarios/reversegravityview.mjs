// [MGOOOOOO] Reverse gravity's view and controls (features/reverse-gravity): a room and the same room turned half over about a line along it, exit 0 when a reversed player on that ceiling with cl_fua_reversegravityview on sees the upright frame, turns, looks and strafes as the upright player's mirror, hears with its head down, hangs its chase camera under it and keeps its own down's pitch limit, and with the setting off sees the room upside down.
//
// usage:  node scenarios/reversegravityview.mjs [port]   (fuactl scenarios reversegravityview --d3d11 --d3d12 for the other APIs)
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, boxDiff } from "../src/pngcore.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { captureVulkan } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";

export const ROOM = { size: 1024, height: 256 };
export const START = { x: 128, y: 512 };
// [MGOOOOOO] A ledge ahead and to the player's left, so the frame is the same neither turned over nor mirrored.
export const LEDGE = { x0: 512, x1: 640, y0: 600, y1: 720, height: 48 };
export const PLAYER_HEIGHT = 56;
// [MGOOOOOO] Flat colours, so a texture drawn upright on the turned room's walls reads the same as the upright room's.
export const COLOURS = {
  ZXRED: [200, 40, 40], ZXBLU: [40, 60, 200], ZXGRN: [40, 170, 60], ZXYEL: [220, 200, 40],
  ZXWHT: [230, 230, 230], ZXGRY: [110, 110, 110], ZXMAG: [200, 50, 200], ZXCYN: [40, 200, 210],
};
const WALLS = { north: "ZXGRN", south: "ZXYEL", east: "ZXWHT", west: "ZXGRY" };
const STEP = { texturetop: "ZXMAG", texturebottom: "ZXMAG" };
// [MGOOOOOO] Whole steps of the sine table, so a look and its mirror read the same entry.
export const PITCH = 10.546875;
export const LOOK = { yaw: 11.25, pitch: 5.625 };
// [MGOOOOOO] Past both limits the old freelook limit sets, 32 up and 56 down.
const FAR_LOOK = 80;
export const OLD_LIMITS = { up: 32, down: 56 };
const STRAFE_TICS = 8;
// [MGOOOOOO] A frame of the turned room against the upright one: their mean block difference stays under VIEW_CEILING when the view is turned over, and the unturned view's over VIEW_FLOOR.
export const VIEW_CEILING = 1;
export const VIEW_FLOOR = 40;
const TOLERANCE = 0.01;

// [MGOOOOOO] y across the line along the room that it turns over about.
export const across = (y) => ROOM.size - y;

// [MGOOOOOO] The room upright, or turned half over: floor and ceiling, north and south swapped, the ledge hung from its ceiling across the line.
export function buildRoom(turned) {
  const m = new UdmfMap();
  const swap = { north: "south", south: "north" };
  const floor = turned ? -ROOM.height : 0;
  const room = m.room(0, 0, ROOM.size, ROOM.size,
    { heightfloor: floor, heightceiling: floor + ROOM.height, texturefloor: turned ? "ZXBLU" : "ZXRED", textureceiling: turned ? "ZXRED" : "ZXBLU", lightlevel: 255 },
    (edge) => ({ side: { texturemiddle: WALLS[turned ? swap[edge] ?? edge : edge] } }));
  const ledge = turned
    ? { heightfloor: floor, heightceiling: -LEDGE.height, texturefloor: "ZXBLU", textureceiling: "ZXCYN" }
    : { heightfloor: LEDGE.height, heightceiling: ROOM.height, texturefloor: "ZXCYN", textureceiling: "ZXBLU" };
  const y0 = turned ? across(LEDGE.y1) : LEDGE.y0, y1 = turned ? across(LEDGE.y0) : LEDGE.y1;
  m.block(LEDGE.x0, y0, LEDGE.x1, y1, { ...ledge, lightlevel: 255 }, room, () => STEP, () => STEP);
  m.thing({ x: START.x, y: turned ? across(START.y) : START.y, angle: 0, type: 1 });
  return m;
}

const DECORATE = `
Actor ZXFlipGravity : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_ChangeFlag("REVERSEGRAVITY", true)
    Stop
  }
}
`;

export function buildViewPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildRoom(false))) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", buildRoom(true))) },
    { name: "decorate.txt", data: DECORATE },
    ...Object.entries(COLOURS).map(([name, rgb]) => ({ name: `textures/${name}.png`, data: encodePNG(64, 64, Buffer.from(Array(64 * 64).fill(rgb).flat())) })),
  ]);
}

const near = (a, b, tol) => Math.abs(a - b) <= tol;
// [MGOOOOOO] Two angles in degrees the same way round.
const angleNear = (a, b) => near((((a - b) % 360) + 540) % 360, 180, TOLERANCE);
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const exec = (c, text) => cap.exec(c, text, { quietMs: 300 });
// [MGOOOOOO] How long a turned-over view takes to settle, with a margin over the ten tics it eases in.
const ROLL_SETTLE_MS = 600;

// [MGOOOOOO] The player stood at START facing east with this pitch, hung from the ceiling when turned.
async function standAt(c, turned, pitch) {
  await c.rpc("player.setpos", { x: START.x, y: turned ? across(START.y) : START.y, z: turned ? -PLAYER_HEIGHT : 0, angle: 0, pitch });
  await cap.waitTics(c, 5);
}

// [MGOOOOOO] The view's roll read every few milliseconds from a console line until it should have settled, to see it ease rather than snap.
async function rollsAfter(c, text) {
  await c.rpc("console.exec", { text });
  const rolls = [];
  for (const until = Date.now() + ROLL_SETTLE_MS; Date.now() < until; await sleep(10)) rolls.push((await c.rpc("view.angle", {})).roll);
  return rolls;
}

// [MGOOOOOO] One paused frame, decoded.
async function frame(c, label, tag) {
  await c.rpc("sim.pause", {});
  const file = path.join(os.tmpdir(), `fuactl-reversegravityview-${label.replace(/\W+/g, "_")}-${tag}.png`).replace(/\\/g, "/");
  try {
    if (!(await captureVulkan(c, file))) throw new Error(`no ${tag} picture`);
    return { img: decodePNG(file), file };
  } finally {
    await c.rpc("sim.resume", {}).catch(() => {});
  }
}

// [MGOOOOOO] Once the player has stopped: held input reaches it for as long as the game had it, so a strafe's length is never exact.
async function waitStill(c) {
  let last = await c.rpc("player.camera", {});
  for (let i = 0; i < 20; i++) {
    await cap.waitTics(c, 5);
    const now = await c.rpc("player.camera", {});
    if (now.x === last.x && now.y === last.y) return now;
    last = now;
  }
  return last;
}

// [MGOOOOOO] What the player's turning, looking, chase camera, pitch limits and strafing did, each from START, the strafe last since nothing measures after it.
export async function readControls(c, turned) {
  await standAt(c, turned, 0);
  await c.rpc("input.look", { yaw: LOOK.yaw, pitch: LOOK.pitch });
  await cap.waitTics(c, 5);
  const looked = await c.rpc("player.camera", {});

  await standAt(c, turned, 0);
  await exec(c, "chase");
  await cap.waitTics(c, 10);
  await sleep(200);
  const chase = { ...(await c.rpc("view.angle", {})), viewz: (await c.rpc("player.camera", {})).viewz };
  await exec(c, "chase");

  await exec(c, "cl_disallowfullpitch 1");
  await exec(c, "cl_oldfreelooklimit 1");
  const limits = {};
  for (const [name, pitch] of [["down", FAR_LOOK], ["up", -FAR_LOOK]]) {
    await standAt(c, turned, 0);
    await c.rpc("input.look", { yaw: 0, pitch });
    await cap.waitTics(c, 5);
    limits[name] = (await c.rpc("player.camera", {})).pitch;
  }
  await exec(c, "cl_disallowfullpitch 0");
  await exec(c, "cl_oldfreelooklimit 0");

  await standAt(c, turned, 0);
  const before = await waitStill(c);
  try {
    await c.rpc("input.axis", { side: 1 });
    await cap.waitTics(c, STRAFE_TICS);
  } finally {
    await c.rpc("input.axis", { clear: true }).catch(() => {});
  }
  const strafed = await waitStill(c);
  return { looked, before, strafed, chase, limits };
}

// [MGOOOOOO] What of the turned room's controls is not the upright room's mirror.
export function judgeControls(up, rev) {
  const problems = [];
  if (!angleNear(rev.looked.yaw, (360 - up.looked.yaw) % 360)) problems.push(`turned left, it faces ${rev.looked.yaw}, not ${(360 - up.looked.yaw) % 360}`);
  if (!near(rev.looked.pitch, -up.looked.pitch, TOLERANCE)) problems.push(`looking to the screen's bottom, its pitch is ${rev.looked.pitch}, not ${-up.looked.pitch}`);
  const move = (r) => ({ dx: r.strafed.x - r.before.x, dy: r.strafed.y - r.before.y });
  const a = move(up), b = move(rev);
  // [MGOOOOOO] Across the facing only, to the left upright and to the world's right turned over.
  if (!(a.dy > 8 && Math.abs(a.dx) < 1)) problems.push(`upright, the strafe moved ${a.dx}, ${a.dy}, not to the left`);
  if (!(b.dy < -8 && Math.abs(b.dx) < 1)) problems.push(`the strafe moved ${b.dx}, ${b.dy}, not to the world's right`);
  if (!near(rev.chase.viewx, up.chase.viewx, TOLERANCE) || !near(rev.chase.viewy, across(up.chase.viewy), TOLERANCE) || !near(rev.chase.viewz, -up.chase.viewz, TOLERANCE))
    problems.push(`its chase camera is at ${rev.chase.viewx}, ${rev.chase.viewy}, ${rev.chase.viewz}, not ${up.chase.viewx}, ${across(up.chase.viewy)}, ${-up.chase.viewz}`);
  if (!(up.chase.viewx < START.x - 16)) problems.push(`upright, its chase camera is at x ${up.chase.viewx}, not behind it`);
  if (!near(up.limits.down, OLD_LIMITS.down, TOLERANCE) || !near(up.limits.up, -OLD_LIMITS.up, TOLERANCE)) problems.push(`upright, its pitch stops at ${up.limits.down} and ${up.limits.up}`);
  if (!near(rev.limits.down, -up.limits.down, TOLERANCE) || !near(rev.limits.up, -up.limits.up, TOLERANCE)) problems.push(`its pitch stops at ${rev.limits.down} and ${rev.limits.up}, not ${-up.limits.down} and ${-up.limits.up}`);
  return problems;
}

// [MGOOOOOO] The upright room's frame and controls, then the turned room's, flipped to its ceiling, with the setting on and off.
export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 35);
  await standAt(c, false, PITCH);
  await sleep(ROLL_SETTLE_MS);
  const upView = await c.rpc("view.angle", {});
  const upFrame = await frame(c, label, "upright");
  const up = await readControls(c, false);
  // [MGOOOOOO] The strafe's last held tics drained before the map changes.
  await waitStill(c);

  await exec(c, "map MAP02");
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 35);
  await exec(c, "give ZXFlipGravity");
  await cap.waitTics(c, 70);
  await standAt(c, true, -PITCH);
  await sleep(ROLL_SETTLE_MS);
  const hung = await c.rpc("player.camera", {});
  const revView = await c.rpc("view.angle", {});
  const revFrame = await frame(c, label, "turned");
  await exec(c, "cl_fua_reversegravityview 0");
  await sleep(ROLL_SETTLE_MS);
  const offView = await c.rpc("view.angle", {});
  const offFrame = await frame(c, label, "unturned");
  const rolls = await rollsAfter(c, "cl_fua_reversegravityview 1");
  const rev = await readControls(c, true);

  const problems = [];
  if (!near(hung.z + PLAYER_HEIGHT, hung.ceilingz, TOLERANCE)) problems.push(`flipped, it hangs at ${hung.z}, not from the ceiling at ${hung.ceilingz}`);
  if (!near(upView.roll, 0, TOLERANCE) || upView.listenerUpsideDown) problems.push(`upright, the view rolls ${upView.roll} and hears upside down: ${upView.listenerUpsideDown}`);
  if (!near(revView.roll, 180, TOLERANCE) || revView.listenerUpsideDown !== true) problems.push(`reversed, the view rolls ${revView.roll}, not 180, and hears upside down: ${revView.listenerUpsideDown}`);
  if (!near(offView.roll, 0, TOLERANCE) || offView.listenerUpsideDown) problems.push(`with the setting off, the view rolls ${offView.roll} and hears upside down: ${offView.listenerUpsideDown}`);
  if (!rolls.some((r) => r > 1 && r < 179) || !near(rolls[rolls.length - 1], 180, TOLERANCE)) problems.push(`the setting turned back on rolled the view through ${rolls.map((r) => r.toFixed(0)).join(" ")}, not eased to 180`);
  const turnedDiff = boxDiff(upFrame.img, revFrame.img, [0, 0, 1, 1]);
  const unturnedDiff = boxDiff(upFrame.img, offFrame.img, [0, 0, 1, 1]);
  if (!(turnedDiff <= VIEW_CEILING)) problems.push(`the turned view differs from the upright one by ${turnedDiff.toFixed(2)} (${upFrame.file}, ${revFrame.file})`);
  if (!(unturnedDiff >= VIEW_FLOOR)) problems.push(`the view with the setting off differs from the upright one by only ${unturnedDiff.toFixed(2)} (${offFrame.file})`);
  problems.push(...judgeControls(up, rev));
  return problems.length ? { line: `FAIL ${label}: ${problems.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the turned view matches the upright one (${turnedDiff.toFixed(2)}, unturned ${unturnedDiff.toFixed(1)}), and turning, looking, strafing, hearing, the chase camera and the pitch limits mirror`, failed: 0 };
}

export const SIDES = [{ name: "rgview", launchCvars: { ...MUTE, crosshair: 0, screenblocks: 12, r_drawplayersprites: 0, show_messages: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "reversegravityview", wad: buildViewPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
