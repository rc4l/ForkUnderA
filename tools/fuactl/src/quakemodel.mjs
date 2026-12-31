// [Doruk-Aksoy] Quake 2 MD2 and Quake 3 MD3 models written from vertices, for template maps that need a model file of either format, animated or not.

// [Doruk-Aksoy] A fixed-width, NUL-padded name field.
function name(buf, at, text, width) {
  buf.fill(0, at, at + width);
  buf.write(text.slice(0, width - 1), at, "latin1");
}

// [Doruk-Aksoy] An MD3 as FMD3Model::Load reads it, its `surfaces` each { frames, tris, uvs, shader }: keyframes [[x, y, z], ...] (z up, in model units at 1/64 precision, as many of them in every surface), triangles [[a, b, c], ...] and texture coordinates [[s, t], ...]; one surface may be given bare.
export function md3({ frames, tris, uvs, shader = "", surfaces = [{ frames, tris, uvs, shader }], label = "zx" }) {
  const nframes = surfaces[0]?.frames.length ?? 0;
  if (!nframes || surfaces.some((s) => s.frames.length !== nframes)) throw new Error("md3: every surface needs the same keyframes, one at least");
  if (surfaces.some((s) => s.frames.some((f) => f.length !== s.uvs.length))) throw new Error("md3: every frame needs one position per texture coordinate");
  const parts = surfaces.map((s, i) => md3Surface(s, surfaces.length > 1 ? `${label}${i}` : label));
  const header = 108, frameSize = 56;
  const ofsFrames = header, ofsSurfaces = ofsFrames + nframes * frameSize;
  const ofsEnd = ofsSurfaces + parts.reduce((n, p) => n + p.length, 0);
  const b = Buffer.alloc(ofsSurfaces);
  b.write("IDP3", 0, "latin1");
  b.writeInt32LE(15, 4);
  name(b, 8, label, 64);
  const ints = [0, nframes, 0, surfaces.length, 0, ofsFrames, ofsSurfaces, ofsSurfaces, ofsEnd];
  ints.forEach((v, i) => b.writeInt32LE(v, 72 + i * 4));
  for (let k = 0; k < nframes; k++) {
    const f = surfaces.flatMap((s) => s.frames[k]), at = ofsFrames + k * frameSize;
    for (let c = 0; c < 3; c++) {
      b.writeFloatLE(Math.min(...f.map((p) => p[c])), at + c * 4);
      b.writeFloatLE(Math.max(...f.map((p) => p[c])), at + 12 + c * 4);
    }
    b.writeFloatLE(Math.max(...f.map((p) => Math.hypot(...p))), at + 36);
    name(b, at + 40, `frame${k}`, 16);
  }
  return Buffer.concat([b, ...parts]);
}

// [Doruk-Aksoy] One of an MD3's surfaces, its offsets from its own start.
function md3Surface({ frames, tris, uvs, shader = "" }, label) {
  const nverts = uvs.length, nframes = frames.length;
  const surfHeader = 108, shaderSize = 68;
  const ofsShaders = surfHeader, ofsTris = ofsShaders + shaderSize, ofsST = ofsTris + tris.length * 12, ofsXyz = ofsST + nverts * 8;
  const surfEnd = ofsXyz + nverts * nframes * 8;
  const b = Buffer.alloc(surfEnd);
  b.write("IDP3", 0, "latin1");
  name(b, 4, label, 64);
  [0, nframes, 1, nverts, tris.length, ofsTris, ofsShaders, ofsST, ofsXyz, surfEnd].forEach((v, i) => b.writeInt32LE(v, 68 + i * 4));
  name(b, ofsShaders, shader, 64);
  tris.forEach((t, i) => t.forEach((v, c) => b.writeInt32LE(v, ofsTris + i * 12 + c * 4)));
  uvs.forEach(([u, v], i) => { b.writeFloatLE(u, ofsST + i * 8); b.writeFloatLE(v, ofsST + i * 8 + 4); });
  frames.forEach((f, k) => f.forEach((p, i) => {
    const at = ofsXyz + (k * nverts + i) * 8;
    p.forEach((c, j) => b.writeInt16LE(Math.round(c * 64), at + j * 2));
  }));
  return b;
}

// [Doruk-Aksoy] An MD2 over keyframes `frames` (each [[x, y, z], ...], z up, packed to bytes over each frame's own box), triangles `tris` and texture coordinates `uvs` in pixels of a skinW by skinH skin, as FMD2Model::Load reads it.
// [MGOOOOOO] `gl` writes GL commands, each { strip: [...] } or { fan: [...] } over vertex indices with each vertex's coordinate from `uvs` over the skin's size, where by default the list is only its end and the engine draws the triangles; `st` writes the texture coordinate table in place of `uvs`.
export function md2({ frames, tris, uvs, skinW = 64, skinH = 64, skin = "", gl = [], st = uvs }) {
  const nverts = frames[0]?.length ?? 0, nframes = frames.length;
  if (!nframes || frames.some((f) => f.length !== nverts)) throw new Error("md2: every frame needs the same vertices");
  if (st.length !== uvs.length) throw new Error("md2: st needs one coordinate per uv");
  const header = 68, frameSize = 40 + nverts * 4;
  const glWords = gl.reduce((n, c) => n + 1 + (c.strip || c.fan).length * 3, 1);
  const ofsSkins = header, ofsST = ofsSkins + (skin ? 64 : 0), ofsTris = ofsST + uvs.length * 4;
  const ofsFrames = ofsTris + tris.length * 12, ofsGl = ofsFrames + nframes * frameSize, ofsEnd = ofsGl + glWords * 4;
  const b = Buffer.alloc(ofsEnd);
  b.write("IDP2", 0, "latin1");
  [8, skinW, skinH, frameSize, skin ? 1 : 0, nverts, uvs.length, tris.length, glWords, nframes, ofsSkins, ofsST, ofsTris, ofsFrames, ofsGl, ofsEnd]
    .forEach((v, i) => b.writeInt32LE(v, 4 + i * 4));
  if (skin) name(b, ofsSkins, skin, 64);
  st.forEach(([u, v], i) => { b.writeInt16LE(u, ofsST + i * 4); b.writeInt16LE(v, ofsST + i * 4 + 2); });
  // [MGOOOOOO] A command is its corner count, negative for a fan, then each corner's s and t as fractions of the skin and its vertex.
  let at = ofsGl;
  for (const c of gl) {
    const corners = c.strip || c.fan;
    b.writeInt32LE(c.strip ? corners.length : -corners.length, at);
    at += 4;
    for (const v of corners) {
      b.writeFloatLE(uvs[v][0] / skinW, at);
      b.writeFloatLE(uvs[v][1] / skinH, at + 4);
      b.writeInt32LE(v, at + 8);
      at += 12;
    }
  }
  // [Doruk-Aksoy] A triangle is its vertex indices then its texture coordinate indices, a vertex's own coordinate here.
  tris.forEach((t, i) => t.forEach((v, c) => { b.writeInt16LE(v, ofsTris + i * 12 + c * 2); b.writeInt16LE(v, ofsTris + i * 12 + 6 + c * 2); }));
  frames.forEach((f, k) => {
    const at = ofsFrames + k * frameSize;
    const lo = [0, 1, 2].map((c) => Math.min(...f.map((p) => p[c])));
    const hi = [0, 1, 2].map((c) => Math.max(...f.map((p) => p[c])));
    const scale = lo.map((l, c) => (hi[c] - l) / 255 || 1);
    scale.forEach((v, c) => b.writeFloatLE(v, at + c * 4));
    lo.forEach((v, c) => b.writeFloatLE(v, at + 12 + c * 4));
    name(b, at + 24, `frame${k}`, 16);
    f.forEach((p, i) => p.forEach((c, j) => b.writeUInt8(Math.round((c - lo[j]) / scale[j]), at + 40 + i * 4 + j)));
  });
  return b;
}
