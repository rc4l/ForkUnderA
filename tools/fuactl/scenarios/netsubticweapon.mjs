// [Doruk-Aksoy] Weapon frames shorter than a tic in a level-3 netgame (features/subtic): exit 0 when the player's own client
// and an observer watching them each show every frame of a held fire for as many tics' ends as the server does, for a
// weapon of 0.75- and 1.5-tic frames beside its whole-tic twin (both show each frame for one tic a shot), a weapon the
// server's ACS plays at 2, read once the speed has had time to reach the clients, a weapon that sets its Fire to 2
// and back to 1 on every other shot, its twin whose Ready the server's ACS sets, so the server tells its Fire too, and
// one whose class plays its 2-tic frames at 2.
//
// usage:  node scenarios/netsubticweapon.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { result, repliesEachTic } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const LETTERS = "BCDE", PS_WEAPON = 1, FIRST_FRAME = 1;
// [Doruk-Aksoy] Each weapon's fire, a shot of four frames with their tics (two shots for one whose speed flips), and the
// phase and speed a server script sets on it.
export const WEAPONS = [
  { name: "whole", cls: "ZxSubGunWhole", shots: [{ tics: [1, 1, 1, 1] }] },
  { name: "frac", cls: "ZxSubGunFrac", shots: [{ tics: [0.75, 0.75, 1.5, 1] }] },
  { name: "sped", cls: "ZxSubGunSped", shots: [{ tics: [1, 1, 1, 1] }], set: { phase: "Fire", speed: 2 } },
  { name: "flip", cls: "ZxSubGunFlip", shots: [{ tics: [1, 1, 1, 1], speed: 2 }, { tics: [1, 1, 1, 1], speed: 1 }] },
  // [Doruk-Aksoy] The flip with its Ready set by the server's ACS: the server then tells the frame-set Fire too, which the client's own newer flip must outlive.
  { name: "rflip", cls: "ZxSubGunReadyFlip", shots: [{ tics: [1, 1, 1, 1], speed: 2 }, { tics: [1, 1, 1, 1], speed: 1 }],
    set: { phase: "Ready", speed: 2 } },
  // [Doruk-Aksoy] 2-tic frames its class plays at 2, which every client knows, so each shows a tic.
  { name: "csped", cls: "ZxSubGunClassSped", shots: [{ tics: [2, 2, 2, 2] }], classSpeed: 2 },
];
export const SWITCH_TICS = 70, SETTLE_TICS = 70, LEAD_TICS = 35, READ_TICS = 210, REST_TICS = 35;
// [Doruk-Aksoy] How far a client's share of the tics a frame shows may stray from the server's, and the server's from the
// shot's own, which a read cut at either end moves by a tic or two.
export const MAX_SHARE_OFF = 0.08, MAX_SERVER_OFF = 0.03;
export const SPEED_SCRIPT = 5;

// [Doruk-Aksoy] A shot's frames, its speed set first when it has one of its own.
const shotStates = (shot) => [
  ...(shot.speed ? [`\t\tPISG A 0 A_fua_SetAnimSpeed("Fire", ${shot.speed})`] : []),
  ...shot.tics.map((t, i) => `\t\tPISG ${LETTERS[i]} ${t}`)];

export const weaponDecorate = (w) => `actor ${w.cls} : Weapon
{
	${w.classSpeed ? `fua_AnimSpeed "Fire", ${w.classSpeed}` : ""}
	Weapon.AmmoUse 0
	Weapon.SlotNumber ${WEAPONS.indexOf(w) + 3}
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
${w.shots.flatMap(shotStates).join("\n")}
		PISG A 0 A_ReFire
		Goto Ready
	}
}
`;
export const DECORATE = WEAPONS.map(weaponDecorate).join("");

// [Doruk-Aksoy] The speed a server script gives a weapon's Fire, 0 for none.
export const fireSpeed = (w) => (w.set?.phase === "Fire" ? w.set.speed : 0);

// [Doruk-Aksoy] The frame a held fire shows at each tic's end, the shots repeated: a frame starts on the tic its start
// falls in or the next, so one shorter than a tic can be passed through and never shown.
export function ticEndFrames(w, tics) {
  const steps = w.shots.flatMap((shot) => shot.tics.map((t, i) => ({ frame: FIRST_FRAME + i,
    length: t / (shot.speed || fireSpeed(w) || w.classSpeed || 1) })));
  const shown = [];
  let at = 0, k = 0, current = null;
  for (let tic = 0; tic < tics; tic += 1) {
    while (Math.ceil(at - 1e-9) <= tic) {
      current = steps[k].frame;
      at += steps[k].length;
      k = (k + 1) % steps.length;
    }
    shown.push(current);
  }
  return shown;
}

// [Doruk-Aksoy] Each fire frame's share of the tics read, the frames outside the fire's left out of the count.
export function shares(frames) {
  const fire = frames.filter((f) => f >= FIRST_FRAME && f < FIRST_FRAME + LETTERS.length);
  return [...LETTERS].map((_, i) => fire.filter((f) => f === FIRST_FRAME + i).length / Math.max(1, fire.length));
}

// [Doruk-Aksoy] The frames two shares stray on by more than `limit`, as "C 0.25 for 0.00".
export const shareFaults = (want, got, limit) => [...LETTERS]
  .map((l, i) => (Math.abs(got[i] - want[i]) > limit ? `${l} ${got[i].toFixed(2)} for ${want[i].toFixed(2)}` : null))
  .filter(Boolean);

// [Doruk-Aksoy] The weapon layer's frame on each tic read, null where it shows none.
export const framesOf = (reads) => reads.map(({ replies: [reply] }) => reply?.layers?.find((l) => l.layer === PS_WEAPON)?.frame ?? null);

// [Doruk-Aksoy] Whether a player.layers reply shows the player holding a weapon of this class.
export const holds = (reply, cls) => reply?.layers?.find((l) => l.layer === PS_WEAPON)?.owner === cls;

// [Doruk-Aksoy] One weapon's faults: the server's own shares against the shot's, then each client's against the server's.
export function weaponFaults(w, server, clients) {
  const own = shareFaults(shares(ticEndFrames(w, server.length)), shares(server), MAX_SERVER_OFF);
  if (own.length) return [`the server's ${w.name} fire shows ${own.join(", ")}, so the fixture is invalid`];
  return clients.flatMap(({ who, frames }) => {
    const off = shareFaults(shares(server), shares(frames), MAX_SHARE_OFF);
    return off.length ? [`${who}'s ${w.name} fire shows ${off.join(", ")} of the server's`] : [];
  });
}

// [Doruk-Aksoy] Scripts from 5 on, NET so the player's client can puke them: each set weapon's phase set to its speed, by its own script.
const setWeapons = WEAPONS.filter((w) => w.set);
export const scriptOf = (w) => SPEED_SCRIPT + setWeapons.indexOf(w);
export const SPEED_LOG = "zxsubw speed";
export const STRINGS = ["Fire", setWeapons[0].cls, SPEED_LOG, " ", ...new Set([...setWeapons.slice(1).map((w) => w.cls),
  ...setWeapons.map((w) => w.set.phase).filter((p) => p !== "Fire")])];
export const SCRIPTS = setWeapons.map((w) => ({ number: scriptOf(w), type: SCRIPT.CLOSED, flags: SCRIPTF.NET,
  code: [PCD.BEGINPRINT, PCD.PUSHNUMBER, STRINGS.indexOf(SPEED_LOG), PCD.PRINTSTRING, PCD.PUSHNUMBER, STRINGS.indexOf(" "),
    PCD.PRINTSTRING, ...callFunc(24120, [STRINGS.indexOf(w.set.phase), Math.round(w.set.speed * 65536), 0, STRINGS.indexOf(w.cls)]),
    PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE] }));
export const SEND_TRIES = 5;

export function buildSubticWeaponPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 256, angle: 90, type: 1 });
  m.thing({ x: 576, y: 256, angle: 90, type: 2 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
    { name: "decorate.txt", data: DECORATE }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  const observer = set.clients.find((m) => m.role === "observer");
  await cap.exec(observer.c, "spynext");
  const faults = [];
  const lines = [];
  for (const w of WEAPONS) {
    // [Doruk-Aksoy] A client's give can be lost with its packet, so it is sent again until the client holds the weapon; a lost switch the server makes as the client fires.
    let held = false;
    for (let i = 0; i < SEND_TRIES && !held; i += 1) {
      await cap.exec(player.c, `give ${w.cls}`);
      await cap.exec(player.c, `use ${w.cls}`);
      await cap.waitTics(sc, SWITCH_TICS);
      held = holds(await player.c.rpc("player.layers", {}), w.cls);
    }
    if (!held) faults.push(`the player's client never held the ${w.name} weapon, so the fixture is invalid`);
    if (w.set) {
      // [Doruk-Aksoy] A client's puke can be lost with its packet, so it is sent again until the server logs the set.
      const heard = cap.listen(sc);
      for (let i = 0; i < SEND_TRIES && !heard.text().includes(`${SPEED_LOG} 1`); i += 1) {
        await cap.exec(player.c, `puke ${scriptOf(w)}`);
        await cap.waitTics(sc, 35);
      }
      const took = heard.text().includes(`${SPEED_LOG} 1`);
      heard.off();
      if (!took) faults.push(`the server never set the ${w.name} weapon's speed, so the fixture is invalid`);
      // [Doruk-Aksoy] The speed is judged once it has had time to reach each client.
      await cap.waitTics(sc, SETTLE_TICS);
    }
    await cap.exec(player.c, "+attack", { quietMs: 60 });
    await cap.waitTics(sc, LEAD_TICS);
    const [s, p, o] = await Promise.all([[sc, { player: player.player }], [player.c, {}], [observer.c, { player: player.player }]]
      .map(([c, args]) => repliesEachTic(c, READ_TICS, [["player.layers", args]])));
    await cap.exec(player.c, "-attack", { quietMs: 60 });
    await cap.waitTics(sc, REST_TICS);
    const server = framesOf(s);
    // [Doruk-Aksoy] FUA_WEAPONDUMP=1 keeps each machine's frames for a look at a fault.
    if (process.env.FUA_WEAPONDUMP === "1")
      fs.writeFileSync(path.join(os.tmpdir(), `fua-netsubticweapon-${label.replace(/\W+/g, "-")}-${w.name}.txt`),
        [s, p, o].map((reads) => reads.map((r) => `${r.tic}:${framesOf([r])[0]}`).join(" ")).join("\n") + "\n");
    faults.push(...weaponFaults(w, server, [{ who: "the player's client", frames: framesOf(p) },
      { who: "the observer", frames: framesOf(o) }]));
    lines.push(`${w.name} ${shares(server).map((x) => x.toFixed(2)).join("/")}`);
  }
  const r = result(label, faults, "each client showed every fire frame for as many tics' ends as the server did");
  return { ...r, line: `${r.line}; the server's shares ${lines.join(", ")}` };
}

// [Doruk-Aksoy] Level 3 on a LAN, at 100 ms, and at 100 ms losing 5% of packets each way.
const seats = { players: 1, observers: 1 };
const level3Cvars = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "snap3", ...seats, serverCvars: level3Cvars },
  { name: "snap3ping100", ...seats, lag: "100,100", serverCvars: level3Cvars },
  { name: "snap3ping100loss5", ...seats, lag: "100,100", loss: "5,5", serverCvars: level3Cvars },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsubticweapon", wad: buildSubticWeaponPk3(), maps: ["MAP01"],
  configs: CONFIGS, judgeNetplay }), compareNetplay);
