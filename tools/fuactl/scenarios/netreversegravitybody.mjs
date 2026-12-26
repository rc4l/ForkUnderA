// [MGOOOOOO] A player's body changing size on a server at 100 ms (features/reverse-gravity), first upright as a control and then reversed: a dart stuck to it, crouched and stood up, morphed and walked, unmorphed and killed: exit 0 when on the server, the player's own client and an observer it stays on its ground throughout with the dart where it struck, is drawn turned over only while reversed, and the player's view stays turned through the morph.
//
// usage:  node scenarios/netreversegravitybody.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay, MUTE } from "../src/template.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { drawnRows } from "./netburrow.mjs";
import * as cap from "../src/capture.mjs";

const HEIGHT = 256;
const ROOM = { heightfloor: 0, heightceiling: HEIGHT, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const STRINGS = ["ZXNetShort", "", "ZXNetDart"];
const fx = (v) => Math.round(v * 65536);
// [MGOOOOOO] The dart's thing ID, how far over the body's feet it strikes, and its height.
const TID = 50;
const DART = { over: 12, height: 8 };
const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);

const DECORATE = `
Actor ZXNetShort : DoomPlayer
{
  Height 40
  Player.ViewHeight 30
  Player.MorphWeapon "Pistol"
}
Actor ZXNetDart
{
  Projectile
  Radius 4
  Height ${DART.height}
  Speed 16
  Damage (1)
  +STICKY
  +NODAMAGETHRUST
  +BLOODLESSIMPACT
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  Death:
    BAL1 B -1
    Stop
  }
}
${[["ZXNetFlip", true], ["ZXNetUnflip", false]].map(([name, on]) => `
Actor ${name} : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_ChangeFlag("REVERSEGRAVITY", ${on})
    Stop
  }
}
`).join("")}`;

export function buildPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 512, angle: 0, type: 1 });
  m.thing({ x: 512, y: 128, angle: 90, type: 2 });
  const code = [...push(0, 0, 1, 0, 0, 1, 1), PCD.MORPHACTOR, PCD.DROP, PCD.TERMINATE];
  const undo = [...push(0, 1), PCD.UNMORPHACTOR, PCD.DROP, PCD.TERMINATE];
  // [MGOOOOOO] A dart flown at the player from the east at this z, the last one taken away.
  const dart = (z) => [...callSpecial(SPECIAL.Thing_Remove, [TID, 0, 0]),
    ...callFunc(ACSF.SpawnForced, [STRINGS.indexOf("ZXNetDart"), [...push(0), PCD.GETACTORX, ...push(fx(80)), PCD.ADD], [...push(0), PCD.GETACTORY], fx(z), TID, 0]), PCD.DROP,
    ...callFunc(ACSF.SetActorVelocity, [TID, fx(-16), 0, 0, 0, 0]), PCD.DROP, PCD.TERMINATE];
  const scripts = [code, undo, dart(DART.over), dart(HEIGHT - DART.over - DART.height)].map((words, i) => ({ number: i + 1, open: false, code: words }));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS, { enhanced: true }) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: `map MAP01 "Reversed bodies online"\n{\n}\n` }]);
}

// [MGOOOOOO] The player's body and the dart as a machine draws them.
async function rowsOf(c, who) {
  const rows = drawnRows((await c.rpc("world.actors", { limit: 100000, mirrors: 1 }))?.actors || []);
  return { body: rows.find((a) => a.player === who && a.health !== undefined), dart: rows.find((a) => a.c === "ZXNetDart") };
}
// [MGOOOOOO] How far a body stands off its ground, past it negative, and how far the dart is over its feet.
export const gapOf = (body, reversed) => (body ? (reversed ? HEIGHT - (body.z + body.hgt) : body.z) : NaN);
export const dartOver = ({ body, dart }, reversed) => (body && dart ? (reversed ? body.z + body.hgt - dart.z - dart.hgt : dart.z - body.z) : NaN);

// [MGOOOOOO] What a machine showed over a watch: the worst its body stood off its ground either way, the worst the dart left the place it struck, and its heights.
export function summed(reads, reversed) {
  const worst = (values) => values.reduce((w, v) => (Math.abs(v) > Math.abs(w) || Number.isNaN(v) ? v : w), 0);
  const heights = reads.map((r) => r.body?.hgt ?? NaN);
  return { reads: reads.length, off: worst(reads.map((r) => gapOf(r.body, reversed))), dart: worst(reads.map((r) => dartOver(r, reversed) - DART.over)), low: Math.min(...heights), high: Math.max(...heights) };
}

async function watch(c, who, reversed, stop) {
  const reads = [];
  while (!stop()) {
    reads.push(await rowsOf(c, who));
    await cap.sleep(8);
  }
  return summed(reads, reversed);
}

const say = (w) => `${w.off.toFixed(2)} off its ground at worst, its dart ${w.dart.toFixed(2)} from where it struck (${w.reads} reads, height ${w.low.toFixed(0)}-${w.high.toFixed(0)})`;
export const CLOSE = 1;
// [MGOOOOOO] Half of one of the 15 steps a snapshot carries a crouch in, by which an observer's reversed body, placed by its bottom, may hang off its feet while it crouches.
export const CROUCH_ROUNDS = 56 / 15 / 2;
const TRIES = 3;
export const holds = (w, close = CLOSE) => Math.abs(w.off) < close && Math.abs(w.dart) < close;

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const me = set.clients.find((c) => c.role === "player"), watcher = set.clients.find((c) => c.role !== "player");
  const exec = (c, text) => cap.exec(c, text, { quietMs: 60 });
  const machines = [["server", sc], ["own client", me.c], ["observer", watcher.c]];
  const lines = [];
  let failed = 0;
  const verdict = (ok, text) => { lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${text}`); if (!ok) failed++; };
  for (const reversed of [false, true]) {
    const as = reversed ? "reversed" : "upright";
    // [MGOOOOOO] Every machine read all the while a key is held and let go.
    const during = async (key, held, after) => {
      let done = false;
      const watching = Promise.all(machines.map(([, c]) => watch(c, me.player, reversed, () => done)));
      const all = (tics) => Promise.all(machines.map(([, c]) => cap.waitTics(c, tics)));
      await exec(me.c, `+${key}`);
      await all(held);
      await exec(me.c, `-${key}`);
      await all(after);
      done = true;
      return watching;
    };
    // [MGOOOOOO] A machine that stalls misses crouch steps, upright and reversed alike, so a watch that fails is taken again, a fault failing each time.
    const watched = async (ok, ...key) => {
      let sums;
      for (let tries = 0; tries < TRIES; tries++) {
        sums = await during(...key);
        if (sums.every(ok)) break;
      }
      return sums;
    };
    const everywhere = () => Promise.all(machines.map(([, c]) => rowsOf(c, me.player)));
    if (reversed) await exec(me.c, "give ZXNetFlip");
    await cap.waitTics(sc, 90);
    (await everywhere()).forEach(({ body }, i) => verdict(!!body?.turned === reversed, `${as}, ${machines[i][0]}: drawn ${body?.turned ? "turned over" : "upright"}`));
    await exec(me.c, `puke ${reversed ? 4 : 3}`);
    await cap.waitTics(sc, 30);
    const rounds = (i) => (machines[i][0] === "observer" && config.serverCvars === SNAP_SERVER_CVARS ? CROUCH_ROUNDS : 0);
    const crouched = (w, i) => holds(w, CLOSE + rounds(i)) && w.low < 40 && w.high > 50;
    (await watched(crouched, "crouch", 30, 30)).forEach((w, i) => verdict(crouched(w, i), `${as} crouch, ${machines[i][0]}: ${say(w)}`));
    const before = await me.c.rpc("view.angle", {});
    await exec(me.c, "puke 1");
    await cap.waitTics(sc, 60);
    const after = await me.c.rpc("view.angle", {});
    (await everywhere()).forEach((r, i) => { const w = summed([r], reversed); verdict(holds(w) && w.high === 40, `${as} morphed, ${machines[i][0]}: ${say(w)}`); });
    verdict(before.listenerUpsideDown === reversed && after.listenerUpsideDown === reversed, `${as} view: upside down ${before.listenerUpsideDown} before the morph, ${after.listenerUpsideDown} after`);
    const walked = (w) => holds(w);
    (await watched(walked, "forward", 25, 15)).forEach((w, i) => verdict(walked(w), `${as} walk while morphed, ${machines[i][0]}: ${say(w)}`));
    await exec(me.c, "puke 2");
    await cap.waitTics(sc, 40);
    await exec(me.c, "kill");
    await cap.waitTics(sc, 60);
    (await everywhere()).forEach(({ body }, i) => verdict(Math.abs(gapOf(body, reversed)) < CLOSE && body.hgt === 14, `${as} killed, ${machines[i][0]}: ${body ? `${gapOf(body, reversed).toFixed(2)} off its ground, height ${body.hgt}` : "no body"}`));
    await exec(me.c, "+use");
    await cap.waitTics(sc, 10);
    await exec(me.c, "-use");
    await cap.waitTics(sc, 40);
  }
  return { lines, failed };
}

export const CONFIGS = [
  { name: "snap100", players: 1, observers: 1, lag: "100,100", serverCvars: SNAP_SERVER_CVARS, clientCvars: { ...MUTE } },
  { name: "legacy100", players: 1, observers: 1, lag: "100,100", serverCvars: LEGACY_SERVER_CVARS, clientCvars: { ...MUTE } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netreversegravitybody", wad: buildPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
