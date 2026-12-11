// Spawns make_pk3.py's emitters in a running engine and judges what listsoundchannels reports against each channel rule; in a netgame the late joiner is judged too, against the server's looping record.
// usage: node check.mjs <pk3> <iwad> [--net] [--only Emitter,...] [--port P] [--cvar k=v,...]   (FUACTL_ENGINE picks the binary; exit 1 on any failure)
// --port is the bridge port (the netgame's server; its game port is P + 3000) and --cvar goes to every instance, a netgame's server included.
import { launchInstance, stopInstance } from "../../../tools/fuactl/src/launch.mjs";
import { attach } from "../../../tools/fuactl/src/session.mjs";
import { launchNetplay, addClient, closeNetplay } from "../../../tools/fuactl/src/netplay.mjs";
import * as cap from "../../../tools/fuactl/src/capture.mjs";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";

const positional = [];
let net = false, only = null, port = 7799;
const extra = {};
for (let i = 2; i < process.argv.length; i++) {
  const a = process.argv[i];
  if (a === "--net") net = true;
  else if (a === "--only") only = process.argv[++i].split(",");
  else if (a === "--port") port = Number(process.argv[++i]);
  else if (a === "--cvar") for (const kv of process.argv[++i].split(/,(?=[a-z_]+=)/)) { const [k, v] = kv.split("="); extra[k] = v; }
  else positional.push(a);
}
const [pk3, iwad] = positional;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
// Up to 31 test tones loop at once, so every instance runs muted; the checks read channels and flags, never levels.
const MUTED = { snd_sfxvolume: 0, snd_musicvolume: 0 };

// What each emitter must leave playing once its one-shots (1 s) are over: sound -> copies, channel ("4+" = slot 4, overlapping), and flag bits it must carry.
const RULES = {
  FuaOvAuto: { what: "CHAN_AUTO overlaps on channel 0, ten at once (the old cap was 8)", expect: Object.fromEntries(Array.from({ length: 10 }, (_, i) => [`fua/ova${i + 1}`, { copies: 1, channel: "0+" }])) },
  FuaOvReplace: { what: "a plain loop replaces the slot's", expect: { "fua/ovr2": { copies: 1, channel: "4" } }, gone: ["fua/ovr1"] },
  FuaOvOverlap: { what: "CHAN_OVERLAP loops share the slot", expect: { "fua/ovo1": { copies: 1, channel: "4+" }, "fua/ovo2": { copies: 1, channel: "4+" } } },
  FuaOvReplaceAll: { what: "a plain loop replaces every overlapped sound on the slot", expect: { "fua/ovp3": { copies: 1, channel: "4" } }, gone: ["fua/ovp1", "fua/ovp2"] },
  FuaOvNoRestack: { what: "the same overlapping loop is not stacked twice", expect: { "fua/ovn1": { copies: 1, channel: "4+" } } },
  FuaOvOneShot: { what: "an overlapping one-shot leaves the slot's loop playing", expect: { "fua/ovq1": { copies: 1, channel: "4" } } },
  FuaOvCut: { what: "a plain one-shot cuts the slot's loop", expect: {}, gone: ["fua/ovc1"] },
  FuaOvNoStop: { what: "CHAN_NOSTOP skips a sound already playing on the slot", expect: { "fua/ovx1": { copies: 1, channel: "4" } } },
  FuaOvNoStopOther: { what: "CHANF_NOSTOP lets a different sound start, as uzdoom does", expect: { "fua/ovy1": { copies: 1, channel: "4" }, "fua/ovy2": { copies: 1, channel: "4+" } } },
  FuaOvLoopFlag: { what: "CHAN_LOOP in the slot loops a sound", expect: { "fua/ovl1": { copies: 1, channel: "4" } } },
  FuaOvPickup: { what: "CHAN_PICKUP is slot 3 with CHAN_MAYBE_LOCAL", expect: { "fua/ovk1": { copies: 1, channel: "3", flags: 0x10 } } },
  FuaOvLooping: { what: "CHANF_LOOPING loops once", expect: { "fua/ovm1": { copies: 1, channel: "4" } } },
  FuaOvUI: { what: "CHANF_UI reaches the sound", expect: { "fua/ovu1": { copies: 1, channel: "4", flags: 0x20 } } },
  FuaOvSingular: { what: "a $singular loop plays, with its tic on the game thread", expect: { "fua/ovg1": { copies: 1, channel: "4" } } },
  FuaOvNearLimit: { what: "one sound on four slots in a tic plays twice, the near limit counting what the tic queued", expect: { "fua/ovh1": { copies: 2 } } },
  FuaOvStopSounds: { what: "A_StopSounds(2, 1) stops slots 1 and 2 and leaves slot 5", expect: { "fua/ovt3": { copies: 1, channel: "5" } }, gone: ["fua/ovt1", "fua/ovt2"] },
  FuaOvStopAll: { what: "A_StopAllSounds stops every slot, CHAN_AUTO's too", expect: {}, gone: ["fua/ovz1", "fua/ovz2"] },
  FuaOvVolume: { what: "A_SoundVolume sets a slot's loop to 0.25 and holds 3 at 1", expect: { "fua/ovv1": { copies: 1, channel: "4", volume: 0.25 }, "fua/ovv2": { copies: 1, channel: "1", volume: 1 } } },
  FuaOvPitch: { what: "A_SoundPitch plays one slot's loop an octave up and leaves another's", expect: { "fua/ovpa1": { copies: 1, channel: "4", pitch: 256, rate: 2 }, "fua/ovpa2": { copies: 1, channel: "1", pitch: 128, rate: 1 } } },
  FuaOvPlayPitch: { what: "A_PlaySound's pitch plays a loop an octave down, and its local loop plays for no one viewing elsewhere", expect: { "fua/ovpb1": { copies: 1, channel: "4", pitch: 64, rate: 0.5 } }, gone: ["fua/ovpb2"] },
  // A late joiner's loop is resent from its start, and its one-shots were over before it arrived.
  FuaOvStartAt: { what: "A_StartSound's startTime starts a loop 5 s in and a one-shot 4 s in, and skips one past its end", expect: { "fua/ovla1": { copies: 1, channel: "4", sampleAtLeast: 5 * 11025 }, "fua/ovla2": { copies: 1, channel: "1", sampleAtLeast: 4 * 11025 } }, gone: ["fua/ovla3"],
    joiner: { expect: { "fua/ovla1": { copies: 1, channel: "4" } }, gone: ["fua/ovla3"] } },
  FuaOvIfNotSame: { what: "A_StartSoundIfNotSame skips the same sound and starts another", expect: { "fua/ovw2": { copies: 1, channel: "1" } }, gone: ["fua/ovw1"] },
  FuaOvSingularFlag: { what: "CHANF_SINGULAR on two slots starts the loop once", expect: { "fua/ovsf1": { copies: 1, channel: "4", flags: 0x20000 } } },
  FuaOvSingularTwice: { what: "a $singular loop on two slots in one tic plays once", expect: { "fua/ovg2": { copies: 1, channel: "4" } } },
  FuaOvLocal: { what: "a CHANF_LOCAL loop on an emitter plays for no one viewing elsewhere", expect: {}, gone: ["fua/ovlo3"] },
  FuaOvTransient: { what: "a CHANF_TRANSIENT loop plays and carries its flag", expect: { "fua/ovtr1": { copies: 1, channel: "4", flags: 0x8000 }, "fua/ovtr2": { copies: 1, channel: "1" } } },
};
// Judged again after a save and load, single player only: the transient loop is left out of the save.
const TRANSIENT_LOADED = { what: "a save leaves the CHANF_TRANSIENT loop out and keeps the plain one", expect: { "fua/ovtr2": { copies: 1, channel: "1" } }, gone: ["fua/ovtr1"] };
// Given to the player during a time freeze, which pauses sound: the forced one-shot starts, paused, and the plain one never does.
const FORCE_ITEM = "FuaOvForceItem";
const FORCE = { what: "while a time freeze pauses sound, a CHANF_FORCE one-shot starts and a plain one does not", expect: { "fua/ovf1": { copies: 1, channel: "4", flags: 0x10000 } }, gone: ["fua/ovf2"] };
// Checked on its own: it stops its slot 3 s after spawning, so it is judged before (both play) and after (none).
const START = { what: "A_StartSound CHANF_OVERLAP shares the slot, and A_StopSound(slot) stops all of it", expect: { "fua/ovs1": { copies: 1, channel: "4+" }, "fua/ovs2": { copies: 1, channel: "4+" } } };
// Given to the player: its CHANF_LOCAL loop plays unplaced for that player alone, its ATTN_NONE loop for everyone.
const LOCAL_ITEM = "FuaOvLocalItem";
const LOCAL = { what: "a CHANF_LOCAL loop on the player plays for that player alone", expect: { "fua/ovlo1": { copies: 1, channel: "4", flags: 0x100 }, "fua/ovlo2": { copies: 1, channel: "1" } } };
const LOCAL_OTHER = { what: "another client hears the player's ATTN_NONE loop and not its CHANF_LOCAL one", expect: { "fua/ovlo2": { copies: 1, channel: "1" } }, gone: ["fua/ovlo1"] };
const wants = (name) => !only || only.includes(name);
const wantsLocal = wants(LOCAL_ITEM);

// [Doruk-Aksoy] Gives the force pickup inside a time freeze on the player's own instance, judges each of judged's instances, then ends the freeze.
// A freeze holds sound paused only while it holds a song paused (P_Ticker resumes it otherwise), so music runs at 0.001 for this check alone.
async function checkForce(giver, judged) {
  let ok = true;
  for (const [, c] of judged) await cap.exec(c, "snd_musicvolume 0.001");
  await sleep(500);
  await cap.exec(giver, "give PowerTimeFreezer");
  await sleep(500);
  await cap.exec(giver, `give ${FORCE_ITEM}`);
  await sleep(1000);
  for (const [label, c] of judged) ok = judge(`${label}, a pickup during a time freeze`, await list(c), { [FORCE_ITEM]: FORCE }) && ok;
  await cap.exec(giver, "take PowerTimeFreezer");
  for (const [, c] of judged) await cap.exec(c, "snd_musicvolume 0");
  return ok;
}

// listsoundchannels' fua/ lines as { name: [{ channel, flags, volume, pitch, rate, sample }] }; each is null from a binary that predates it, whose copies still count.
function playing(text) {
  const out = {};
  const num = (v) => (v === undefined ? null : Number(v));
  for (const m of text.matchAll(/^(fua\/\S+) at \([^)]*\)(?:, channel (\d+)(\+?), flags 0x([0-9a-f]+))?(?:, volume ([\d.]+))?(?:, gain [\d.]+, pitch (\d+), rate ([\d.]+), sample (\d+))?/gm)) {
    (out[m[1]] ||= []).push({ channel: m[2] === undefined ? null : m[2] + m[3], flags: m[4] === undefined ? null : parseInt(m[4], 16),
      volume: num(m[5]), pitch: num(m[6]), rate: num(m[7]), sample: num(m[8]) });
  }
  return out;
}

// One line per rule, PASS or FAIL with what differed; true when all passed.
function judge(label, sounds, rules) {
  let ok = true;
  console.log(`-- ${label}`);
  for (const [name, rule] of Object.entries(rules)) {
    const bad = [];
    for (const [s, e] of Object.entries(rule.expect)) {
      const got = sounds[s] || [];
      if (got.length !== e.copies) bad.push(`${s}: ${got.length} copies, want ${e.copies}`);
      else if (got.length && got[0].channel === null) continue;
      else if (got.length && e.channel !== undefined && got[0].channel !== e.channel) bad.push(`${s}: channel ${got[0].channel}, want ${e.channel}`);
      else if (e.flags && got.length && (got[0].flags & e.flags) !== e.flags) bad.push(`${s}: flags 0x${got[0].flags.toString(16)}, want 0x${e.flags.toString(16)} set`);
      // A server sends a volume in steps of 1/127, which listsoundchannels then rounds to two places.
      else if (e.volume !== undefined && got.length && Math.abs(got[0].volume - e.volume) > 0.015) bad.push(`${s}: volume ${got[0].volume}, want ${e.volume}`);
      else if (e.pitch !== undefined && got.length && got[0].pitch !== e.pitch) bad.push(`${s}: pitch ${got[0].pitch}, want ${e.pitch}`);
      else if (e.rate !== undefined && got.length && !(Math.abs(got[0].rate - e.rate) < 0.01)) bad.push(`${s}: device rate ${got[0].rate}, want ${e.rate}`);
      else if (e.sampleAtLeast !== undefined && got.length && !(got[0].sample >= e.sampleAtLeast)) bad.push(`${s}: at sample ${got[0].sample}, want at least ${e.sampleAtLeast}`);
    }
    for (const s of rule.gone || []) if (sounds[s]) bad.push(`${s} still playing`);
    ok &&= !bad.length;
    console.log(`  ${bad.length ? "FAIL" : "PASS"}  ${name}: ${rule.what}${bad.length ? `  [${bad.join("; ")}]` : ""}`);
  }
  return ok;
}

async function list(c) {
  return playing(await cap.exec(c, "listsoundchannels", { quietMs: 400 }));
}

// Refuses to go on unless the instance really is muted, so a launch that dropped the cvar never plays the tones aloud.
async function assertMuted(c, label) {
  const text = await cap.exec(c, "snd_sfxvolume");
  if (!/"snd_sfxvolume" is "0"/.test(text)) throw new Error(`${label} is not muted (${text.trim()}); refusing to play the test tones aloud`);
}

async function spawnAll(c, names) {
  for (const n of names) await cap.exec(c, `summon ${n}`);
}

const rules = Object.fromEntries(Object.entries(RULES).filter(([n]) => !only || only.includes(n)));
let ok = true;
if (!net) {
  // A locked window is unfocused, so it keeps running as play's --lock does, or its tics and the emitters' states wait for focus.
  const inst = await launchInstance({ iwad, map: "MAP01", port, extraArgs: ["-file", pk3],
    cvars: { sv_cheats: 1, i_pauseinbackground: 0, fua_render_in_background: 1, ...extra, ...MUTED } });
  try {
    const c = await attach(inst);
    await cap.waitInLevel(c);
    await assertMuted(c, "the instance");
    if (Object.keys(rules).length) {
      await spawnAll(c, Object.keys(rules));
      await sleep(1800);
      ok = judge("single player", await list(c), rules);
    }
    if (!only || only.includes("FuaOvStart")) {
      await spawnAll(c, ["FuaOvStart"]);
      ok = judge("single player, A_StartSound before its stop", await list(c), { FuaOvStart: START }) && ok;
      await sleep(3500);
      ok = judge("single player, after A_StopSound(CHAN_BODY)", await list(c), { FuaOvStart: { what: START.what, expect: {}, gone: ["fua/ovs1", "fua/ovs2"] } }) && ok;
    }
    if (wantsLocal) {
      await cap.exec(c, `give ${LOCAL_ITEM}`);
      await sleep(1000);
      ok = judge("single player, the local pickup", await list(c), { [LOCAL_ITEM]: LOCAL }) && ok;
    }
    if (wants(FORCE_ITEM)) ok = await checkForce(c, [["single player", c]]) && ok;
    if (rules.FuaOvTransient) {
      const dir = fs.mkdtempSync(path.join(os.tmpdir(), "fua-soundchannels-"));
      const save = path.join(dir, "transient.zds").replace(/\\/g, "/");
      await cap.exec(c, `save "${save}"`);
      await cap.waitTics(c, 10);
      await cap.exec(c, `load "${save}"`);
      await cap.waitInLevel(c, undefined, { pressThrough: true });
      await sleep(1000);
      ok = judge("single player, after a save and load", await list(c), { FuaOvTransient: TRANSIENT_LOADED }) && ok;
      fs.rmSync(dir, { recursive: true, force: true });
    }
    c.close();
  } finally {
    await stopInstance(inst);
  }
} else {
  // An observer is there only for the local pickup, which it must not hear.
  const set = await launchNetplay({ iwad, map: "MAP01", files: [pk3], players: 1, observers: wantsLocal ? 1 : 0, basePort: port, gamePort: port + 3000, cvars: extra, clientCvars: { ...extra, ...MUTED } });
  try {
    const player = set.clients[0];
    await assertMuted(player.c, "the player");
    if (wantsLocal) {
      await assertMuted(set.clients[1].c, "the observer");
      await cap.exec(player.c, `give ${LOCAL_ITEM}`);
      await sleep(1500);
      ok = judge("player, the local pickup", await list(player.c), { [LOCAL_ITEM]: LOCAL }) && ok;
      ok = judge("observer, the local pickup", await list(set.clients[1].c), { [LOCAL_ITEM]: LOCAL_OTHER }) && ok;
    }
    if (wants(FORCE_ITEM)) ok = await checkForce(player.c, [["player", player.c]]) && ok;
    await spawnAll(player.c, Object.keys(rules));
    await sleep(2500);
    ok = judge("player in a netgame", await list(player.c), rules);
    const late = await addClient(set, { role: "latejoin", cvars: { ...extra, ...MUTED } });
    await assertMuted(late.c, "the late joiner");
    await sleep(2500);
    // The late joiner hears only loops, which the server's record resends; its one-shots were over before it arrived.
    const joinerRules = Object.fromEntries(Object.entries(rules).map(([n, r]) => [n, r.joiner ? { what: r.what, ...r.joiner } : r]));
    ok = judge("late joiner (the server's looping record)", await list(late.c), joinerRules) && ok;
    if (!only || only.includes("FuaOvStart")) {
      // [Doruk-Aksoy] A client runs the stop before the server's sounds reach it, so the stop the server sends is what silences them.
      await spawnAll(player.c, ["FuaOvStart"]);
      await sleep(1000);
      ok = judge("player, A_StartSound before its stop", await list(player.c), { FuaOvStart: START }) && ok;
      await sleep(3500);
      for (const [who, cl] of [["player", player], ["late joiner", late]]) {
        ok = judge(`${who}, after A_StopSound(CHAN_BODY)`, await list(cl.c), { FuaOvStart: { what: START.what, expect: {}, gone: ["fua/ovs1", "fua/ovs2"] } }) && ok;
      }
    }
  } finally {
    await closeNetplay(set);
  }
}
console.log(ok ? "ALL PASS" : "FAILURES");
process.exit(ok ? 0 : 1);
