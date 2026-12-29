// [MGOOOOOO] Missiles a player on a server fires point-blank (features/sticky, features/burrow): a dart from each player action that turns its missile after the spawn, stuck to a shut door that then opens, and a drill, straight and turned, sunk into a wall: exit 0 when every client draws its copy where the server's is, as it does for the same missile fired by A_CustomMissile.
//
// usage:  node scenarios/netpointblank.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { trigger } from "../src/flipcases.mjs";
import { drawnRows } from "./netburrow.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const DOOR = { texturetop: "BIGDOOR2" };
const DOOR_TAG = 8;
const FACE = 512;

// [MGOOOOOO] A west room, a shut door from 512 to 576 and a room past it.
function doorMap(m) {
  const west = m.sector(ROOM), door = m.sector({ ...ROOM, heightceiling: 0, id: DOOR_TAG }), east = m.sector(ROOM);
  m.wall(0, 0, 0, 512, west, WALL);
  m.wall(0, 512, FACE, 512, west, WALL);
  m.opening(FACE, 512, FACE, 0, west, door, DOOR, DOOR);
  m.wall(FACE, 0, 0, 0, west, WALL);
  m.wall(FACE, 512, 576, 512, door, WALL);
  m.opening(576, 512, 576, 0, door, east, DOOR, DOOR);
  m.wall(576, 0, FACE, 0, door, WALL);
  m.wall(576, 512, 1088, 512, east, WALL);
  m.wall(1088, 512, 1088, 0, east, WALL);
  m.wall(1088, 0, 576, 0, east, WALL);
}

// [MGOOOOOO] Two rooms with a 128 wall between them.
function wallMap(m) {
  m.room(0, 0, FACE, 512, ROOM, () => ({ side: WALL }));
  m.room(FACE + 128, 0, 1400, 512, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] Each map: how it is built, the missile's class, the control's trigger and the point-blank one's, whether the door opens after, and what is compared.
export const MAPS = {
  MAP01: { title: "A dart on a door", build: doorMap, cls: "ZXNetDart", items: { control: "ZXFireDartCustom", A_FireCustomMissile: "ZXFireDartPlayer", A_FireBullets: "ZXFireDartBullet", A_WeaponProjectile: "ZXFireDartWeapon" }, door: true, at: 60 },
  MAP02: { title: "A drill into a wall", build: wallMap, cls: "ZXNetDrill", items: { control: "ZXFireDrillCustom", A_FireCustomMissile: "ZXFireDrillPlayer", "A_FireCustomMissile, turned 20": "ZXFireDrillTurned" }, at: 14 },
};

// [MGOOOOOO] Long enough to be read, gone before the next is fired.
const LIFE = 90;
const missile = (name, body) => `\nActor ${name}\n{\n  Projectile\n  Radius 12\n  Height 8\n  Damage (1)\n${body}\n  States\n  {\n  Spawn:\n    BAL1 A ${LIFE}\n    Stop\n  Stick:\n    BAL1 B ${LIFE}\n    Stop\n  Burrow:\n    BAL1 C ${LIFE}\n    Stop\n  Death:\n    TNT1 A 1\n    Stop\n  }\n}\n`;
const DECORATE = [
  missile("ZXNetDart", "  Speed 16\n  +STICKY"),
  missile("ZXNetDrill", "  Speed 20\n  +CANBURROW\n  BurrowDistance 256\n  BurrowEnterTime 20"),
  trigger("ZXFireDartPlayer", 'A_FireCustomMissile("ZXNetDart", 0, 0)'),
  trigger("ZXFireDartCustom", 'A_CustomMissile("ZXNetDart", 32, 0, 0, CMF_AIMDIRECTION)'),
  trigger("ZXFireDartBullet", 'A_FireBullets(0, 0, 1, 0, "BulletPuff", 0, 0, "ZXNetDart", 0)'),
  trigger("ZXFireDartWeapon", 'A_WeaponProjectile("ZXNetDart")'),
  trigger("ZXFireDrillTurned", 'A_FireCustomMissile("ZXNetDrill", 20, 0)'),
  trigger("ZXFireDrillPlayer", 'A_FireCustomMissile("ZXNetDrill", 0, 0)'),
  trigger("ZXFireDrillCustom", 'A_CustomMissile("ZXNetDrill", 32, 0, 0, CMF_AIMDIRECTION)'),
].join("");

export function buildPk3() {
  const maps = Object.keys(MAPS);
  const lump = (map) => {
    const m = new UdmfMap();
    MAPS[map].build(m);
    m.thing({ x: 495.5, y: 256, angle: 0, type: 1 });
    m.thing({ x: 64, y: 64, angle: 0, type: 2 });
    return wad(mapLumps(map, m, { behavior: acsScripts([
      { number: 1, open: false, code: [...callSpecial(SPECIAL.Door_Open, [DOOR_TAG, 64, 0]), PCD.TERMINATE] },
      { number: 2, open: false, code: [...callSpecial(SPECIAL.Door_Close, [DOOR_TAG, 64, 0]), PCD.TERMINATE] }], [], { enhanced: true }) }));
  };
  return pk3([...maps.map((map) => ({ name: `maps/${map}.wad`, data: lump(map) })), { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") }]);
}

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];
const show = (a) => (a ? `(${a.x.toFixed(1)}, ${a.y.toFixed(1)}, ${a.z.toFixed(1)}) frame ${a.sprite}${a.mirror ? " mirror" : ""}` : "none");

// [MGOOOOOO] How far a copy still moving may be from the server's, a client a few tics behind included; one left at the face is 17 off and never in the missile's Burrow frame.
const NEAR = 12;
export function judgeCopies(server, copies) {
  let bad = server ? 0 : 1;
  const notes = copies.map(({ role, drawn, legacy }) => {
    const off = server && drawn ? Math.hypot(server.x - drawn.x, server.y - drawn.y, server.z - drawn.z) : Infinity;
    if (!(off < NEAR && drawn.sprite === server.sprite)) bad++;
    return `${role} draws ${show(drawn)}, ${off.toFixed(1)} off${drawn && drawn.mirror ? `, its hidden copy ${show(legacy)}` : ""}`;
  });
  return { bad, notes };
}

// [MGOOOOOO] The player at the face fires each trigger in turn, every machine's copy read at the same tic, as a client draws it and as its legacy copy stands.
export async function judgeNetplay(set, label, { map }) {
  const { cls, items, door, at } = MAPS[map];
  const sc = set.server.c;
  const player = set.clients.find((c) => c.role === "player").c;
  const lines = [];
  let failed = 0;
  // [MGOOOOOO] The clients' first tics in a map are their slowest.
  await cap.waitTics(sc, 35);
  for (const [what, item] of Object.entries(items)) {
    await cap.exec(player, `give ${item}`, { quietMs: 30 });
    if (door) { await cap.waitTics(sc, 6); await cap.exec(sc, "puke 1", { quietMs: 30 }); }
    await cap.waitTics(sc, at);
    const [server, ...clients] = await Promise.all([actorsOf(sc), ...set.clients.map((c) => actorsOf(c.c, { mirrors: 1 }))]);
    const s = server.find((a) => a.c === cls);
    const copies = clients.map((rows, i) => ({ role: set.clients[i].role, drawn: drawnRows(rows).find((a) => a.c === cls), legacy: rows.find((a) => a.c === cls && !a.mirror) }));
    const { bad, notes } = judgeCopies(s, copies);
    lines.push(`${bad ? "FAIL" : "PASS"} ${label} ${what}: server ${show(s)}; ${notes.join("; ")}`);
    if (bad) failed++;
    if (door) await cap.exec(sc, "puke 2", { quietMs: 30 });
    await cap.waitTics(sc, LIFE + 25 - at);
  }
  return { lines, failed };
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  // [Kaori-Chani] Fired in the present, since the drill is read 14 tics on, while it still sinks
  // in, and extra tics would have it moving by then.
  { name: "snap", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, sv_unlaggedmissiles: 0 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netpointblank", wad: buildPk3(), maps: Object.keys(MAPS), configs: CONFIGS, judgeNetplay }), compareNetplay);
