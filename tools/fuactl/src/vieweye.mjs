// [Doruk-Aksoy] Reads how far the view's motion trails its aim, and how steadily what the player carries is drawn by it, out of fua_viewtrace's file.

const TAU = 2 * Math.PI, TIC_US = 1e6 / 35;
const rad = (d) => d * Math.PI / 180;

// [Doruk-Aksoy] The amplitude and phase of `points` ([seconds, degrees]) at one period, a constant and a steady drift beside it solved by least squares.
export function fitSine(points, period) {
  const w = TAU / period, n = 4, t0 = points[0]?.[0] ?? 0;
  const A = Array.from({ length: n }, () => Array(n + 1).fill(0));
  for (const [t, v] of points) {
    const f = [1, t - t0, Math.cos(w * t), Math.sin(w * t)];
    for (let r = 0; r < n; r++) { for (let c = 0; c < n; c++) A[r][c] += f[r] * f[c]; A[r][n] += f[r] * v; }
  }
  for (let p = 0; p < n; p++) {
    let best = p;
    for (let r = p + 1; r < n; r++) if (Math.abs(A[r][p]) > Math.abs(A[best][p])) best = r;
    [A[p], A[best]] = [A[best], A[p]];
    if (Math.abs(A[p][p]) < 1e-12) return { amp: NaN, phase: NaN };
    for (let r = 0; r < n; r++) {
      if (r === p) continue;
      const k = A[r][p] / A[p][p];
      for (let c = p; c <= n; c++) A[r][c] -= k * A[p][c];
    }
  }
  const c = A[2][n] / A[2][2], s = A[3][n] / A[3][3];
  return { amp: Math.hypot(c, s), phase: Math.atan2(s, c) };
}

// [Doruk-Aksoy] Milliseconds from the aim's swing to the same swing in the way the view moves, taken over a tic's travel, for a player running forward with the aim swept at `period` seconds.
export function motionLagMs(rows, period) {
  const aim = [], way = [];
  let yaw = 0, j = 0, prev = null;
  rows.forEach((r, i) => {
    yaw += r.deg;
    aim.push([r.us / 1e6, yaw]);
    while (r.us - rows[j].us > TIC_US) j++;
    if (!j) return;
    const a = rows[j - 1], dx = r.x - a.x, dy = r.y - a.y;
    if (Math.hypot(dx, dy) < 4) return;
    let h = Math.atan2(dy, dx) * 180 / Math.PI;
    if (prev !== null) h += 360 * Math.round((prev - h) / 360);
    prev = h;
    way.push([(a.us + r.us) / 2e6, h]);
  });
  const f = fitSine(aim, period), m = fitSine(way, period);
  const lag = (((m.phase - f.phase) % TAU) + TAU) % TAU;
  return { ms: lag / TAU * period * 1000, aimed: f.amp, moved: m.amp };
}

// [Doruk-Aksoy] Mean and worst (the 99.5th in a hundred) of a list.
export function spread(list) {
  const s = list.filter(Number.isFinite).sort((a, b) => a - b);
  if (!s.length) return { n: 0, mean: NaN, worst: NaN };
  return { n: s.length, mean: s.reduce((a, b) => a + b, 0) / s.length, worst: s[Math.min(s.length - 1, Math.floor(s.length * 0.995))] };
}

// [Doruk-Aksoy] How far followed actor `n` is drawn from `ahead` units in front of the eye, in each frame.
export function aheadError(rows, n, ahead) {
  return rows.map((r) => Math.hypot(r[`a${n}x`] - r.x - ahead * Math.cos(rad(r.yaw)), r[`a${n}y`] - r.y - ahead * Math.sin(rad(r.yaw))));
}

// [Doruk-Aksoy] How far followed actor `n` is drawn from its even circle of `radius` round the eye, `degPerTic` a tic, whose start is what fits it best.
export function orbitError(rows, n, radius, degPerTic) {
  const seen = rows.filter((r) => Number.isFinite(r[`a${n}x`]));
  const at = seen.map((r) => [r[`a${n}x`] - r.x, r[`a${n}y`] - r.y]);
  const turn = seen.map((r) => rad(degPerTic) * r.us / TIC_US);
  let c = 0, s = 0;
  at.forEach(([x, y], i) => { const a = Math.atan2(y, x) - turn[i]; c += Math.cos(a); s += Math.sin(a); });
  const start = Math.atan2(s, c);
  return at.map(([x, y], i) => Math.hypot(x - radius * Math.cos(start + turn[i]), y - radius * Math.sin(start + turn[i])));
}

// [Doruk-Aksoy] How far followed actor `n` is drawn from its even place by followed actor `to`, `dx`, `dy` off it in the world's directions.
export function besideError(rows, n, to, dx, dy) {
  return rows.map((r) => Math.hypot(r[`a${n}x`] - r[`a${to}x`] - dx, r[`a${n}y`] - r[`a${to}y`] - dy));
}

// [Doruk-Aksoy] How much an actor's place by the eye changes from frame to frame, in units per drawn frame, which a shake makes large where a trail does not.
export function shake(rows, n) {
  const out = [];
  for (let i = 2; i < rows.length; i++) {
    const at = (k) => [rows[k][`a${n}x`] - rows[k].x, rows[k][`a${n}y`] - rows[k].y];
    const [a, b, c] = [at(i - 2), at(i - 1), at(i)], t1 = rows[i - 1].us - rows[i - 2].us, t2 = rows[i].us - rows[i - 1].us;
    if (!(t1 > 0 && t2 > 0)) continue;
    out.push(Math.hypot((c[0] - b[0]) - (b[0] - a[0]) * t2 / t1, (c[1] - b[1]) - (b[1] - a[1]) * t2 / t1));
  }
  return out;
}
