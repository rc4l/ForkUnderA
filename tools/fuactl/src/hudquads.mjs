// [rc4l] A HUD as the bridge's ui.hud records it, and what differs between two machines' HUDs quad by quad, for a script HUD that must draw the same everywhere.

// [rc4l] The recorded HUD's quads in draw order, those a script's ui code drew alone when script.
export async function readHud(c, { script = true } = {}) {
  const r = (await c.rpc("ui.hud", { script })) || {};
  return { w: r.w ?? 0, h: r.h ?? 0, recorded: !!r.recorded, quads: r.quads || [] };
}

const SAME = ["m", "k", "bl", "t", "s"];
const PLACE = ["x", "y", "w", "h"];
const COLOUR = ["r", "g", "b", "a"];

// [rc4l] One quad's differences from another's: its texture, kind, blend and translation exactly, its rectangle within tolerance pixels and its colour within a 255th or so.
export function diffQuad(a, b, { tolerance = 0.5, colour = 0.01 } = {}) {
  const out = [];
  for (const k of SAME) if ((a[k] ?? null) !== (b[k] ?? null)) out.push(`${k} ${JSON.stringify(a[k])}/${JSON.stringify(b[k])}`);
  for (const k of PLACE) if (Math.abs((a[k] ?? 0) - (b[k] ?? 0)) > tolerance) out.push(`${k} ${a[k]}/${b[k]}`);
  for (const k of COLOUR) if (Math.abs((a[k] ?? 1) - (b[k] ?? 1)) > colour) out.push(`${k} ${a[k]}/${b[k]}`);
  return out;
}

// [rc4l] What differs between HUD a and HUD b, at most `limit` lines: either one unrecorded, other screen sizes, the quad count, and each quad that differs.
export function diffHud(a, b, { tolerance = 0.5, limit = 8 } = {}) {
  if (!a.recorded || !b.recorded) return [`a HUD is not recorded: ${a.recorded}/${b.recorded}`];
  if (a.w !== b.w || a.h !== b.h) return [`screens ${a.w}x${a.h}/${b.w}x${b.h}`];
  const out = [];
  if (a.quads.length !== b.quads.length) out.push(`${a.quads.length}/${b.quads.length} quads`);
  const n = Math.min(a.quads.length, b.quads.length);
  for (let i = 0; i < n && out.length < limit; i++) {
    const d = diffQuad(a.quads[i], b.quads[i], { tolerance });
    if (d.length) out.push(`quad ${i} (${a.quads[i].m || "fill"}): ${d.join(", ")}`);
  }
  return out;
}

// [rc4l] A HUD held to a reference as a PASS or FAIL line: it must have quads, and none may differ.
export function hudVerdict(label, reference, got, opts = {}) {
  const diffs = reference.quads.length ? diffHud(reference, got, opts) : ["the reference HUD has no quads"];
  if (!diffs.length) return { line: `PASS ${label}: its HUD matches, ${got.quads.length} quads`, failed: 0 };
  return { line: `FAIL ${label}: its HUD differs (reference/this): ${diffs.join("; ")}`, failed: 1 };
}
