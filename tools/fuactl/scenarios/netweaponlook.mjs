// [MGOOOOOO] The picture and place of a watched player's weapon where a client can't walk its states to the one the server names: a gun whose Ready goes another way for one who holds a token. A joiner is told of no plain token another
// player had before, and nobody is told of a server-only one. Exit 0 when a player who watches the holder, and one that joins later and watches, see what the server has.
//
// usage:  node scenarios/netweaponlook.mjs [port] [--config level2|snap3|legacy]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows, repliesEachTic } from "../src/netacs.mjs";
import { LEGACY_SERVER_CVARS, LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, addClient } from "../src/netplay.mjs";

const GUN = "ZxModeGun", PLAIN = "ZxPlainMode", HIDDEN = "ZxHiddenMode";
const DECORATE = `ACTOR ${PLAIN} : Inventory
{
  Inventory.MaxAmount 1
}
ACTOR ${HIDDEN} : Inventory
{
  +SERVERSIDEONLY
  Inventory.MaxAmount 1
}
ACTOR ${GUN} : Weapon
{
  Weapon.AmmoUse 0
  States
  {
  Ready:
    PISG A 0 A_JumpIfInventory("${HIDDEN}", 1, "ReadyHidden")
    PISG A 0 A_JumpIfInventory("${PLAIN}", 1, "ReadyPlain")
    PISG A 1 A_WeaponReady
    Loop
  ReadyPlain:
    SHTG B 1 Offset(1, 48) A_WeaponReady
    Goto Ready
  ReadyHidden:
    CHGG B 1 Offset(1, 60) A_WeaponReady
    Goto Ready
  Deselect:
    PISG A 1 A_Lower
    Loop
  Select:
    PISG A 1 A_Raise
    Loop
  Fire:
    PISG B 8
    Goto Ready
  }
}
`;

export function buildModeGunPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const type of [1, 2, 3, 4]) m.thing({ x: 200 + 128 * type, y: 256, angle: 90, type });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: "decorate.txt", data: DECORATE }]);
}

// [MGOOOOOO] What a weapon layer showed over a stretch of tics, picture and height, each once, by how often.
export function looksOf(reads) {
  const seen = new Map();
  for (const { replies: [r] } of reads) {
    const l = (r?.layers || []).find((x) => x.layer === 1);
    const name = l ? `${l.sprite}${String.fromCharCode(65 + l.frame)} at ${l.sy}` : "none";
    seen.set(name, (seen.get(name) || 0) + 1);
  }
  return [...seen].sort((a, b) => b[1] - a[1]).map(([name]) => name).join(", ");
}

// [MGOOOOOO] How many of a class are carried by anybody, as one game has it.
export const carried = (actors, cls) => actors.filter((a) => a.c === cls).length;

export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c, holder = set.clients.find((m) => m.role === "player"), eye = set.clients.find((m) => m.role === "observer"), lines = [];
  await cap.exec(holder.c, `give ${GUN}`, { quietMs: 60 });
  await cap.exec(holder.c, `use ${GUN}`, { quietMs: 60 });
  await cap.exec(eye.c, "spynext", { quietMs: 60 });
  await cap.waitTics(sc, 70);
  const show = async (m) => looksOf(await repliesEachTic(m.c, 35, [["player.layers", { player: holder.player }]]));
  const judge = async (m, when) => {
    const [want, got] = [await show(set.server), await show(m)];
    lines.push(`${got === want ? "PASS" : "FAIL"} ${label} ${who(m)} watching ${when} sees ${got}, the server ${want}`);
  };
  await judge(eye, "before a token");
  await cap.exec(holder.c, `give ${PLAIN}`, { quietMs: 60 });
  await cap.waitTics(sc, 35);
  await judge(eye, "a token given in front of them");
  const late = await addClient(set, { role: "late joiner" });
  await cap.waitInLevel(late.c);
  await cap.waitTics(sc, 35);
  // [MGOOOOOO] The next player to watch is the holder, the first in the game.
  await cap.exec(late.c, "spynext", { quietMs: 60 });
  await cap.waitTics(sc, 35);
  await judge(late, "a token given before they came");
  // [MGOOOOOO] For the status bar too, which goes by the watched player's items in every netcode.
  const known = carried(await actorRows(late.c, { all: true, owned: true }), PLAIN);
  lines.push(`${known === 1 ? "PASS" : "FAIL"} ${label} ${who(late)} knows of ${known} ${PLAIN}, the holder has 1`);
  // [MGOOOOOO] The old netcode tells neither such a token nor the state it leads to, the holder's own game included.
  if (config?.legacy) return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
  await cap.exec(holder.c, `give ${HIDDEN}`, { quietMs: 60 });
  await cap.waitTics(sc, 35);
  await judge(eye, "a token no client is told of");
  await judge(late, "a token no client is told of");
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "legacy", players: 1, observers: 1, legacy: true, serverCvars: { ...LEGACY_SERVER_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netweaponlook", wad: buildModeGunPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
