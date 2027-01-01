// [MGOOOOOO] What the crosshair's distance and name lines say online: a client stands before a pillar, a monster, an item, a missile in the air, a corpse and another player in turn; exit 0 when each
// line shows for the kinds it covers and for no other, read as the picture with the line on against the one with it off.
//
// usage:  node scenarios/nettelemeter.mjs [port] [--config level2|legacy|snap3]
import os from "node:os";
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF, callSpecial } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import { captureVulkan } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

const LANE = 160, SPOT_TID = 200, CORPSE_TID = 300, AHEAD = 192, KILL = 90;
// [MGOOOOOO] Which of the two lines each kind gets, by the feature's README; `ed` is its map thing, none being the second player.
export const LANES = [
  { name: "a pillar", ed: 14201, far: true, named: true },
  { name: "a monster", ed: 14202, far: true, named: false },
  { name: "an item", ed: 14203, far: false, named: true },
  { name: "a missile", ed: 14204, far: true, named: true },
  { name: "a corpse", ed: 14205, far: true, named: true },
  { name: "another player", ed: 0, far: true, named: false },
];
const laneY = (i) => 128 + LANE * i;

export const DECORATE = `ACTOR ZxPillar 14201
{
  Radius 16
  Height 64
  +SOLID
  States
  {
  Spawn:
    ELEC A -1
    Stop
  }
}
ACTOR ZxStander 14202
{
  Radius 20
  Height 64
  Health 100
  Monster
  States
  {
  Spawn:
    TROO A -1
    Stop
  }
}
ACTOR ZxTallItem : CustomInventory 14203
{
  Radius 16
  Height 64
  States
  {
  Spawn:
    ELEC A -1
    Stop
  Pickup:
    TNT1 A 0
    Fail
  }
}
ACTOR ZxHanging 14204
{
  Radius 16
  Height 64
  Projectile
  States
  {
  Spawn:
    BAL2 A -1 Bright
    Stop
  }
}
ACTOR ZxFallen : ZxStander 14205
{
  DeathHeight 64
  States
  {
  Death:
    TROO M -1
    Stop
  }
}
`;

export function buildLinePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 768, laneY(LANES.length), { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 96, y: laneY(0), angle: 0, type: 1 });
  addPlayerStarts(m, [[96 + AHEAD, laneY(5)]]);
  LANES.forEach(({ ed }, i) => {
    m.thing({ x: 96, y: laneY(i), angle: 0, type: 14, id: SPOT_TID + i });
    if (ed) m.thing({ x: 96 + AHEAD, y: laneY(i), angle: 180, type: ed, id: CORPSE_TID + i });
  });
  const goTo = LANES.map((_, i) => ({ number: i + 1, type: SCRIPT.CLOSED, flags: SCRIPTF.NET, code: [...callSpecial(SPECIAL.Teleport_NoFog, [SPOT_TID + i, 1, 0, 0]), PCD.TERMINATE] }));
  const kill = { number: KILL, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Destroy, [CORPSE_TID + 4, 0, 0, 0]), PCD.TERMINATE] };
  return pk3([{ name: "DECORATE", data: DECORATE }, { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([...goTo, kill]) })) }]);
}

// [MGOOOOOO] Right of the middle of a view with no status bar, where the first line beside the crosshair starts; a line of text moves some 16-pixel block of it by far more than the bar.
const BOX = [0.5, 0.47, 0.6, 0.55], SHOWN = 12;

export async function judgeNetplay(set, label) {
  const sc = set.server.c, eye = set.clients.find((c) => c.player === 0), lines = [], dir = fs.mkdtempSync(path.join(os.tmpdir(), "nettelemeter-"));
  const picture = async (what, far, named) => {
    await cap.exec(eye.c, `cl_fua_telemeter ${far}; cl_fua_identify_actorname ${named}`, { quietMs: 30 });
    await cap.waitTics(sc, 8);
    const file = await captureVulkan(eye.c, path.join(dir, `${what}.png`).replaceAll("\\", "/"));
    return file ? decodePNG(file) : null;
  };
  await cap.exec(sc, `puke ${KILL}`, { quietMs: 30 });
  await cap.exec(eye.c, "crosshair 0; r_drawplayersprites 0; show_messages 0; cl_fua_identify_players 0; screenblocks 12", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  for (const [i, lane] of LANES.entries()) {
    await cap.exec(eye.c, `puke ${i + 1}`, { quietMs: 30 });
    await cap.waitTics(sc, 25);
    const none = await picture(`${i}-none`, 0, 0), far = await picture(`${i}-far`, 1, 0), named = await picture(`${i}-named`, 0, 1);
    if (!none || !far || !named) { lines.push(`FAIL ${label} ${lane.name}: no picture`); continue; }
    const d = [boxDiffMax(none, far, BOX), boxDiffMax(none, named, BOX)], shows = d.map((v) => v > SHOWN), wants = [lane.far, lane.named];
    const ok = shows.every((s, k) => s === wants[k]);
    lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${lane.name}: distance ${shows[0] ? "shown" : "not shown"} (${d[0].toFixed(0)}), name ${shows[1] ? "shown" : "not shown"} (${d[1].toFixed(0)}); wanted ${wants.map((w, k) => `${["distance", "name"][k]} ${w ? "shown" : "not shown"}`).join(", ")}`);
  }
  if (!process.env.FUACTL_KEEP_TEMP) fs.rmSync(dir, { recursive: true, force: true });
  else lines.push(`pictures in ${dir}`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 2, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 2, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 2, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "nettelemeter", wad: buildLinePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
