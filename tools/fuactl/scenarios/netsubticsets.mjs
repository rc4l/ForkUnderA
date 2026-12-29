// [Doruk-Aksoy] Speeds set in a level-3 netgame (features/subtic): exit 0 when each client reads a monster's See its own frame
// set to 2 and a monster's Melee the server's ACS set to 3, the player's client reads the Fire set on a weapon given in the
// same tic, again on a respawned body that a RESPAWN script gives it in its first tic, and all of them again after a hub's
// map is left and come back to, and each client makes as many markers of spawned actors whose last frame, under a tic,
// comes before their Stop as it does for their twins of whole tics, spawned beside them in the same tics.
//
// usage:  node scenarios/netsubticsets.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result, changeMap } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const ONE = 65536;
const GIVE_TRIES = 5;
const SET_ANIM_SPEED = 24120, GET_ANIM_SPEED = 24121;
// [Doruk-Aksoy] The speeds read: a monster's own frame sets its See, the server's ACS a monster's Melee and a weapon's Fire.
export const SELF = { actor: "ZxSetSelf", ed: 20601, tid: 61, phase: "See", speed: 2 };
export const SCRIPTED = { actor: "ZxSetScripted", ed: 20602, tid: 63, phase: "Melee", speed: 3 };
export const GUN = { cls: "ZxSetGun", phase: "Fire", speed: 2 };
// [Doruk-Aksoy] The spawned lanes: a frame long enough for a lost datagram to come again, then one of `tics` making a marker, then Stop.
export const ENDS = [
  { name: "whole", actor: "ZxSetEndWhole", tics: 1, x: 448 },
  { name: "frac", actor: "ZxSetEndFrac", tics: 0.5, x: 576 },
];
export const END_COUNT = 8, END_GAP = 5, END_Y = 192, END_STEP = 48, LEAD = 35;
export const HUB = ["MAP01", "MAP02"];
export const SET_SCRIPT = 1, ENDS_SCRIPT = 2, RESPAWN_SCRIPT = 3, GIVE_SCRIPT = 7, READ_SCRIPT = 20, GUN_SCRIPT = 21, SERVER_READ = 22;
export const READ_LOG = "zxset read", GUN_LOG = "zxset gun", GIVE_LOG = "zxset give";

const markOf = (lane) => `ZxSetMark_${lane.name}`;
// [Doruk-Aksoy] A read within this of the speed set, which a factor kept as its inverse can miss by a unit or two.
export const READ_SLACK = 4;
const near = (got, speed) => Math.abs(got - speed * ONE) <= READ_SLACK;
const SCRIPT_RESPAWN = 2;

// [Doruk-Aksoy] The monsters, plain actors so nothing wakes, and the gun, whose Fire nothing but the server's ACS speeds.
const DECORATE = `
actor ${SELF.actor} ${SELF.ed}
{
	Radius 16
	Height 56
	States
	{
	Spawn:
		TROO A -1 NoDelay A_fua_SetAnimSpeed("${SELF.phase}", ${SELF.speed})
		Stop
	}
}
actor ${SCRIPTED.actor} ${SCRIPTED.ed}
{
	Radius 16
	Height 56
	States
	{
	Spawn:
		TROO A -1
		Stop
	}
}
actor ${GUN.cls} : Weapon
{
	Weapon.AmmoUse 0
	Weapon.SlotNumber 3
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
		PISG B 1
		Goto Ready
	}
}
${ENDS.map((lane) => `actor ${lane.actor}
{
	Radius 8
	Height 16
	+NOGRAVITY
	States
	{
	Spawn:
		TROO A ${LEAD}
		TROO B ${lane.tics} A_SpawnItemEx("${markOf(lane)}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)
		Stop
	}
}
actor ${markOf(lane)}
{
	+CLIENTSIDEONLY
	+NOINTERACTION
	States
	{
	Spawn:
		TNT1 A 3000
		Stop
	}
}
`).join("")}`;

export const STRINGS = [" ", READ_LOG, GUN_LOG, GIVE_LOG, SELF.phase, SCRIPTED.phase, GUN.phase, GUN.cls, ...ENDS.map((l) => l.actor)];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const say = (words) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...words, PCD.PRINTNUMBER];
const reads = [...say(callFunc(GET_ANIM_SPEED, [S[SELF.phase], SELF.tid])), ...say(callFunc(GET_ANIM_SPEED, [S[SCRIPTED.phase], SCRIPTED.tid]))];
const logged = (log, words) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[log], PCD.PRINTSTRING, ...words, PCD.ENDLOG];
// [Doruk-Aksoy] The gun given to the activator and its Fire set, the set's answer logged.
const giveGun = [PCD.PUSHNUMBER, S[GUN.cls], PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY,
  ...logged(GIVE_LOG, say(callFunc(SET_ANIM_SPEED, [S[GUN.phase], GUN.speed * ONE, 0, S[GUN.cls]]))), PCD.TERMINATE];

// [Doruk-Aksoy] Script 1 sets the scripted monster's Melee; 2 spawns the end lanes; 7, NET, gives the activator the gun and sets its
// Fire in one tic, as 3 does for a body in its first tic; 20 and 21, CLIENTSIDE, log what a client reads, and 22 what the server does.
export const SCRIPTS = [
  { number: SET_SCRIPT, type: SCRIPT.CLOSED, code: [...callFunc(SET_ANIM_SPEED, [S[SCRIPTED.phase], SCRIPTED.speed * ONE, SCRIPTED.tid]),
    PCD.DROP, PCD.TERMINATE] },
  { number: ENDS_SCRIPT, type: SCRIPT.CLOSED, code: [...Array.from({ length: END_COUNT }, (_, i) => [...ENDS.flatMap((l) => [
    ...callFunc(ACSF.SpawnForced, [S[l.actor], l.x * ONE, (END_Y + END_STEP * i) * ONE, 0, 0, 0]), PCD.DROP]),
  PCD.DELAYDIRECT, END_GAP]).flat(), PCD.TERMINATE] },
  { number: GIVE_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.NET, code: giveGun },
  { number: RESPAWN_SCRIPT, type: SCRIPT_RESPAWN, code: giveGun },
  { number: READ_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, code: [...logged(READ_LOG, reads), PCD.TERMINATE] },
  { number: GUN_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE,
    code: [...logged(GUN_LOG, say(callFunc(GET_ANIM_SPEED, [S[GUN.phase], 0, S[GUN.cls]]))), PCD.TERMINATE] },
  { number: SERVER_READ, type: SCRIPT.CLOSED, code: [...logged(READ_LOG, reads), PCD.TERMINATE] },
];

// [Doruk-Aksoy] Both maps of one hub, each with the scripts; only MAP01 has the monsters.
export const MAPINFO = `cluster 1\n{\n\thub\n}\n\n${HUB.map((m) => `map ${m} "${m}"\n{\n\tcluster = 1\n\tnointermission\n}\n`).join("\n")}`;

export function buildMap(withMonsters) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 704, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[704, 384], [704, 640], [768, 512]]);
  if (withMonsters)
    for (const [mon, y] of [[SELF, 128], [SCRIPTED, 896]]) m.thing({ x: 192, y, angle: 0, type: mon.ed, id: mon.tid });
  return m;
}

export function buildSubticSetsPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([...HUB.map((map, i) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(i === 0), { behavior })) })),
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: Buffer.from(MAPINFO, "latin1") }]);
}

// [Doruk-Aksoy] The numbers of a log's last line after `prefix`, or null with none.
export function lastNumbers(text, prefix) {
  const got = [...String(text || "").matchAll(new RegExp(`${prefix} (-?\\d+(?: -?\\d+)*)`, "g"))].pop();
  return got ? got[1].split(" ").map(Number) : null;
}

// [Doruk-Aksoy] What a machine reads off the wanted speeds, as "the monster's See 1.00 for 2.00", `when` naming the moment.
export function readFaults(text, when) {
  const got = lastNumbers(text, READ_LOG);
  if (!got) return [`it logged no read ${when}`];
  return [[SELF, "its own frame's"], [SCRIPTED, "the server's ACS"]].map(([mon, by], i) => (near(got[i], mon.speed) ? null
    : `the ${mon.phase} ${by} set reads ${got[i]} for ${mon.speed * ONE} ${when}`)).filter(Boolean);
}

// [Doruk-Aksoy] The player's client's read of its gun's Fire off the server's speed.
export function gunFaults(text, when) {
  const got = lastNumbers(text, GUN_LOG);
  if (!got) return [`it logged no gun read ${when}`];
  return near(got[0], GUN.speed) ? [] : [`its gun's ${GUN.phase} reads ${got[0]} for ${GUN.speed * ONE} ${when}`];
}

// [Doruk-Aksoy] Each end lane's markers among a machine's rows, by lane name.
export const endCounts = (rows) => Object.fromEntries(ENDS.map((lane) => [lane.name, (rows || []).filter((r) => r.c === markOf(lane)).length]));

// [Doruk-Aksoy] A client's frac markers off its whole twin's, a spawn lost to a dropped datagram losing both; under half the whole
// lane's makes the fixture invalid.
export function endFaults(rows) {
  const n = endCounts(rows);
  if (n.whole < END_COUNT / 2) return [`it made ${n.whole} of the ${END_COUNT} whole lane's markers, so the fixture is invalid`];
  return n.frac === n.whole ? [] : [`it made ${n.frac} frac lane markers for the whole lane's ${n.whole}`];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  const faults = [];
  // [Doruk-Aksoy] A machine's log from here on, after a puke of `script` on it.
  const readOn = async (m, script) => {
    const at = readEngineLog(m.inst).length;
    await cap.exec(m.c, `puke ${script}`, { quietMs: 200 });
    await cap.waitTics(sc, 10);
    return readEngineLog(m.inst).slice(at);
  };
  const heard = cap.listen(sc);
  // [Doruk-Aksoy] The server's own reads first, so a client is held only to a set the server made.
  const serverRead = async (when) => {
    const at = heard.text().length;
    await cap.exec(sc, `puke ${SERVER_READ}`, { quietMs: 200 });
    await cap.waitTics(sc, 5);
    return readFaults(heard.text().slice(at), when).map((f) => `${who(set.server)}: ${f}, so the fixture is invalid`);
  };
  const clientReads = async (when) => {
    for (const m of set.clients) faults.push(...readFaults(await readOn(m, READ_SCRIPT), when).map((f) => `${who(m)}: ${f}`));
  };
  // [Doruk-Aksoy] The gun's read on the player's client once `act` has had the server give it and set its speed, `act` again while
  // the server logs no give, as a dropped packet loses a client's command.
  const give = async (when, act) => {
    const at = heard.text().length;
    const given = () => lastNumbers(heard.text().slice(at), GIVE_LOG);
    for (let n = 0; n < GIVE_TRIES && !given(); n++) {
      await act();
      await cap.waitTics(sc, 35);
    }
    if (given()?.[0] !== 1)
      faults.push(`${who(set.server)}: the gun's speed was never set ${when}, so the fixture is invalid`);
    faults.push(...gunFaults(await readOn(player, GUN_SCRIPT), when).map((f) => `${who(player)}: ${f}`));
  };

  await cap.exec(sc, `puke ${SET_SCRIPT}`, { quietMs: 100 });
  await cap.exec(sc, `puke ${ENDS_SCRIPT}`, { quietMs: 100 });
  await cap.waitTics(sc, END_COUNT * END_GAP + LEAD + 35);
  faults.push(...await serverRead("at the start"));
  await clientReads("at the start");
  for (const m of set.clients) faults.push(...endFaults(await actorRows(m.c, { all: true })).map((f) => `${who(m)}: ${f}`));
  const own = Object.values(endCounts(await actorRows(sc, { all: true }))).reduce((a, b) => a + b, 0);
  if (own) faults.push(`${who(set.server)}: it made ${own} markers, which only a client makes`);
  await give("given in the tic its speed was set", () => cap.exec(player.c, `puke ${GIVE_SCRIPT}`, { quietMs: 200 }));

  // [Doruk-Aksoy] A respawned player's new body gets the gun from the RESPAWN script, its speed set in the body's first tic.
  await give("on a respawned body", async () => {
    await cap.exec(player.c, "kill");
    await cap.waitTics(sc, 40);
    await cap.exec(player.c, "+use");
    await cap.waitTics(sc, 5);
    await cap.exec(player.c, "-use");
  });

  // [Doruk-Aksoy] Away to the hub's other map and back, which the server loads from its save of MAP01.
  for (const map of [HUB[1], HUB[0]]) faults.push(...(await changeMap(set, map)));
  await cap.waitTics(sc, 35);
  faults.push(...await serverRead("back from the hub's other map"));
  await clientReads("back from the hub's other map");
  faults.push(...gunFaults(await readOn(player, GUN_SCRIPT), "back from the hub's other map").map((f) => `${who(player)}: ${f}`));
  heard.off();
  return result(label, faults, "each client read the speeds a monster's frame and the server's ACS set, the gun's given in the tic "
    + "it was set, on a respawned body and back in a hub's map too, and made as many markers of a last frame under a tic as of its whole twin");
}

// [Doruk-Aksoy] Level 3 on a LAN, and at 100 ms losing 5% of packets each way.
const seats = { players: 1, observers: 1 };
const level3Cvars = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "snap3", ...seats, serverCvars: level3Cvars },
  { name: "snap3ping100loss5", ...seats, lag: "100,100", loss: "5,5", serverCvars: level3Cvars },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsubticsets", wad: buildSubticSetsPk3(), maps: [HUB[0]], configs: CONFIGS,
  judgeNetplay }), compareNetplay);
