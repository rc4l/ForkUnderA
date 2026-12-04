// [rc4l] Every wait fuactl makes, stretched by FUACTL_TIMEOUT_SCALE for an engine that runs slower than usual, such as one built with ThreadSanitizer.
export function timeoutScale(env = process.env) {
  const s = Number(env.FUACTL_TIMEOUT_SCALE);
  return Number.isFinite(s) && s >= 1 ? s : 1;
}

// [rc4l] A timeout in milliseconds under that scale.
export function scaled(ms, env = process.env) {
  return Math.round(ms * timeoutScale(env));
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
