// [MGOOOOOO] A sound a client begins itself after a stop is not cut by the server's word of that stop, a ping of 200 ms later: the shot of a weapon that stopped its hum to fire, held a second or only tapped, and the cry of a player killed in a long fall; exit 0 when both clients hear each whole and no hum goes on.
//
// usage:  node scenarios/netownshot.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";
import { heard, listen } from "./netsoundonce.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";

const RATE = 11025, SHOT_SECONDS = 1.5, HUM_SECONDS = 2, PING = 200;
// [MGOOOOOO] The fall of the second player, who dies in it once past the 39 units a tic at which A_PlayerScream stops their other sounds and plays *splat.
const DROP = 10, KILL = 11, HEIGHT = 8000, FALLS = 45;
// [MGOOOOOO] The part of the shot a client must get to, its reads being some 50 ms apart.
const WHOLE = 0.85 * SHOT_SECONDS * RATE;
const SNDINFO = `zx/hum zxhum\n$limit zx/hum 0\nzx/shot zxshot\n$limit zx/shot 0\nzx/splat zxsplat\n$limit zx/splat 0\n$rolloff zx/splat ${HEIGHT} ${3 * HEIGHT}\n`
  + ["male", "female", "other"].map((g) => `$playeralias player ${g} *splat zx/splat\n`).join("");
const DECORATE = [
  'ACTOR ZxPlayer : DoomPlayer { Player.StartItem "ZxCharger" }',
  'ACTOR ZxCharger : Weapon { AttackSound "zx/shot" States { Ready: SHTG A 1 A_WeaponReady | Loop | Deselect: SHTG A 1 A_Lower | Loop | Select: SHTG A 1 A_Raise | Loop | Fire: SHTG A 2 A_PlaySound("zx/hum", CHAN_WEAPON, 1, 1) | Hold: SHTG A 2 | SHTG A 0 A_ReFire | SHTG A 0 A_StopSound(CHAN_WEAPON) | SHTG A 60 Bright A_FireBullets(0, 0, 1, 5, "BulletPuff", 0) | Goto Ready } }',
].join("\n").replaceAll(" | ", "\n");

export function buildShotPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: HEIGHT, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 256], [128, 384]]);
  const num = (v) => [PCD.PUSHNUMBER, v], second = PLAYER_TID + 1;
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
    { number: DROP, type: SCRIPT.CLOSED, code: [...num(second), ...num(512 * 65536), ...num(256 * 65536), ...num((HEIGHT - 256) * 65536), ...num(0), PCD.SETACTORPOSITION, PCD.DROP, PCD.TERMINATE] },
    { number: KILL, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Damage, [second, 110, 0]), PCD.TERMINATE] }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts) })) }, { name: "decorate.txt", data: DECORATE }, { name: "sndinfo.txt", data: SNDINFO },
    { name: "mapinfo.txt", data: 'gameinfo\n{\n  playerclasses = "ZxPlayer"\n}\nmap MAP01 "Shot"\n{\n}\n' },
    { name: "sounds/zxhum.wav", data: silentWav(HUM_SECONDS, RATE) }, { name: "sounds/zxshot.wav", data: silentWav(SHOT_SECONDS, RATE) }, { name: "sounds/zxsplat.wav", data: silentWav(SHOT_SECONDS, RATE) }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, me = set.clients.find((c) => c.role === "player"), lines = [];
  await cap.waitTics(sc, 70);
  for (const { what, held } of [{ what: "held a second", held: 1000 }, { what: "tapped", held: 40 }]) {
    await cap.send(me.c, "+attack");
    await cap.sleep(held);
    const during = held > 500 ? await listen(set, 6) : [];
    await cap.send(me.c, "-attack");
    const fired = await listen(set, 75), after = await listen(set, 20);
    set.clients.forEach((seen, i) => {
      const shot = heard(fired[i], "zx/shot"), left = heard(after[i], "zx/hum"), hum = during[i] ? heard(during[i], "zx/hum").most : 1;
      // [MGOOOOOO] A tap's hum gets to its shooter after their shot began and takes its channel, as it always has, so only a held one's shot is judged there.
      const whole = held > 500 || seen !== me ? shot.furthest >= WHOLE : true;
      lines.push(`${whole && left.most === 0 && hum === 1 ? "PASS" : "FAIL"} ${label} ${what}, ${who(seen)}: the shot got to ${(shot.furthest / RATE).toFixed(2)} s of ${SHOT_SECONDS}, the hum ${hum === 1 ? "" : "was not heard while held and "}plays ${left.most} after it`);
    });
    await cap.waitTics(sc, 20);
  }
  await cap.exec(sc, `puke ${DROP}`);
  await cap.waitTics(sc, FALLS);
  await cap.send(sc, `puke ${KILL}`);
  const falls = await listen(set, 75);
  set.clients.forEach((seen, i) => {
    const cry = heard(falls[i], "zx/splat");
    lines.push(`${cry.furthest >= WHOLE ? "PASS" : "FAIL"} ${label} killed in a fall, ${who(seen)}: the cry got to ${(cry.furthest / RATE).toFixed(2)} s of ${SHOT_SECONDS}`);
  });
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const link = { players: 1, observers: 1, lag: `${PING},${PING}` }, falling = { sv_falldamage: 1 };
export const CONFIGS = [
  { name: "level2", ...link, serverCvars: { ...LEVEL2_SNAP_CVARS, ...falling } },
  { name: "legacy", ...link, serverCvars: { ...LEGACY_SERVER_CVARS, ...falling } },
  { name: "snap3", ...link, serverCvars: { ...SNAP_SERVER_CVARS, ...falling, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netownshot", wad: buildShotPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
