// [Kaori-Chani] How long an observer watching a player sees each of their weapon's frames, held
// through states of 1, 2, 4 and 7 tics, against the server's own, on a clean and a jittered link.
// Exit 0 when the holds are each off their state's tics by less than MAX_OFF of one on average,
// and no more than MAX_FAR of them by 2 or more.
//
// usage:  node scenarios/netweaponframes.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { actorRows, result, repliesEachTic } from "../src/netacs.mjs";
import { atLevel3, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const WEAPON = "ZxFrameGun";
// [Kaori-Chani] The fire's frames in order, B first, each with its state's tics.
export const FRAMES = [1, 2, 4, 7];
export const FIRST_FRAME = 1, PS_WEAPON = 1;
export const SWITCH_TICS = 70, LEAD_TICS = 35, READ_TICS = 420, MIN_HOLDS = 15;
// [Kaori-Chani] A client that holds records back still shows two in one tic at times. At 60 ms of
// jitter it was 0.05 to 0.39 tics off a hold with none off by 2 or more, and one that holds none
// back 0.47 to 0.67 with 2 to 10 (runner, five runs and three).
export const MAX_OFF = 0.5, MAX_FAR = 1;
export const DECORATE = `actor ${WEAPON} : Weapon
{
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
${FRAMES.map((t, i) => `\t\tPISG ${"BCDE"[i]} ${t}`).join("\n")}
		PISG A 0 A_ReFire
		Goto Ready
	}
}
`;

export function buildWeaponFramesPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 256, angle: 90, type: 1 });
  m.thing({ x: 576, y: 256, angle: 90, type: 2 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] The weapon layer's frame on each tic read, null where it shows none.
export const framesOf = (reads) => reads.map(({ tic, replies: [reply] }) => ({ tic,
  frame: reply?.layers?.find((l) => l.layer === PS_WEAPON)?.frame ?? null }));

// [Kaori-Chani] The frames' holds over tics read in a row, but the first and last of each run of
// them, which the reading cut: each frame's lengths, 0 for one the layer passed without showing.
export function holdsOf(seen) {
  const holds = FRAMES.map(() => []);
  const count = FRAMES.length;
  const indexOf = (frame) => (frame === null ? -1 : frame - FIRST_FRAME);
  let run = null, whole = false;
  const start = (s) => { run = { frame: s.frame, tics: 1, last: s.tic }; };
  for (const s of seen) {
    if (run === null || s.tic !== run.last + 1) {
      start(s);
      whole = false;
      continue;
    }
    if (s.frame === run.frame) {
      run.tics++;
      run.last = s.tic;
      continue;
    }
    const from = indexOf(run.frame), to = indexOf(s.frame);
    if (whole && from >= 0 && from < count) holds[from].push(run.tics);
    // [Kaori-Chani] A frame outside the fire's, such as Ready's, passes none.
    if (from >= 0 && from < count && to >= 0 && to < count)
      for (let f = (from + 1) % count; f !== to; f = (f + 1) % count) holds[f].push(0);
    start(s);
    whole = true;
  }
  return holds;
}

// [Kaori-Chani] A frame's holds sorted against its state's tics.
export function sortHolds(holds, tics) {
  const n = (test) => holds.filter(test).length;
  return { holds: holds.length, exact: n((h) => h === tics), never: n((h) => h === 0),
    far: n((h) => h > 0 && Math.abs(h - tics) >= 2),
    off: holds.reduce((sum, h) => sum + Math.abs(h - tics), 0) };
}

// [Kaori-Chani] The tics a hold is off its state's length by, over every frame's.
export const meanOff = (sorted) => sorted.reduce((sum, s) => sum + s.off, 0)
  / Math.max(1, sorted.reduce((sum, s) => sum + s.holds, 0));

export const sortText = (sorted) => FRAMES.map((t, i) => `${t}-tic ${sorted[i].exact}/`
  + `${sorted[i].holds} exact, ${sorted[i].never} never shown, ${sorted[i].far} off by 2 or more`)
  .join("; ");

// [Kaori-Chani] A run's faults: figures that are worthless, from a server whose own frames aren't
// their states' length, too few holds read or an observer that isn't watching; and uneven holds.
export function frameFaults(server, observer, watching) {
  const faults = [];
  const say = (f) => faults.push(`${f}, so the fixture is invalid`);
  if (!watching) say("the observer isn't watching the player");
  FRAMES.forEach((t, i) => {
    if (server[i].holds < MIN_HOLDS) say(`the server showed ${server[i].holds} ${t}-tic holds`);
    else if (server[i].exact < server[i].holds)
      say(`the server held ${server[i].holds - server[i].exact} ${t}-tic frames another length`);
    if (observer[i].holds < MIN_HOLDS)
      say(`the observer showed ${observer[i].holds} ${t}-tic holds`);
  });
  const far = observer.reduce((sum, s) => sum + s.far, 0);
  if (faults.length === 0 && (meanOff(observer) >= MAX_OFF || far > MAX_FAR))
    faults.push(`the weapon's frames are off by ${meanOff(observer).toFixed(2)} tics a hold, `
      + `${far} of them by 2 or more`);
  return faults;
}

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  const observer = set.clients.find((m) => m.role === "observer");
  const level3 = atLevel3(config);
  await cap.exec(player.c, `give ${WEAPON}`);
  await cap.exec(player.c, `use ${WEAPON}`);
  await cap.exec(observer.c, "spynext");
  await cap.waitTics(sc, SWITCH_TICS);
  // [Kaori-Chani] At level 3 a client keeps no mirror of the player it watches.
  const rows = await actorRows(observer.c, { players: true, mirrors: true });
  const watching = !level3 || !rows.some((r) => r.player === player.player && r.mirror);
  await cap.exec(player.c, "+attack", { quietMs: 60 });
  await cap.waitTics(sc, LEAD_TICS);
  const [s, o] = (await Promise.all([sc, observer.c].map((c) => repliesEachTic(c, READ_TICS,
    [["player.layers", { player: player.player }]]))))
    .map((reads) => holdsOf(framesOf(reads)).map((h, i) => sortHolds(h, FRAMES[i])));
  await cap.exec(player.c, "-attack", { quietMs: 60 });
  const r = result(label, frameFaults(s, o, watching), "the weapon's frames are held evenly");
  return { ...r, line: `${r.line}; the observer ${meanOff(o).toFixed(2)} tics off a hold, `
    + sortText(o) };
}

// [Kaori-Chani] Legacy, whose clients run the weapon on their own clock, is the control.
export const JITTER_MS = 60;
const seats = { players: 1, observers: 1 };
const jitter = `0,${JITTER_MS}`;
const level3Cvars = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "legacy", ...seats, serverCvars: LEGACY_SERVER_CVARS },
  { name: "legacyjitter", ...seats, jitter, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", ...seats, serverCvars: level3Cvars },
  { name: "snap3jitter", ...seats, jitter, serverCvars: level3Cvars },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netweaponframes", wad: buildWeaponFramesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
