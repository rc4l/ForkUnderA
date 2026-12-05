// [Doruk-Aksoy] UZDoom's weapon layer functions (features/decorate-uzdoom): a gun's Ready makes layer 2, which turns, pivots, scales, shifts a corner, takes a
// [Doruk-Aksoy] TRNSLATE translation, flips, fades and moves along its turn, then jumps on OverlayAlpha; and layer -3, which jumps past the state after its jump.
// [Doruk-Aksoy] Exit 0 when each layer holds what those set offline, and in a netgame on the player's client, which runs the layers itself and takes each
// [Doruk-Aksoy] jump from the server, and on the server. Where a layer is drawn is uzdoom/overlayparity.mjs's, against UZDoom's pictures.
//
// usage:  node scenarios/decorateoverlays.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Doruk-Aksoy] PISG's frames: the state each layer must end in is told from the one it falls into without its jump.
const FRAME = { A: 0, B: 1, C: 2, D: 3, E: 4 };
// [Doruk-Aksoy] UZDoom's defaults for a weapon's layer (ADDWEAPON, ADDBOB, POWDOUBLE, CVARFAST, PIVOTPERCENT), and PSPF_ALPHA and PSPF_FLIP.
const DEFAULT_FLAGS = 1 | 2 | 4 | 8 | 2048, ALPHA = 16, FLIP = 64;
export const TRNSLATE = 'ZxLayerRed = "0:255=176:176"\n';

// [Doruk-Aksoy] Layer 2's end: turned 30 then 15 more, pivoted, scaled, translated, flipped and faded, moved (10, 4) along its turn, and in TurnedHeld's frame.
export const TURNED = { layer: 2, frame: FRAME.B, rotation: 45, pivotx: 0.25, pivoty: 0.75, scalex: 1.5, scaley: 0.5, alpha: 0.5, flags: DEFAULT_FLAGS | ALPHA | FLIP,
  sx: 10 * Math.SQRT1_2 + 4 * Math.SQRT1_2, sy: 10 * Math.SQRT1_2 - 4 * Math.SQRT1_2, translated: true };
// [Doruk-Aksoy] Layer -3's end: PickedFar's frame, which only its A_Jump reaches; a client that skips the jump without the server's falls into PickedNear's.
export const PICKED = { layer: -3, frame: FRAME.D };

export const DECORATE = `actor ZxLayerGun : Weapon
{
	Weapon.AmmoUse 0
	Weapon.SelectionOrder 1
	+WEAPON.NOAUTOAIM
	States
	{
	Ready:
		PISG A 0
		PISG A 0 A_Overlay(${TURNED.layer}, "Turned", true)
		PISG A 0 A_Overlay(${PICKED.layer}, "Picked", true)
	ReadyHeld:
		PISG A 1 A_WeaponReady
		Loop
	Deselect:
		PISG A 1 A_Lower
		Loop
	Select:
		PISG A 1 A_Raise
		Loop
	Fire:
		PISG A 4
		Goto ReadyHeld
	Turned:
		PISG A 1
		PISG A 0 A_OverlayPivotAlign(0, PSPA_CENTER, PSPA_BOTTOM)
		PISG A 0 A_OverlayPivot(0, ${TURNED.pivotx}, ${TURNED.pivoty})
		PISG A 0 A_OverlayRotate(0, 30)
		PISG A 0 A_OverlayRotate(0, 15, WOF_ADD)
		PISG A 0 A_OverlayScale(0, ${TURNED.scalex}, ${TURNED.scaley})
		PISG A 0 A_OverlayVertexOffset(0, 2, 4, -6)
		PISG A 0 A_OverlayTranslation(0, "ZxLayerRed")
		PISG A 0 A_OverlayFlags(0, PSPF_ALPHA|PSPF_FLIP, true)
		PISG A 0 A_OverlayAlpha(0, ${TURNED.alpha})
		PISG A 0 A_OverlayOffset(0, 10, 4, WOF_RELATIVE)
		PISG A 2 A_JumpIf(OverlayAlpha(0) == ${TURNED.alpha} && OverlayX(0) > 9, "TurnedHeld")
		PISG E -1
		Stop
	TurnedHeld:
		PISG B -1
		Stop
	Picked:
		PISG A 3
		PISG A 2 A_Jump(256, "PickedFar")
	PickedNear:
		PISG C -1
		Stop
	PickedFar:
		PISG D -1
		Stop
	}
}
`;

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  return m;
}

export const buildOverlaysScenarioPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) },
  { name: "decorate.txt", data: DECORATE },
  { name: "trnslate.txt", data: TRNSLATE },
]);

const near = (got, want) => typeof got === "number" && Math.abs(got - want) < 0.01;

// [Doruk-Aksoy] What is wrong with one machine's layers (player.layers' rows), want's frame and every field want names.
export function layerFaults(who, layers, want) {
  const row = (layers || []).find((l) => l.layer === want.layer);
  if (!row) return [`${who} has no layer ${want.layer}`];
  const off = [];
  if (row.sprite !== "PISG" || row.frame !== want.frame) off.push(`frame ${row.sprite} ${row.frame}, not PISG ${want.frame}`);
  for (const k of ["rotation", "pivotx", "pivoty", "scalex", "scaley", "alpha", "sx", "sy"]) if (k in want && !near(row[k], want[k])) off.push(`${k} ${row[k]}, not ${want[k].toFixed(3)}`);
  if ("flags" in want && row.flags !== want.flags) off.push(`flags ${row.flags}, not ${want.flags}`);
  if (want.translated && !(row.translation > 0)) off.push("no translation");
  return off.length ? [`${who}'s layer ${want.layer}: ${off.join(", ")}`] : [];
}

// [Doruk-Aksoy] What differs between a client's layer and the server's: the state each is in, by its owner and offset, and its translation.
export function sameLayerFaults(who, layers, serverLayers, layer) {
  const a = (layers || []).find((l) => l.layer === layer), b = (serverLayers || []).find((l) => l.layer === layer);
  if (!a || !b) return [];
  return a.owner === b.owner && a.offset === b.offset && a.translation === b.translation ? []
    : [`${who}'s layer ${layer} is in ${a.owner}+${a.offset} translated ${a.translation}, the server's in ${b.owner}+${b.offset} translated ${b.translation}`];
}

const layersOf = async (c, args = {}) => (await c.rpc("player.layers", args))?.layers || [];

// [Doruk-Aksoy] The gun given and raised, then its layers given time to finish.
async function raiseGun(c) {
  await cap.exec(c, "give ZxLayerGun", { quietMs: 200 });
  await cap.exec(c, "use ZxLayerGun", { quietMs: 200 });
  await cap.waitTics(c, 70);
}

const judgeAll = (who, layers) => [...layerFaults(who, layers, TURNED), ...layerFaults(who, layers, PICKED)];
const PASSED = "layer 2 holds its turn, pivot, scale, translation, flags, alpha and turned offset and took its OverlayAlpha jump, and layer -3 its A_Jump";

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  await raiseGun(c);
  return result(label, judgeAll("the game", await layersOf(c)), PASSED);
}

// [Doruk-Aksoy] The server's copy of the first player whose layers it holds.
async function serverLayers(sc) {
  for (let p = 0; p < 8; p++) {
    const layers = await sc.rpc("player.layers", { player: p }).then((r) => r?.layers || [], () => []);
    if (layers.some((l) => l.layer === TURNED.layer)) return layers;
  }
  return [];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  await raiseGun(player.c);
  await cap.waitTics(sc, 10);
  const ours = await layersOf(player.c), theirs = await serverLayers(sc);
  const faults = [...judgeAll("the player's client", ours), ...judgeAll("the server", theirs)];
  for (const layer of [TURNED.layer, PICKED.layer]) faults.push(...sameLayerFaults("the player's client", ours, theirs, layer));
  return result(label, faults, `${PASSED}, on the player's client as on the server`);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "decorateoverlays", wad: buildOverlaysScenarioPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
