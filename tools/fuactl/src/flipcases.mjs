// [MGOOOOOO] The harness of scenarios that play each case twice with a player whose gravity may be reversed (features/reverse-gravity): upright on MAP01 and reversed on its mirror about height 0 (MAP02), every reading of the second turned back upright and compared with the first.
import { UdmfMap, wad, mapLumps, pk3 } from "./udmf.mjs";
import { PCD, ACSF, acsScripts, callFunc, callSpecial } from "./acs.mjs";
import { SPECIAL } from "./doomnums.mjs";
import { MUTE } from "./template.mjs";
import * as cap from "./capture.mjs";
import { ensureCheat, CHEATS } from "./play.mjs";

export const ONE = 65536;
export const fx = (v) => Math.round(v * ONE);
export const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
export const call = (number, ...args) => [...callFunc(number, args), PCD.DROP];
export const APROP = { Health: 0, Height: 35, HitRadius: 50, HitHeight: 51, HitSides: 62 };
export const WALL = { texturemiddle: "STARTAN2" };
export const ROOM = { x: 512, height: 256 };
export const FLATS = { texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const SLAB = { x0: 256, y0: 256, x1: 384, y1: 384, lo: 96, hi: 128, tag: 6 };
// [MGOOOOOO] The player's height, their health at a case's start, and the height of the shots.
export const BODY = 56, HP = 10000, SHOT_H = 8;
export const AAPTR_TARGET = 2, AAPTR_PLAYER1 = 64;
export const ACSF_SETACTIVATOR = 12, ACSF_SETPOINTER = 38;
// [MGOOOOOO] Speeds and heights round once in fixed point each way.
export const TOLERANCE = 0.02;

const MARK = "zxcase ";
const TID = 100, CLEAR_TIDS = 12;
const RESET = 1, FIRST = 10;

// [MGOOOOOO] The tid a case's k-th actor takes.
export const T = (k) => TID + k;

// [MGOOOOOO] What a step measures: [name, its words, how a reversed one reads turned back upright, how to show it, how far apart the two may be if not TOLERANCE, what it must be if that is known].
export const read = {
  lost: () => ["damage", [...push(0, APROP.Health), PCD.GETACTORPROPERTY], (v) => v, (v) => HP - v],
  x: (k) => [`x${k}`, [...push(T(k)), PCD.GETACTORX], (v) => v, (v) => v / ONE],
  z: (k, h = SHOT_H) => [`height${k}`, [...push(T(k)), PCD.GETACTORZ], (v) => -v - fx(h), (v) => v / ONE],
  feet: (h = BODY) => ["feet", [...push(0), PCD.GETACTORZ], (v) => -v - fx(h), (v) => v / ONE],
  rise: () => ["player vz", callFunc(ACSF.GetActorVelZ, [0]), (v) => -v, (v) => v / ONE],
  tall: () => ["player height", [...push(0, APROP.Height), PCD.GETACTORPROPERTY], (v) => v, (v) => v / ONE],
};
// [MGOOOOOO] A read that must also be this much, on both sides.
export const being = ([name, words, back, show, close], want) => [name, words, back, show, close, want];
// [MGOOOOOO] A read taken several times in a case, whose highest is what counts, as one of the game's random choices is.
export const everSeen = (what) => Object.assign([...what], { ever: true });

// [MGOOOOOO] A DECORATE missile that flies until it strikes, for its spawn tics if not forever, then stays where it died for a case to read unless its death says otherwise.
export const missile = (name, body, { spawn = -1, death = "BAL1 B -1" } = {}) => `
Actor ${name}
{
  Projectile
  Radius 4
  Height ${SHOT_H}
  Speed 16
  Damage (10)
  +NODAMAGETHRUST
  +BLOODLESSIMPACT
${body}
  States
  {
  Spawn:
    BAL1 A ${spawn}
    Stop
  Death:
    ${death}
    Stop
  }
}
`;
// [MGOOOOOO] An item that runs one action as it is given.
export const trigger = (name, action) => `\nActor ${name} : CustomInventory\n{\n  States\n  {\n  Pickup:\n    TNT1 A 0 ${action}\n    Stop\n  }\n}\n`;
// [MGOOOOOO] A bomb in the air that goes off a tic after it is spawned, with these A_Explode arguments.
export const bomb = (name, explode) => `\nActor ${name}\n{\n  Radius 4\n  Height ${SHOT_H}\n  +NOGRAVITY\n  +NOBLOCKMAP\n  States\n  {\n  Spawn:\n    BAL1 A 1\n    BAL1 A 0 A_Explode(${explode})\n    BAL1 A -1\n    Stop\n  }\n}\n`;

const readOf = (r, s) => (typeof r === "function" ? r(s) : r);
const exec = (c, text, opts = {}) => cap.exec(c, text, { quietMs: 60, ...opts });

// [MGOOOOOO] What each case reads otherwise reversed than upright, or than it must, from { case: [[what, value, closeness, must be]] } for each side.
export function judgeCases(names, up, rev) {
  return names.map((name) => ({ name, off: up[name].flatMap(([what, a, close = TOLERANCE, want], i) => {
    const [other, b] = rev[name][i] || ["nothing"];
    if (other !== what) return [`${what} read upright, ${other} reversed`];
    if (Math.abs(a - b) > close) return [`${what} ${+a.toFixed(2)} upright, ${+b.toFixed(2)} reversed`];
    return want !== undefined && Math.abs(a - want) > close ? [`${what} ${+a.toFixed(2)} on both, not ${want}`] : [];
  }) }));
}

// [MGOOOOOO] A step's readings after those before it: one taken with everSeen joins the earlier one of its name.
export function addReadings(list, what, value, close, want, ever) {
  const seen = ever && list.find((r) => r[0] === what);
  if (seen) seen[1] = Math.max(seen[1], value);
  else list.push([what, value, close, want]);
  return list;
}

// [MGOOOOOO] A scenario of flip cases: its name, the strings its words print and spawn by, its DECORATE, its player's own properties, what it adds to a room and to a side's words, and the cases, each a list of steps: words run, then wait tics, then what is read; a console line and a wait; a save loaded back; or an item given and the one actor of a class looked at (see), its row turned back upright.
// [MGOOOOOO] ZX_FLIP_CASES=<pattern> plays the cases it matches, ZX_FLIP_DUMP prints every reading.
export function flipScenario({ name, strings, cases, decorate, body = "", addRoom = () => {}, addWords = () => ({}) }) {
  const texts = [MARK, " ", "", "None", ...strings];
  const S = (text) => {
    const i = texts.indexOf(text);
    if (i < 0) throw new Error(`no string ${text}`);
    return i;
  };
  const played = Object.fromEntries(Object.entries(cases).filter(([title]) => new RegExp(process.env.ZX_FLIP_CASES || ".").test(title)));

  // [MGOOOOOO] Words made for one side: a box's z and a vertical speed as they are upright, or mirrored about height 0.
  const side = (mirrored) => {
    const box = (z, h) => (mirrored ? -z - h : z);
    const up = (vz) => (mirrored ? -vz : vz);
    const base = {
      S, mirrored, up,
      height: (h) => (mirrored ? -h : h),
      prop: (what, value) => [...push(0, APROP[what], value), PCD.SETACTORPROPERTY],
      spawn: (k, cls, x, y, z, h, [vx, vy, vz] = [0, 0, 0]) => [
        ...callFunc(ACSF.SpawnForced, [S(cls), fx(x), fx(y), fx(box(z, h)), T(k), 0]), PCD.DROP,
        ...callFunc(ACSF.SetActorVelocity, [T(k), fx(vx), fx(vy), fx(up(vz)), 0, 0]), PCD.DROP],
      place: (x, y, feet) => [...push(0, fx(x), fx(y), fx(box(feet, BODY)), 0), PCD.SETACTORPOSITION, PCD.DROP,
        ...callFunc(ACSF.SetActorVelocity, [0, 0, 0, 0, 0, 0]), PCD.DROP],
      shove: (vx, vz) => [...callFunc(ACSF.SetActorVelocity, [0, fx(vx), 0, fx(up(vz)), 0, 0]), PCD.DROP],
    };
    return { ...base, ...addWords(base) };
  };

  // [MGOOOOOO] Every step that runs words, with the script number it has on both maps.
  const scripts = Object.entries(played).flatMap(([title, steps]) => steps.map((step, i) => ({ name: title, step, i }))).filter(({ step }) => step.run).map((e, n) => ({ ...e, number: FIRST + n }));

  const buildRoom = (mirrored) => {
    const m = new UdmfMap();
    const planes = (lo, hi) => (mirrored ? { heightfloor: -hi, heightceiling: -lo } : { heightfloor: lo, heightceiling: hi });
    const room = m.room(-ROOM.x, -ROOM.x, ROOM.x, ROOM.x, { ...planes(0, ROOM.height), ...FLATS }, () => ({ side: WALL }));
    m.block(SLAB.x0, SLAB.y0, SLAB.x1, SLAB.y1, { ...planes(0, ROOM.height), ...FLATS, id: SLAB.tag }, room);
    m.room(3000, 0, 3064, 64, { ...planes(SLAB.lo, SLAB.hi), ...FLATS }, (edge) => ({ side: WALL,
      line: edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: SLAB.tag, arg1: 1, arg2: 0, arg3: 255 } : {} }));
    addRoom(m, room, planes);
    m.thing({ x: 0, y: 0, angle: 0, type: 1 });
    return m;
  };

  // [MGOOOOOO] Script 1 puts the player back whole on their ground and removes a case's actors; the others run a step's words, wait, and log MARK, their number and what they read.
  const behavior = (mirrored) => {
    const s = side(mirrored);
    const reset = [...Array.from({ length: CLEAR_TIDS }, (_, k) => callSpecial(SPECIAL.Thing_Remove, [T(k), 0, 0])).flat(), ...s.prop("HitHeight", 0), ...s.prop("HitRadius", 0), ...s.prop("HitSides", 4),
      ...s.prop("Health", HP), ...push(0, 0), PCD.SETACTORANGLE, ...s.place(0, 0, 0), PCD.TERMINATE];
    const logged = scripts.map(({ step, number }) => ({ number, open: false, code: [...step.run(s), ...(step.wait ? [PCD.DELAYDIRECT, step.wait] : []),
      PCD.BEGINPRINT, ...push(S(MARK)), PCD.PRINTSTRING, ...push(number), PCD.PRINTNUMBER, ...step.reads.map((r) => readOf(r, s)).flatMap(([, words]) => [...push(S(" ")), PCD.PRINTSTRING, ...words, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE] }));
    return acsScripts([{ number: RESET, open: false, code: reset }, ...logged], texts);
  };

  const buildPk3 = () => {
    const map = (title, mirrored) => ({ name: `maps/${title}.wad`, data: wad(mapLumps(title, buildRoom(mirrored), { behavior: behavior(mirrored) })) });
    return pk3([
      map("MAP01", false),
      map("MAP02", true),
      { name: "decorate.txt", data: `${decorate}\nActor ZXBody : DoomPlayer\n{\n  Mass 100\n  +NOBLOOD\n${body}\n}\n${trigger("ZXFlipGravity", 'A_ChangeFlag("REVERSEGRAVITY", true)')}` },
      { name: "mapinfo.txt", data: `gameinfo\n{\n  playerclasses = "ZXBody"\n}\nmap MAP01 "Upright"\n{\n}\nmap MAP02 "Reversed"\n{\n}\n` },
    ]);
  };

  // [MGOOOOOO] The one actor of a step's class, once its item is given: its row with z the bottom of its box, at its z as a point, and side its sideways speed as a half-turned body's own.
  const look = async (c, { give, tics = 0, find, see }, mirrored) => {
    if (give) { await exec(c, `give ${give}`); await cap.waitTics(c, tics); }
    const rows = ((await c.rpc("world.actors", { all: true })).actors || []).filter((r) => r.c === find);
    if (rows.length !== 1) return [[`actors of ${find}`, rows.length, 0, 1]];
    const r = rows[0];
    // [MGOOOOOO] What an item fired is gone before the next step fires its like.
    for (let k = 0; give && k < 40 && ((await c.rpc("world.actors", { all: true })).actors || []).some((a) => a.c === find); k++) await cap.waitTics(c, 5);
    return see(mirrored ? { ...r, z: -r.z - r.hgt, at: -r.z, vz: -r.vz, side: -r.vy } : { ...r, at: r.z, side: r.vy });
  };

  // [MGOOOOOO] Every case played on the map the player stands on, each step's readings in order, a reversed one's turned back upright.
  const playAll = async (c, mirrored) => {
    const out = {};
    const s = side(mirrored);
    for (const [title, steps] of Object.entries(played)) {
      await exec(c, `puke ${RESET}`);
      await cap.waitTics(c, 6);
      out[title] = [];
      for (const [i, step] of steps.entries()) {
        if (process.env.ZX_FLIP_DUMP) console.log(`${mirrored ? "rev" : "up"} ${title} ${i}`);
        if (step.find) {
          for (const [what, value, close, want] of await look(c, step, mirrored)) addReadings(out[title], what, value, close, want);
          continue;
        }
        if (step.reload) {
          await exec(c, `save ${step.reload}`, { quietMs: 200 });
          await cap.waitTics(c, 5);
          await exec(c, `load ${step.reload}`, { quietMs: 300 });
          await cap.waitInLevel(c, undefined, { pressThrough: true });
          await cap.waitTics(c, 5);
          continue;
        }
        if (step.console) { await exec(c, step.console); await cap.waitTics(c, step.tics); continue; }
        const { number, step: { reads } } = scripts.find((e) => e.name === title && e.i === i);
        const line = new RegExp(`${MARK}${number}((?: -?\\d+)*)\\s`);
        const got = line.exec(await exec(c, `puke ${number}`, { until: line, maxMs: 40000 }));
        if (!got) throw new Error(`${title}: script ${number} logged nothing`);
        const values = got[1].trim().split(" ").map(Number);
        reads.map((r) => readOf(r, s)).forEach((r, k) => {
          const [what, , back, show, close, want] = r;
          addReadings(out[title], what, show(mirrored ? back(values[k]) : values[k]), close, want, r.ever);
        });
      }
    }
    return out;
  };

  const judge = (up, rev) => judgeCases(Object.keys(played), up, rev);

  const judgeLaunch = async (c, inst, label) => {
    const mortal = async (on) => {
      const god = await ensureCheat(c, CHEATS.find((ch) => ch.command === "god"), cap, false);
      return god.on === false ? null : { line: `FAIL ${label}: god mode could not be turned off${on}`, failed: 1 };
    };
    let refused = await mortal("");
    if (refused) return refused;
    const up = await playAll(c, false);
    await exec(c, "map MAP02");
    await cap.waitInLevel(c, undefined, { pressThrough: true });
    refused = await mortal(" on MAP02");
    if (refused) return refused;
    await exec(c, "give ZXFlipGravity");
    await cap.waitTics(c, 70);
    const rev = await playAll(c, true);
    const shown = (list) => list.map(([w, v]) => `${w}=${+v.toFixed(2)}`).join(" ");
    if (process.env.ZX_FLIP_DUMP) for (const title of Object.keys(played)) console.log(`${title}\n  up  ${shown(up[title])}\n  rev ${shown(rev[title])}`);
    const judged = judge(up, rev);
    const bad = judged.filter((j) => j.off.length);
    const lines = judged.map((j) => `  ${j.off.length ? "DIFFERS" : "mirrors"}  ${j.name}${j.off.length ? `: ${j.off.join("; ")}` : ""}`);
    return { line: `${bad.length ? "FAIL" : "PASS"} ${label}: ${judged.length - bad.length} of ${judged.length} cases mirror\n${lines.join("\n")}`, failed: bad.length ? 1 : 0 };
  };

  return { side, scripts, buildRoom, behavior, buildPk3, judge, judgeLaunch,
    spec: () => ({ name, wad: buildPk3(), maps: ["MAP01"], sides: [{ name, launchCvars: { ...MUTE } }], judgeLaunch }) };
}
