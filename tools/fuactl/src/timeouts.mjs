import { AsyncLocalStorage } from "node:async_hooks";
// [rc4l] Every wait fuactl makes, stretched by FUACTL_TIMEOUT_SCALE for an engine that runs slower than usual, such as one built with ThreadSanitizer.
export function timeoutScale(env = process.env) {
  const s = Number(env.FUACTL_TIMEOUT_SCALE);
  return Number.isFinite(s) && s >= 1 ? s : 1;
}

// [rc4l] A timeout in milliseconds under that scale.
export function scaled(ms, env = process.env) {
  return Math.round(ms * timeoutScale(env));
}

// [Doruk-Aksoy] Calls late() after ms with nothing heard, once what already reached this process's sockets is read, since a process held past the time runs its timers before reading them; returns what calls it off.
export function answerTimeout(late, ms) {
  let turn = null;
  const timer = setTimeout(() => { turn = setImmediate(late); }, ms);
  return () => { clearTimeout(timer); clearImmediate(turn); };
}

// [Doruk-Aksoy] Cvar values that leave an engine slow to answer, each with how far its waits stretch: the SPIR-V optimizer compiles every shader about 6 times slower, past 8 s on a busy machine.
export const SLOW_CVARS = { fua_dg_spirv_optimize: { 1: 4 } };

// [Doruk-Aksoy] How far an engine's waits stretch for the cvars it holds: the most any of them asks, else 1.
export function slowCvarScale(cvars, slow = SLOW_CVARS) {
  let s = 1;
  for (const [k, v] of Object.entries(cvars || {})) s = Math.max(s, slow[k]?.[String(v).trim()] ?? 1);
  return s;
}

// [Doruk-Aksoy] The slow cvars a console line sets ("k v" or "set k v", several split by ';'), as { k: v }.
export function slowCvarsSet(text, slow = SLOW_CVARS) {
  const out = {};
  for (const part of String(text ?? "").split(/[;\n]/)) {
    const words = part.trim().split(/\s+/);
    if (/^set[as]?$/i.test(words[0])) words.shift();
    const [name, value] = words;
    if (value !== undefined && Object.hasOwn(slow, name)) out[name] = value.replace(/^"|"$/g, "");
  }
  return out;
}

// [Doruk-Aksoy] How many times as long a level load is waited on by a scenario running beside others (--jobs), whose engines load slower on a shared machine.
export const BESIDE_LOAD_SCALE = 2;
const besideOthers = new AsyncLocalStorage();

// [Doruk-Aksoy] Runs fn, and everything it awaits, as a scenario beside others.
export function runBeside(fn) {
  return besideOthers.run(true, fn);
}

// [Doruk-Aksoy] BESIDE_LOAD_SCALE inside runBeside, else 1.
export function levelLoadScale() {
  return besideOthers.getStore() ? BESIDE_LOAD_SCALE : 1;
}
