// [Kaori-Chani] A player fires five single shots, then holds fire through A_ReFire: exit 0 when the
// other client holds each client-side casing once per shot the server fired, none lost or doubled.
//
// usage:  node scenarios/netweaponspawns.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, actorRows } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const WEAPON = "ZxCaser", MARK = "ZxShotMark";
// [Kaori-Chani] Fire's zero-tic head, its first timed state, a later one, and the Flash layer's.
export const CASINGS = [
  { cls: "ZxCasingHead", where: "Fire head" },
  { cls: "ZxCasingFirst", where: "first Fire state" },
  { cls: "ZxCasingLater", where: "later Fire state" },
  { cls: "ZxCasingFlash", where: "Flash" },
];
export const CLASSES = [MARK, ...CASINGS.map((c) => c.cls)];
export const SHOTS = 5, PRESS_TICS = 4, SHOT_GAP = 35, HOLD_TICS = 70, SETTLE_TICS = 35;

const spawn = (cls, flags) => `A_SpawnItemEx("${cls}", 0, 0, 32, 0, 0, 0, 0${flags})`;
const casing = (cls) => `actor ${cls}\n{\n\t+NOINTERACTION\n\tStates\n\t{\n\tSpawn:\n`
  + "\t\tTNT1 A 35\n\t\tLoop\n\t}\n}\n";
// [Kaori-Chani] The mark is the server's own spawn, which no client makes, so it counts the shots.
export const DECORATE = `${CLASSES.map(casing).join("")}actor ${WEAPON} : Weapon
{
	Weapon.SelectionOrder 1
	Weapon.AmmoUse 0
	States
	{
	Ready:
		PISG A 1 A_WeaponReady
		Loop
	Deselect:
		PISG A 1 A_Lower
		Loop
	Select:
		PISG A 1 A_Raise
		Loop
	Fire:
		PISG A 0 ${spawn(CASINGS[0].cls, ", SXF_CLIENTSIDE")}
		PISG A 0 ${spawn(MARK, "")}
		PISG A 0 A_GunFlash
		PISG B 4 ${spawn(CASINGS[1].cls, ", SXF_CLIENTSIDE")}
		PISG C 4
		PISG B 4 ${spawn(CASINGS[2].cls, ", SXF_CLIENTSIDE")}
		PISG A 4 A_ReFire
		Goto Ready
	Flash:
		PISF A 4 Bright ${spawn(CASINGS[3].cls, ", SXF_CLIENTSIDE")}
		Stop
	}
}
`;

export function buildWeaponSpawnsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 256, angle: 90, type: 1 });
  m.thing({ x: 768, y: 256, angle: 90, type: 2 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] A lane's faults: the server's marks are its shots, `shots` exactly where given or
// else at least two, and the observer holds as many of each casing.
export function laneFaults(lane, shots, server, observer) {
  const faults = [];
  const n = server[MARK] || 0;
  if ((shots !== null) ? (n !== shots) : (n < 2))
    faults.push(`the server fired ${n} shots in the ${lane} lane, not ${shots ?? "two or more"}, `
      + "so the fixture is invalid");
  for (const c of CASINGS) {
    const o = observer[c.cls] || 0;
    const of = `of the ${lane} lane's ${n} ${c.where} casings`;
    if (o < n) faults.push(`the observer lost ${n - o} ${of}`);
    if (o > n) faults.push(`the observer doubled ${o - n} ${of}`);
  }
  return faults;
}

// [Kaori-Chani] The counts for the PASS and FAIL lines, each machine's by lane.
export function countsText(lanes) {
  const row = (k) => CLASSES.map((cls) => k[cls] || 0).join("/");
  return lanes.map(([lane, m]) => `${lane} ${m.map(([name, k]) => `${name} ${row(k)}`).join(", ")}`)
    .join("; ");
}

const countOn = async (c) => {
  const counts = {};
  for (const a of await actorRows(c, { all: true }))
    if (CLASSES.includes(a.c)) counts[a.c] = (counts[a.c] || 0) + 1;
  return counts;
};
const minus = (a, b) => Object.fromEntries(CLASSES.map((k) => [k, (a[k] || 0) - (b[k] || 0)]));

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const [player] = set.clients;
  const members = [set.server, ...set.clients];
  const counts = () => Promise.all(members.map((m) => countOn(m.c)));
  await cap.exec(player.c, `give ${WEAPON}`);
  await cap.exec(player.c, `use ${WEAPON}`);
  await cap.waitTics(sc, SETTLE_TICS);
  const before = await counts();
  for (let i = 0; i < SHOTS; ++i) {
    await cap.exec(player.c, "+attack", { quietMs: 60 });
    await cap.waitTics(sc, PRESS_TICS);
    await cap.exec(player.c, "-attack", { quietMs: 60 });
    await cap.waitTics(sc, SHOT_GAP);
  }
  const single = await counts();
  await cap.exec(player.c, "+attack", { quietMs: 60 });
  await cap.waitTics(sc, HOLD_TICS);
  await cap.exec(player.c, "-attack", { quietMs: 60 });
  await cap.waitTics(sc, SETTLE_TICS);
  const held = await counts();
  const lanes = [["single", single.map((k, i) => minus(k, before[i]))],
    ["held", held.map((k, i) => minus(k, single[i]))]];
  const observer = members.findIndex((m) => m.role === "observer");
  const faults = [...laneFaults("single", SHOTS, lanes[0][1][0], lanes[0][1][observer]),
    ...laneFaults("held", null, lanes[1][1][0], lanes[1][1][observer])];
  const r = result(label, faults, "the observer held each casing once per shot the server fired");
  return { ...r, line: `${r.line}; ${CLASSES.join("/")}: `
    + countsText(lanes.map(([lane, k]) => [lane, members.map((m, i) => [who(m), k[i]])])) };
}

// [Kaori-Chani] Legacy as the control, MovePlayer carrying the shooter's buttons, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netweaponspawns", wad: buildWeaponSpawnsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
