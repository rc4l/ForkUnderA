// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] DECORATE checks judged by markers: each check an actor that reaches Passed or Failed and spawns that marker, which ours is judged by in its world and UZDoom by its log.

// [Doruk-Aksoy] An actor written a line each: its properties, then its Spawn states, a label being a line ending in a colon.
export function actorDef(name, props = [], states = ["TNT1 A -1", "Stop"], num = null) {
  const lines = [`actor ${name}${num === null ? "" : ` ${num}`}`, "{", ...props.map((p) => `\t${p}`), "\tStates", "\t{", "\tSpawn:",
    ...states.map((st) => (/:$/.test(st) ? `\t${st}` : `\t\t${st}`)), "\t}", "}"];
  return lines.join("\n") + "\n";
}

export const dummy = (name, props = []) => actorDef(name, ["+NOGRAVITY", "+NOINTERACTION", ...props]);
export const spawn = (cls, x, y, z, flags = "SXF_NOCHECKPOSITION") => `TNT1 A 0 A_SpawnItemEx("${cls}", ${x}, ${y}, ${z}, 0, 0, 0, 0, ${flags})`;
// [Doruk-Aksoy] A_JumpIf on an expression, true jumping to Passed.
export const jumpIf = (expr) => `TNT1 A 0 A_JumpIf(${expr}, "Passed")`;
export const all = (...parts) => parts.join(" && ");

// [Doruk-Aksoy] The states that log a check's verdict and spawn its marker, kind "Pass" or "Fail".
export const markerState = (kind, id) => [`TNT1 A 0 A_Log("zxcheck ${id} ${kind.toLowerCase()}")`, spawn(`Zx${kind}_${id}`, 0, 0, 0), "TNT1 A -1", "Stop"];

// [Doruk-Aksoy] Whether a state line ends a sequence, so nothing may follow it before a label.
export const endsSequence = (st) => /^(Stop|Loop|Wait|Fail|Goto\b)/.test(st);

// [Doruk-Aksoy] A check's actor, its doomednum num: two tics to let the map settle, its states, then Failed unless they reached Passed ("Fail" is a DECORATE keyword).
export function checkActor(c, num, { className = `ZxChk_${c.id}`, verdictBy = false } = {}) {
  const verdict = [...(verdictBy ? [] : ["Passed:", ...markerState("Pass", c.id)]), "Failed:", ...markerState("Fail", c.id)];
  const fallThrough = endsSequence(c.states[c.states.length - 1]) ? [] : ["Goto Failed"];
  return actorDef(className, [...(c.vars || []), "+NOGRAVITY", ...(c.props || [])], ["TNT1 A 2", ...c.states, ...fallThrough, ...verdict], num);
}

// [Doruk-Aksoy] Each check's extra actors, both markers and its actor.
export const checksDecorate = (checks, numOf) => checks.map((c) => (c.defs || "") + dummy(`ZxPass_${c.id}`) + dummy(`ZxFail_${c.id}`) + checkActor(c, numOf(c), { verdictBy: c.verdictBy })).join("");

// [Doruk-Aksoy] What is wrong with one world's markers: a check with a fail marker or none.
export function judgeMarkers(actors, checks) {
  const has = (cls) => actors.some((a) => a.c === cls);
  return checks.flatMap((c) => (has(`ZxFail_${c.id}`) ? [`${c.id} (${c.what}) failed`] : has(`ZxPass_${c.id}`) ? [] : [`${c.id} (${c.what}) left no marker`]));
}

// [Doruk-Aksoy] What is wrong with a log of the checks, each logging its verdict.
export function judgeLogVerdicts(log, checks) {
  const results = new Map([...String(log).matchAll(/zxcheck (\w+) (pass|fail)/g)].map((m) => [m[1], m[2]]));
  return checks.flatMap((c) => {
    const v = results.get(c.id);
    return v === "pass" ? [] : [`${c.id} (${c.what}) ${v ? "failed" : "logged nothing"}`];
  });
}

export const verdictLine = (label, faults, pass) => (faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${pass}`);
