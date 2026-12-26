// [Kaori-Chani] Another player's rail, shot by a gun just switched to: exit 0 when the observer
// hears that gun's sound and marks the wall with its decal, not those of the gun put away.
//
// usage:  node scenarios/netrailswitch.mjs
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, result } from "../src/netacs.mjs";
import { LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";
import { parseDecalReport } from "./decalrules.mjs";

// [Kaori-Chani] Two guns, each with its own sound, and a decal on the second alone, so either's
// taken for the other's shows on the wall.
export const GUNS = [
  { cls: "ZxRailPlain", mark: "ZxRailPlainMark", sound: "zxrail/plain", lump: "ZXRLPLN" },
  { cls: "ZxRailScar", mark: "ZxRailScarMark", sound: "zxrail/scar", lump: "ZXRLSCR",
    decal: "BulletChip" },
];
// [Kaori-Chani] The switches, the tics a press lasts, the polls of a shot's sound, and the tics to
// the next switch, past the gun's own cycle and the link's delay.
export const SWITCHES = 16, PRESS_TICS = 8, POLLS = 8, GAP_TICS = 45;
export const CYCLE_TICS = 30, SOUND_SECONDS = 0.8;

const gun = ({ cls, mark, sound, decal }) => `actor ${mark}
{
	+NOINTERACTION
	States
	{
	Spawn:
		TNT1 A 35
		Loop
	}
}
actor ${cls} : Weapon
{
	Weapon.AmmoUse 0
	AttackSound "${sound}"
${decal ? `	Decal ${decal}\n` : ""}	States
	{
	Ready:
		PISG A 1 A_WeaponReady
		Loop
	Deselect:
		PISG A 1 A_Lower(128)
		Loop
	Select:
		PISG A 1 A_Raise(128)
		Loop
	Fire:
		PISG A 0 A_SpawnItemEx("${mark}", 0, 0, 32)
		PISG B ${CYCLE_TICS} A_RailAttack(1, 0, 0, "none", "none")
		Goto Ready
	}
}
`;
export const DECORATE = GUNS.map(gun).join("");
export const SNDINFO = GUNS.map((g) => `${g.sound} ${g.lump}\n`).join("");

export function buildRailSwitchPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 512, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 512], [448, 256], [640, 256]]);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: DECORATE },
    ...GUNS.map((g) => ({ name: `sounds/${g.lump}.wav`, data: silentWav(SOUND_SECONDS) })),
    { name: "SNDINFO", data: Buffer.from(SNDINFO, "latin1") }]);
}

// [Kaori-Chani] The guns whose sounds a listsoundchannels reply has playing.
export const heardIn = (text) => GUNS.filter((g) =>
  new RegExp(`^${g.sound} at \\(`, "m").test(String(text))).map((g) => g.cls);

// [Kaori-Chani] The switch and its one shot in a line, for the server to take in one tic, as these
// guns come up at once: a tic later and the observer has the new gun up before the shot. The wait
// runs both mid-tic, after its input went out, as a tic's switch is sent behind its input.
export const switchLine = (g) => `wait 0;use ${g.cls};+attack;wait ${PRESS_TICS};-attack`;

// [Kaori-Chani] The server's own fault in a switch: anything but one shot, and by that gun.
export function fixtureFaults(n, g, fired) {
  return GUNS.every((o) => fired[o.cls] === (o === g ? 1 : 0)) ? []
    : [`switch ${n}: the server shot ${GUNS.map((o) => `${o.cls} ${fired[o.cls]} times`)
      .join(" and ")}, so the fixture is invalid`];
}

// [Kaori-Chani] And the observer's: that gun's sound alone, and a mark just where it has a decal.
export function shotFaults(n, g, { heard, walls }) {
  const faults = [];
  if ((heard.length !== 1) || (heard[0] !== g.cls))
    faults.push(`switch ${n}: heard ${heard.join(" and ") || "no gun"} for ${g.cls}'s rail`);
  if ((walls > 0) !== !!g.decal)
    faults.push(`switch ${n}: ${walls} marks from ${g.cls}'s, which ${g.decal ? "has a" : "has no"}`
      + " decal");
  return faults;
}

export async function judgeNetplay(set, label, { config }, deps = {}) {
  const { exec = cap.exec, send = cap.send, waitTics = cap.waitTics,
    rows = (m) => actorRows(m.c, { all: true }) } = deps;
  const sc = set.server.c;
  const [player, observer] = set.clients;
  const marks = async () => {
    const all = await rows(set.server);
    return Object.fromEntries(GUNS.map((g) => [g.cls, all.filter((a) => a.c === g.mark).length]));
  };
  const wallsNow = async () => {
    const { walls } = parseDecalReport(await exec(observer.c, "fua_decal_report", { quietMs: 60 }));
    if (walls === null) throw new Error("the observer's fua_decal_report gave no live count");
    return walls;
  };
  for (const g of GUNS) await exec(player.c, `give ${g.cls}`);
  await exec(player.c, `use ${GUNS[1].cls}`);
  await waitTics(sc, GAP_TICS);
  const invalid = [], wrong = [];
  for (let n = 0; n < SWITCHES; ++n) {
    const g = GUNS[n % GUNS.length];
    const was = await marks(), wallsWas = await wallsNow();
    await send(player.c, switchLine(g));
    const heard = new Set();
    for (let p = 0; p < POLLS; ++p)
      for (const cls of heardIn(await exec(observer.c, "listsoundchannels", { quietMs: 60 })))
        heard.add(cls);
    await waitTics(sc, GAP_TICS);
    const now = await marks();
    invalid.push(...fixtureFaults(n, g,
      Object.fromEntries(GUNS.map((o) => [o.cls, now[o.cls] - was[o.cls]]))));
    wrong.push(...shotFaults(n, g, { heard: [...heard], walls: (await wallsNow()) - wallsWas }));
  }
  const r = result(label, [...invalid, ...(config.control ? [] : wrong)], config.control
    ? `the server shot each gun once a switch, the observer's reported: ${wrong.length} wrong`
    : `the observer heard and marked each of ${SWITCHES} rails as its own gun's`);
  return { ...r, line: r.line + ((config.control && wrong.length) ? `: ${wrong.join("; ")}` : "") };
}

// [Kaori-Chani] Legacy is the control, whose own clock runs the switch there; level 3 is judged on
// a LAN, with the observer's link jittered, and with it losing the snapshots a rail comes before.
const seats = { players: 1, observers: 1 };
export const JITTER_MS = 60, LOSS_PERCENT = 5;
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "legacy", ...seats, control: true, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", ...seats, serverCvars: level3 },
  { name: "snap3jitter", ...seats, jitter: `0,${JITTER_MS}`, serverCvars: level3 },
  { name: "snap3loss", ...seats, loss: `0,${LOSS_PERCENT}`, serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netrailswitch", wad: buildRailSwitchPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
