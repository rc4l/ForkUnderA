// [Doruk-Aksoy] A_SetViewAngle, A_SetViewPitch and A_SetViewRoll on a player (features/decorate-uzdoom): an item's pickup turns the view by 30, -10 and 20
// [Doruk-Aksoy] degrees, then a weapon's fire, which a client runs itself, by 15, 8 and -12; exit 0 when the player's view holds each offline, and in a
// [Doruk-Aksoy] netgame the player's own client does while the server and the observer list the angles on the player's body.
// [Doruk-Aksoy] Where a camera's view points is uzdoom/viewanglesparity.mjs's, against UZDoom's pictures.
//
// usage:  node scenarios/decorateview.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Doruk-Aksoy] Each phase: what the player is given and does, and the view angles (yaw, pitch, roll in degrees) it must then hold.
export const PICKUP = { yaw: 30, pitch: -10, roll: 20 };
export const FIRE = { yaw: 15, pitch: 8, roll: -12 };
// [Doruk-Aksoy] A thing an open script spawns, shifting its sprite and rolling its view before any client joins, so a client holds it only as the server sends a joiner.
export const MARK = { cls: "ZxViewMark", num: 20360, sox: 5, soy: 7, vroll: 33 };

const setView = (v) => [`TNT1 A 0 A_SetViewAngle(${v.yaw})`, `TNT1 A 0 A_SetViewPitch(${v.pitch})`, `TNT1 A 0 A_SetViewRoll(${v.roll})`];

export const DECORATE = [
  "actor ZxViewItem : CustomInventory", "{", "\tStates", "\t{", "\tPickup:", ...setView(PICKUP).map((s) => `\t\t${s}`), "\t\tStop", "\t}", "}",
  "actor ZxViewGun : Weapon", "{", "\tWeapon.AmmoUse 0", "\tWeapon.SelectionOrder 1", "\tStates", "\t{",
  "\tReady:", "\t\tPISG A 1 A_WeaponReady", "\t\tLoop", "\tDeselect:", "\t\tPISG A 1 A_Lower", "\t\tLoop", "\tSelect:", "\t\tPISG A 1 A_Raise", "\t\tLoop",
  "\tFire:", ...setView(FIRE).map((s) => `\t\t${s}`), "\t\tPISG A 4", "\t\tGoto Ready", "\t}", "}",
  // [Doruk-Aksoy] Held comes before Spawn, since InSpawnState walks on into a label laid out after the spawn states and a joiner would then run the actions itself.
  `actor ${MARK.cls} ${MARK.num}`, "{", "\t+NOGRAVITY", "\t+NOINTERACTION", "\tStates", "\t{", "\tHeld:", "\t\tTNT1 A -1", "\t\tStop", "\tSpawn:", "\t\tTNT1 A 2",
  `\t\tTNT1 A 0 A_SpriteOffset(${MARK.sox}, ${MARK.soy})`, `\t\tTNT1 A 0 A_SetViewRoll(${MARK.vroll})`, "\t\tGoto Held", "\t}", "}",
].join("\n") + "\n";

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  m.thing({ x: 512, y: 768, angle: 90, type: 9001, id: MARK_SPOT });
  return m;
}

// [Doruk-Aksoy] An open script spawns the marked thing on the server alone, since a client spawns a map's own things itself and runs their actions.
const MARK_SPOT = 1;
export const behavior = () => acsScripts([{ code: [...callFunc(ACSF.SpawnSpotForced, [0, MARK_SPOT, 0, 64]), PCD.DROP, PCD.TERMINATE], type: SCRIPT.OPEN, number: 1 }], [MARK.cls]);

export const buildViewScenarioPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: behavior() })) },
  { name: "decorate.txt", data: DECORATE },
]);

// [Doruk-Aksoy] An angle in degrees folded into -180..180.
export const fold = (deg) => ((((deg + 180) % 360) + 360) % 360) - 180;
const close = (got, want) => got !== undefined && Math.abs(fold(got - want)) < 0.05;

// [Doruk-Aksoy] What is wrong with a view drawn from a body: its yaw and pitch past the body's own, and its roll, must be want's.
export function viewFaults(who, view, body, want) {
  const held = { yaw: fold(view.yaw - body.yaw), pitch: fold(view.pitch - body.pitch), roll: fold(view.roll) };
  const off = ["yaw", "pitch", "roll"].filter((k) => !close(held[k], want[k]));
  return off.length ? [`${who}'s view turned ${off.map((k) => `${k} ${held[k].toFixed(2)}`).join(", ")}, not ${off.map((k) => want[k]).join(", ")}`] : [];
}

// [Doruk-Aksoy] What is wrong with a listed body's view angles (world.actors' vyaw, vpitch, vroll).
export function rowFaults(who, row, want) {
  if (!row) return [`${who} lists no body for player 0`];
  const off = [["vyaw", "yaw"], ["vpitch", "pitch"], ["vroll", "roll"]].filter(([k, w]) => !close(row[k], want[w]));
  return off.length ? [`${who} lists ${off.map(([k]) => `${k} ${row[k]}`).join(", ")}, not ${off.map(([, w]) => want[w]).join(", ")}`] : [];
}

// [Doruk-Aksoy] What is wrong with one machine's row of the map's marked thing.
export function markFaults(who, row) {
  if (!row) return [`${who} lists no ${MARK.cls}`];
  return row.sox === MARK.sox && row.soy === MARK.soy && close(row.vroll, MARK.vroll) ? []
    : [`${who} lists ${MARK.cls} at sprite offset ${row.sox}, ${row.soy} and view roll ${row.vroll}, not ${MARK.sox}, ${MARK.soy} and ${MARK.vroll}`];
}

const rows = async (c) => (await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || [];
const markRow = async (c) => (await rows(c)).find((a) => a.c === MARK.cls);
const viewOf = async (c) => ({ view: await c.rpc("view.angle"), body: await c.rpc("player.camera") });
const bodyRow = async (c) => (await rows(c)).find((a) => a.player === 0 && /Player/.test(a.c));

// [Doruk-Aksoy] The pickup, given where a cheat is typed.
async function pickUp(c, wait) {
  await cap.exec(c, "give ZxViewItem", { quietMs: 200 });
  await cap.waitTics(wait, 20);
}

// [Doruk-Aksoy] The gun given, raised and fired once.
async function fireGun(c) {
  await cap.exec(c, "give ZxViewGun", { quietMs: 200 });
  await cap.exec(c, "use ZxViewGun", { quietMs: 200 });
  await cap.waitTics(c, 40);
  await cap.exec(c, "+attack", { quietMs: 60 });
  await cap.waitTics(c, 4);
  await cap.exec(c, "-attack", { quietMs: 60 });
  await cap.waitTics(c, 20);
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  await pickUp(c, c);
  const faults = [];
  let { view, body } = await viewOf(c);
  faults.push(...viewFaults("the pickup", view, body, PICKUP));
  await fireGun(c);
  ({ view, body } = await viewOf(c));
  faults.push(...viewFaults("the fire", view, body, FIRE));
  faults.push(...markFaults("the game", await markRow(c)));
  return result(label, faults, "the pickup's and the fire's view angles turn the player's view");
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  const others = [["the server", sc], ...set.clients.filter((m) => m !== player).map((m) => [`the ${m.role}`, m.c])];
  const faults = [];
  for (const [who, c] of [["the server", sc], ...set.clients.map((m) => [`the ${m.role}`, m.c])]) faults.push(...markFaults(who, await markRow(c)));
  for (const [phase, want, act] of [["pickup", PICKUP, () => pickUp(player.c, sc)], ["fire", FIRE, () => fireGun(player.c)]]) {
    await act();
    for (const m of set.clients) await cap.waitTics(m.c, 10);
    const { view, body } = await viewOf(player.c);
    faults.push(...viewFaults(`after the ${phase} the player`, view, body, want));
    for (const [who, c] of others) faults.push(...rowFaults(`after the ${phase} ${who}`, await bodyRow(c), want));
  }
  return result(label, faults, "the player's view holds the pickup's and the fire's angles, which the server and the observer list on its body, and every client the marked thing's");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "decorateview", wad: buildViewScenarioPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
