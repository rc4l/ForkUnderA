// [Kaori-Chani] A player's shots on a client that isn't watching them: five single shots, five of
// the alternate fire, three weapons held through A_ReFire, one of them a loop of two one-tic
// states, and that one tapped, one held through Ready alone, and three whose Fire head, timed state
// and flash jump. Exit 0 when every CLIENTSIDE script a shot runs logs there once per shot the
// server fired, and none of the branch a jump left, on a jittered link and under sv_fastweapons
// too, the branch it took alone on a lossy one, and each single shot's two sounds, the weapon's own
// and one the server sends, play once and don't start over.
//
// usage:  node scenarios/netfirescripts.mjs
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, actorRows } from "../src/netacs.mjs";
import { readEngineLog, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const WEAPON = "ZxFirer", LOOPER = "ZxLooper", TWIN = "ZxTwin", MARK = "ZxFireMark";
export const PLAIN = "ZxPlain", HEADJUMP = "ZxHeadJump", MIDJUMP = "ZxMidJump";
export const FLASHJUMP = "ZxFlashJump";
export const WEAPONS = [LOOPER, TWIN, PLAIN, HEADJUMP, MIDJUMP, FLASHJUMP, WEAPON];
// [Kaori-Chani] A_PlayWeaponSound's, which each client plays for itself, and A_PlaySound's, which
// the server sends.
export const OWN = "zxfire/own", SENT = "zxfire/sent";
// [Kaori-Chani] Each script's argument by where it runs. The looper's one timed state is the state
// it refires into, so no record tells its held shots apart: the buttons alone do.
export const RUNS = {
  1: "Fire head", 2: "first Fire state", 3: "later Fire state",
  4: "AltFire head", 5: "first AltFire state", 6: "one-state loop",
  7: "two-state loop's first state", 8: "two-state loop's second state",
  9: "loop through Ready", 10: "before the head's jump", 11: "head jump's untaken",
  12: "head jump's branch head", 13: "head jump's branch state", 14: "before the timed jump",
  15: "timed jump's untaken", 16: "timed jump's branch head", 17: "timed jump's branch state",
  18: "before the flash's jump", 19: "flash jump's untaken", 20: "flash jump's branch head",
  21: "flash jump's branch state",
};
export const SHOTS = 5, PRESS_TICS = 4, SHOT_GAP = 45, HOLD_TICS = 105, SETTLE_TICS = 35, POLLS = 5;
// [Kaori-Chani] A shot's cycle outlasts its sounds, so two at once are a double, not two shots, and
// a jumping weapon's outlasts its press, and its flash.
export const SOUND_SECONDS = 0.6;
// [Kaori-Chani] A weapon's lowering and the next one's raise, 32 tics, and the link's delay.
export const SWITCH_TICS = 70;
// [Kaori-Chani] The lanes: the weapon, its button, the arguments it runs and the one it jumps past,
// exactly how many shots, or null where each press fires as many as the server makes of it, held
// once or tapped, and the branch's arguments, which a lossy link must run once too.
export const LANES = [
  { name: "single", weapon: WEAPON, button: "attack", args: [1, 2, 3], shots: SHOTS, sounds: true },
  { name: "alternate", weapon: WEAPON, button: "altattack", args: [4, 5], shots: SHOTS },
  { name: "held", weapon: WEAPON, button: "attack", args: [1, 2, 3], shots: null },
  { name: "held loop", weapon: LOOPER, button: "attack", args: [6], shots: null },
  { name: "held twin", weapon: TWIN, button: "attack", args: [7, 8], shots: null },
  { name: "tapped twin", weapon: TWIN, button: "attack", args: [7, 8], shots: null, taps: 20 },
  { name: "held plain", weapon: PLAIN, button: "attack", args: [9], shots: null },
  ...[["head jump", HEADJUMP, [10, 12, 13], 11, [12, 13]],
    ["timed jump", MIDJUMP, [14, 16, 17], 15, [16, 17]],
    ["flash jump", FLASHJUMP, [18, 20, 21], 19]].flatMap(([name, weapon, args, never, branch]) => [
    { name, weapon, button: "attack", args, never, branch, shots: SHOTS },
    { name: `held ${name}`, weapon, button: "attack", args, never, branch, shots: null }]),
];
export const TAP_GAP = 9;
// [Kaori-Chani] A tap as one console line, as a weapon that logs each tic outlasts exec's wait, and
// a press no slow machine holds into a second shot.
export const tapLine = (button) => `+${button};wait ${PRESS_TICS};-${button}`;

const call = (arg) => `A_ClientsideACSExecute("ZxFired", ${arg})`;
// [Kaori-Chani] The mark is the server's own spawn, which no client makes, so it counts the shots.
const mark = `A_SpawnItemEx("${MARK}", 0, 0, 32)`;
const weapon = (cls, order, states) => `actor ${cls} : Weapon
{
	Weapon.SelectionOrder ${order}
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
${states}
	}
}
`;
export const DECORATE = `actor ${MARK}
{
	+NOINTERACTION
	States
	{
	Spawn:
		TNT1 A 35
		Loop
	}
}
${weapon(WEAPON, 1, `	Fire:
		PISG A 0 ${call(1)}
		PISG A 0 ${mark}
		PISG A 0 A_PlayWeaponSound("${OWN}")
		PISG A 0 A_PlaySound("${SENT}", CHAN_AUTO)
		PISG B 4 ${call(2)}
		PISG C 12
		PISG B 4 ${call(3)}
		PISG A 4 A_ReFire
		Goto Ready
	AltFire:
		PISG A 0 ${call(4)}
		PISG A 0 ${mark}
		PISG D 8 ${call(5)}
		PISG E 16
		Goto Ready`)}${weapon(LOOPER, 2, `	Fire:
		PISG A 0 ${call(6)}
		PISG A 0 ${mark}
		PISG B 8
		PISG B 0 A_ReFire
		Goto Ready`)}${weapon(TWIN, 3, `	Fire:
		PISG A 0 ${mark}
		PISG B 1 ${call(7)}
		PISG C 1 ${call(8)}
		PISG C 0 A_ReFire
		Goto Ready`)}${weapon(PLAIN, 4, `	Fire:
		PISG A 0 ${mark}
		PISG B 8 ${call(9)}
		Goto Ready`)}${weapon(HEADJUMP, 5, `	Fire:
		PISG A 0 ${mark}
		PISG A 0 ${call(10)}
		PISG A 0 A_Jump(256, "Branch")
		PISG B 8 ${call(11)}
		PISG B 4 A_ReFire
		Goto Ready
	Branch:
		PISG C 0 ${call(12)}
		PISG C 24 ${call(13)}
		PISG C 4 A_ReFire
		Goto Ready`)}${weapon(MIDJUMP, 6, `	Fire:
		PISG A 0 ${mark}
		PISG B 4 ${call(14)}
		PISG C 4 A_Jump(256, "Branch")
		PISG C 6 ${call(15)}
		PISG B 4 A_ReFire
		Goto Ready
	Branch:
		PISG D 0 ${call(16)}
		PISG D 24 ${call(17)}
		PISG D 4 A_ReFire
		Goto Ready`)}${weapon(FLASHJUMP, 7, `	Fire:
		PISG A 0 ${mark}
		PISG B 4 A_GunFlash
		PISG BBBB 6 A_Light0
		PISG B 4 A_ReFire
		Goto Ready
	Flash:
		TNT1 A 2 ${call(18)}
		TNT1 A 0 A_Jump(256, "Spark")
		TNT1 A 2 ${call(19)}
		Stop
	Spark:
		TNT1 A 0 ${call(20)}
		TNT1 A 3 ${call(21)}
		Stop`)}`;

export const SNDINFO = `${OWN} zxfirown\n${SENT} zxfirsnt\n`;
const STRINGS = ["zxfired "];
const SCRIPTS = [{ name: "ZxFired", type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 1,
  code: [PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, 0, PCD.PRINTNUMBER,
    PCD.ENDLOG, PCD.TERMINATE] }];

export function buildFireScriptsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 256, angle: 90, type: 1 });
  m.thing({ x: 576, y: 256, angle: 90, type: 2 });
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "sounds/zxfirown.wav", data: silentWav(SOUND_SECONDS) },
    { name: "sounds/zxfirsnt.wav", data: silentWav(SOUND_SECONDS) },
    { name: "SNDINFO", data: Buffer.from(SNDINFO, "latin1") }]);
}

// [Kaori-Chani] How many times a log ran each argument.
export function runsIn(text) {
  const n = {};
  for (const [, arg] of String(text).matchAll(/zxfired (\d+)/g)) n[arg] = (n[arg] || 0) + 1;
  return n;
}

// [Kaori-Chani] The two sounds listsoundchannels shows playing, each channel's sample position.
export function playingIn(text) {
  const at = { [OWN]: [], [SENT]: [] };
  for (const [, name, sample] of String(text).matchAll(/^(zxfire\/\w+) at \(.*sample (\d+)/gm))
    at[name]?.push(Number(sample));
  return at;
}

// [Kaori-Chani] One shot's faults from its polls in order: neither lost, on two channels at once,
// nor started over, which its sample position going back shows.
export function shotSounds(polls) {
  const out = {};
  for (const name of [OWN, SENT]) {
    const counts = polls.map((p) => p[name].length);
    // [Kaori-Chani] A sound that has just ended reads 0 until its channel is freed.
    const ones = polls.map((p) => p[name]).filter((s) => s.length === 1 && s[0] > 0)
      .map((s) => s[0]);
    out[name] = { heard: counts.some((n) => n > 0), twice: counts.some((n) => n > 1),
      again: ones.some((s, i) => i > 0 && s < ones[i - 1]) };
  }
  return out;
}

// [Kaori-Chani] What is wrong with the sounds of a lane's single shots.
export function soundFaults(shots) {
  const faults = [];
  for (const [name, what] of [[OWN, "weapon's own"], [SENT, "sent"]]) {
    const count = (key) => shots.filter((s) => s[name][key]).length;
    const lost = shots.length - count("heard");
    if (lost) faults.push(`lost the ${what} sound of ${lost} of ${shots.length} shots`);
    if (count("twice")) faults.push(`played the ${what} sound twice in ${count("twice")} shots`);
    if (count("again")) faults.push(`started the ${what} sound over in ${count("again")} shots`);
  }
  return faults;
}

// [Kaori-Chani] A lane's own fault: the server didn't fire what it was asked to, under
// sv_fastweapons any number, as a shot there is over before its button is let go.
export function serverFaults(lane, fired, fast = false) {
  const shots = fast ? null : lane.shots;
  if ((shots !== null) ? (fired === shots) : (fired >= 2)) return [];
  return [`the server fired ${fired} ${lane.name} shots, not ${shots ?? "two or more"}, `
    + "so the fixture is invalid"];
}

// [Kaori-Chani] A client's script faults in a lane, each argument once per shot and none past a
// jump, on a lossy link a jump's branch alone, whose loss can cost a shot its frames. A control
// shows the scripts run there at all, its counts reported, and a jump's branch alone too, as legacy
// told of a jump at once puts the layer there past what Fire ran before it.
export function scriptFaults(lane, fired, runs, { control = false, loss = "" } = {}) {
  const faults = [];
  const args = loss ? lane.branch ?? [] : (control && lane.branch) || lane.args;
  for (const arg of args) {
    const n = runs[arg] || 0;
    if (control ? n > 0 : n === fired) continue;
    faults.push(`ran the ${RUNS[arg]} script ${n} times for ${fired} ${lane.name} shots`);
  }
  const past = runs[lane.never] || 0;
  if (past && !control && !loss)
    faults.push(`ran the ${RUNS[lane.never]} script ${past} times, where the server jumped`);
  return faults;
}

const marksOn = async (c) => (await actorRows(c, { all: true })).filter((a) => a.c === MARK).length;
const logged = (m) => readEngineLog(m.inst).length;
const pollSounds = async (m) =>
  playingIn(await cap.exec(m.c, "listsoundchannels", { quietMs: 60 }));

// [Kaori-Chani] One lane's shots: what the server fired, each client's runs, and the observer's
// sounds of each single shot.
async function fireLane(set, player, observer, lane) {
  const sc = set.server.c;
  await cap.exec(player.c, `use ${lane.weapon}`);
  await cap.waitTics(sc, SWITCH_TICS);
  const marks = await marksOn(sc);
  const from = set.clients.map(logged);
  const shots = [];
  const taps = lane.taps ?? (lane.sounds ? 0 : lane.shots ?? 0);
  for (let i = 0; i < taps; ++i) {
    await cap.send(player.c, tapLine(lane.button));
    await cap.waitTics(sc, PRESS_TICS + (lane.taps ? TAP_GAP : SHOT_GAP));
  }
  for (let i = 0; i < (taps ? 0 : lane.shots ?? 1); ++i) {
    await cap.exec(player.c, `+${lane.button}`, { quietMs: 60 });
    await cap.waitTics(sc, lane.shots === null ? HOLD_TICS : PRESS_TICS);
    await cap.exec(player.c, `-${lane.button}`, { quietMs: 60 });
    const polls = [];
    for (let p = 0; lane.sounds && p < POLLS; ++p) polls.push(await pollSounds(observer));
    if (lane.sounds) shots.push(shotSounds(polls));
    await cap.waitTics(sc, SHOT_GAP);
  }
  await cap.waitTics(sc, SETTLE_TICS);
  return { fired: (await marksOn(sc)) - marks, shots,
    runs: set.clients.map((m, i) => runsIn(readEngineLog(m.inst).slice(from[i]))) };
}

export async function judgeNetplay(set, label, { config }) {
  const player = set.clients.find((m) => m.role === "player");
  const observer = set.clients.find((m) => m.role === "observer");
  for (const cls of WEAPONS) await cap.exec(player.c, `give ${cls}`);
  const faults = [], counts = [];
  for (const lane of LANES) {
    const { fired, shots, runs } = await fireLane(set, player, observer, lane);
    faults.push(...serverFaults(lane, fired, config.fast));
    const seen = scriptFaults(lane, fired, runs[set.clients.indexOf(observer)], config);
    faults.push(...seen.map((f) => `the observer ${f}`));
    const heard = config.fast ? [] : soundFaults(shots);
    const report = config.control || config.loss;
    if (!report) faults.push(...heard.map((f) => `the observer ${f}`));
    const row = (n) => lane.args.map((arg) => n[arg] || 0).join("/")
      + (lane.never ? ` past the jump ${n[lane.never] || 0}` : "");
    counts.push(`${lane.name} the server ${fired}, `
      + set.clients.map((m, i) => `${who(m)} ${row(runs[i])}`).join(", ")
      + (report && heard.length ? ` (the observer ${heard.join(", ")})` : ""));
  }
  const r = result(label, faults, config.control ? "the observer ran every script"
    : config.loss ? "the observer ran each jump's branch once a shot"
    : `the observer ran each script once a shot${config.fast ? ""
      : " and heard each single shot's two sounds once"}`);
  return { ...r, line: `${r.line}; shots and script runs: ${counts.join("; ")}` };
}

// [Kaori-Chani] Legacy is the control, whose counts are reported, a client's own clock there free
// to run a shot short or over; level 3 is judged, on a LAN, at 100 ms, with the observer's link
// jittered, whose records come late and several to a tic, with sv_fastweapons at its fastest,
// where a single shot's sounds overlap the next's and aren't judged, and with that link losing
// packets, where a jump can come after the record that includes it.
const seats = { players: 1, observers: 1 };
export const JITTER_MS = 60, LOSS_PERCENT = 5;
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "legacy", ...seats, control: true, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", ...seats, serverCvars: level3 },
  { name: "snap3ping100", ...seats, lag: "100,100", serverCvars: level3 },
  { name: "snap3jitter", ...seats, jitter: `0,${JITTER_MS}`, serverCvars: level3 },
  { name: "snap3fast", ...seats, fast: true, serverCvars: { ...level3, sv_fastweapons: 2 } },
  { name: "snap3loss", ...seats, loss: `0,${LOSS_PERCENT}`, serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netfirescripts", wad: buildFireScriptsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
