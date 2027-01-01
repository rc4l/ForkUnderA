// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/spritepack_compute.h"

#include <cmath>
#include <cstring>

namespace zx { namespace hwrender {

namespace {

unsigned Bits(float f) { unsigned u; std::memcpy(&u, &f, 4); return u; }
float Float(unsigned u) { float f; std::memcpy(&f, &u, 4); return f; }

// [rc4l] x as an 8-bit step that reads back as x exactly, as a colour made from bytes does.
bool Byte(float x, unsigned &out)
{
	if (!(x >= 0.f && x <= 1.f)) return false;
	const float q = std::nearbyint(x * 255.f);
	if (q / 255.f != x) return false;
	out = (unsigned)q;
	return true;
}

// [rc4l] x as a whole number from lo to hi.
bool Whole(float x, int lo, int hi, int &out)
{
	if (!(x >= (float)lo && x <= (float)hi) || x != std::floor(x)) return false;
	out = (int)x;
	return true;
}

bool AllZero(const float *f, int n)
{
	for (int i = 0; i < n; i++) if (f[i] != 0.f) return false;
	return true;
}

// [rc4l] The two values a quad's corners take on one texture axis, false when they take more.
bool TwoValues(const float v[4], float &a, float &b)
{
	a = b = v[0];
	for (int i = 1; i < 4; i++)
	{
		if (v[i] == a || v[i] == b) continue;
		if (a != b) return false;
		b = v[i];
	}
	return true;
}

} // namespace

SpriteFrameView ComputeSpriteFrameView(float frac, float perpX, float perpY, float pitchDeg, float stretch, float camX, float camY)
{
	const float ang = -pitchDeg * 3.14159265358979323846f / 180.f;
	return SpriteFrameView{ frac, perpX, perpY, std::cos(ang), std::sin(ang), stretch, camX, camY };
}

void ComputeSpriteMotionCorners(const SpriteCorner in[4], const SpriteMotion &m, const SpriteFrameView &v, SpriteCorner out[4])
{
	const float back = 1.f - v.frac;
	const float sx = m.dx * back, sh = m.dh * back, sy = m.dy * back;
	const float midX = (in[0].x + in[1].x + in[2].x + in[3].x) * 0.25f, midY = (in[0].y + in[1].y + in[2].y + in[3].y) * 0.25f;
	const float midZ = (in[0].z + in[1].z + in[2].z + in[3].z) * 0.25f;
	// [Doruk-Aksoy] The width's direction: the view's perpendicular, or square to the bearing from the camera to the slid middle, (0, 1) where they meet as UZDoom's atan2(0, 0) gives.
	float fx = v.perpX, fy = v.perpY;
	const float tm = (midX - m.cx) * m.px + (midZ - m.cy) * m.py;
	if (m.face)
	{
		const float rx = m.cx + v.perpX * tm - sx - v.camX, ry = m.cy + v.perpY * tm - sy - v.camY;
		const float l = std::sqrt(rx * rx + ry * ry);
		fx = l > 0.f ? -ry / l : 0.f;
		fy = l > 0.f ? rx / l : 1.f;
	}
	// [Doruk-Aksoy] One point turned about the tic centre, a face-camera width about the middle instead, and slid, as the shader does a corner and the middle.
	auto turn = [&](float x, float y, float z, SpriteCorner &o) {
		const float t = (x - m.cx) * m.px + (z - m.cy) * m.py;
		if (m.face)
		{
			o.x = m.cx + v.perpX * tm + fx * (t - tm) - sx;
			o.z = m.cy + v.perpY * tm + fy * (t - tm) - sy;
		}
		else
		{
			o.x = m.cx + v.perpX * t - sx;
			o.z = m.cy + v.perpY * t - sy;
		}
		o.y = y - sh;
	};
	for (int k = 0; k < 4; k++)
	{
		turn(in[k].x, in[k].y, in[k].z, out[k]);
		out[k].u = in[k].u;
		out[k].v = in[k].v;
	}
	if (!m.xy) return;
	SpriteCorner mid = {};
	turn(midX, midY, midZ, mid);
	const float ax = fx, az = fy, cs = v.cs, sn = v.sn, stretch = v.stretch;
	for (int k = 0; k < 4; k++)
	{
		// [Doruk-Aksoy] Height stretched before the turn and unstretched after, UZDoom's Scale pair about it.
		const float vx = out[k].x - mid.x, vy = (out[k].y - mid.y) * stretch, vz = out[k].z - mid.z;
		const float d = ax * vx + az * vz;
		out[k].x = mid.x + vx * cs + (-az * vy) * sn + ax * d * (1.f - cs);
		out[k].y = mid.y + (vy * cs + (az * vx - ax * vz) * sn) / stretch;
		out[k].z = mid.z + vz * cs + (ax * vy) * sn + az * d * (1.f - cs);
	}
}

bool ComputeSpritePack(const ScenePieceData &pd, const SpriteCorner corners[4], unsigned out[kSpriteWords], const SpriteMotion *motion)
{
	const float flood[8] = { pd.floodUx, pd.floodUy, pd.floodU0, pd.floodZ, pd.floodVx, pd.floodVy, pd.floodV0, pd.flood };
	const float normal[3] = { pd.nx, pd.ny, pd.nz };
	const float rest[6] = { pd.stackId, pd.animates, pd.plain, pd.scrollU, pd.scrollV, pd.warpStyle };
	if (!AllZero(flood, 8) || !AllZero(normal, 3) || !AllZero(rest, 6) || pd.warpSpeed != 1.f) return false;
	if (!AllZero(pd.glowTop, 4) || !AllZero(pd.glowBottom, 4) || !AllZero(pd.glowTopPlane, 4) || !AllZero(pd.glowBottomPlane, 4)) return false;
	if (!AllZero(pd.tint, 4) || !AllZero(pd.tintRange, 4)) return false;
	const float user[4] = { pd.actorRow, pd.user1, pd.user2, pd.user3 };
	if (!AllZero(user, 4)) return false;
	unsigned r, g, b, fr, fg, fb;
	if (!Byte(pd.r, r) || !Byte(pd.g, g) || !Byte(pd.b, b) || !Byte(pd.fogR, fr) || !Byte(pd.fogG, fg) || !Byte(pd.fogB, fb)) return false;
	int fogMode, mat, bright, texFlags, cpuLight;
	if (!Whole(pd.fogMode, -128, 127, fogMode) || !Whole(pd.matSlot, 0, 0xffff, mat) || !Whole(pd.brightSlot, 0, 0xffff, bright) ||
	    !Whole(pd.texFlags, 0, 0xffff, texFlags) || !Whole(pd.cpuLight, 0, 1, cpuLight)) return false;
	const float us[4] = { corners[0].u, corners[1].u, corners[2].u, corners[3].u };
	const float vs[4] = { corners[0].v, corners[1].v, corners[2].v, corners[3].v };
	float uA, uB, vA, vB;
	if (!TwoValues(us, uA, uB) || !TwoValues(vs, vA, vB)) return false;
	unsigned sel = 0;
	for (int k = 0; k < 4; k++)
	{
		out[k * 4 + 0] = Bits(corners[k].x);
		out[k * 4 + 1] = Bits(corners[k].y);
		out[k * 4 + 2] = Bits(corners[k].z);
		if (us[k] != uA) sel |= 1u << (2 * k);
		if (vs[k] != vA) sel |= 2u << (2 * k);
	}
	out[3] = Bits(uA); out[7] = Bits(uB); out[11] = Bits(vA); out[15] = Bits(vB);
	out[16] = r | (g << 8) | (b << 16) | (sel << 24);
	out[17] = fr | (fg << 8) | (fb << 16) | ((unsigned)(fogMode & 0xff) << 24);
	out[18] = (unsigned)mat | ((unsigned)bright << 16);
	out[19] = (unsigned)texFlags | ((unsigned)cpuLight << 16);
	out[20] = Bits(pd.softLight);
	out[21] = Bits(pd.fogDensity);
	out[22] = Bits(pd.alpha);
	out[23] = Bits(pd.desaturation);
	out[24] = Bits(pd.actorR);
	out[25] = Bits(pd.actorG);
	out[26] = Bits(pd.actorB);
	out[27] = motion == nullptr ? 0u : 1u | (motion->xy ? 2u : 0u) | (motion->face ? 4u : 0u);
	const float m[7] = { motion ? motion->cx : 0.f, motion ? motion->cy : 0.f, motion ? motion->px : 0.f, motion ? motion->py : 0.f,
		motion ? motion->dx : 0.f, motion ? motion->dh : 0.f, motion ? motion->dy : 0.f };
	for (int i = 0; i < 7; i++) out[28 + i] = Bits(m[i]);
	out[35] = 0;
	return true;
}

void ComputeSpriteUnpack(const unsigned in[kSpriteWords], int corner, ScenePieceData &pd, SpriteCorner &c)
{
	pd = ScenePieceData();
	const unsigned sel = in[16] >> 24;
	c.x = Float(in[corner * 4 + 0]);
	c.y = Float(in[corner * 4 + 1]);
	c.z = Float(in[corner * 4 + 2]);
	c.u = Float((sel >> (2 * corner)) & 1u ? in[7] : in[3]);
	c.v = Float((sel >> (2 * corner)) & 2u ? in[15] : in[11]);
	pd.r = (in[16] & 0xff) / 255.f;
	pd.g = ((in[16] >> 8) & 0xff) / 255.f;
	pd.b = ((in[16] >> 16) & 0xff) / 255.f;
	pd.softLight = Float(in[20]);
	pd.fogDensity = Float(in[21]);
	pd.alpha = Float(in[22]);
	pd.fogMode = (float)(signed char)(in[17] >> 24);
	pd.matSlot = (float)(in[18] & 0xffff);
	pd.fogR = (in[17] & 0xff) / 255.f;
	pd.fogG = ((in[17] >> 8) & 0xff) / 255.f;
	pd.fogB = ((in[17] >> 16) & 0xff) / 255.f;
	pd.warpSpeed = 1.f;
	pd.actorR = Float(in[24]);
	pd.actorG = Float(in[25]);
	pd.actorB = Float(in[26]);
	pd.cpuLight = (float)((in[19] >> 16) & 1u);
	pd.brightSlot = (float)(in[18] >> 16);
	pd.desaturation = Float(in[23]);
	pd.texFlags = (float)(in[19] & 0xffff);
}

unsigned ComputeSpriteRef(unsigned wordOffset, int corner)
{
	return 0x80000000u | wordOffset | (unsigned)corner;
}

unsigned ComputeGeneralRef(unsigned index)
{
	return index & 0x7fffffffu;
}

void ComputeSpriteLine(const SpriteCorner c[4], float &ex, float &ey)
{
	const float kLean = 0.01f;
	const bool upright = std::fabs(c[0].x - c[2].x) <= kLean && std::fabs(c[0].z - c[2].z) <= kLean && std::fabs(c[1].x - c[3].x) <= kLean && std::fabs(c[1].z - c[3].z) <= kLean;
	ex = upright ? 0.5f * (c[1].x - c[0].x) : 0.f;
	ey = upright ? 0.5f * (c[1].z - c[0].z) : 0.f;
}

static SpriteCorner Between(const SpriteCorner &a, const SpriteCorner &b, float t)
{
	const float s = 1.f - t;
	return { a.x * s + b.x * t, a.y * s + b.y * t, a.z * s + b.z * t, a.u * s + b.u * t, a.v * s + b.v * t };
}

void ComputeSpritePart(const SpriteCorner in[4], const SpriteCut &cut, SpriteCorner out[4])
{
	// [Doruk-Aksoy] A flipped quad's first two corners are its foot.
	const bool topFirst = in[0].y >= in[2].y;
	const float row[2] = { topFirst ? 1.f - cut.high : cut.low, topFirst ? 1.f - cut.low : cut.high };
	for (int k = 0; k < 4; k++)
	{
		const float across = k & 1 ? cut.to : cut.from;
		out[k] = Between(Between(in[0], in[1], across), Between(in[2], in[3], across), row[k >> 1]);
	}
}

void ComputeSpritePiece(const unsigned *words, unsigned ref, const SpriteFrameView &view, const SpriteCut &cut, unsigned at, unsigned out[kSpriteWords], unsigned refs[kSpritePieceRefs])
{
	static const int kCorner[6] = { 0, 1, 2, 2, 1, 3 };
	SpriteCorner in[4], part[4];
	if (ref & 0x80000000u)
	{
		const unsigned *w = words + (ref & 0x7ffffffcu);
		ScenePieceData record;
		for (int k = 0; k < 4; k++) ComputeSpriteUnpack(w, k, record, in[k]);
		if (w[27] != 0u)
		{
			// [Doruk-Aksoy] Turned and slid here, since a camera-facing one turns about a middle its part no longer has.
			SpriteCorner moved[4];
			const SpriteMotion m = { Float(w[28]), Float(w[29]), Float(w[30]), Float(w[31]), Float(w[32]), Float(w[33]), Float(w[34]), (w[27] & 2u) != 0u, (w[27] & 4u) != 0u };
			ComputeSpriteMotionCorners(in, m, view, moved);
			std::memcpy(in, moved, sizeof(in));
		}
		ComputeSpritePart(in, cut, part);
		std::memcpy(out, w, kSpriteWords * sizeof(unsigned));
		out[27] = 0u;
		const unsigned sel = w[16] >> 24;
		for (int k = 0; k < 4; k++)
		{
			out[k * 4 + 0] = Bits(part[k].x);
			out[k * 4 + 1] = Bits(part[k].y);
			out[k * 4 + 2] = Bits(part[k].z);
			out[(sel >> (2 * k)) & 1u ? 7 : 3] = Bits(part[k].u);
			out[(sel >> (2 * k)) & 2u ? 15 : 11] = Bits(part[k].v);
		}
		for (int v = 0; v < 6; v++) refs[v] = ComputeSpriteRef(at, kCorner[v]);
		return;
	}
	const unsigned *w = words + ref * 6;
	static const int kVertex[4] = { 0, 1, 2, 5 };
	for (int k = 0; k < 4; k++)
	{
		const unsigned *v = w + kVertex[k] * 6;
		in[k] = { Float(v[0]), Float(v[1]), Float(v[2]), Float(v[3]), Float(v[4]) };
	}
	ComputeSpritePart(in, cut, part);
	for (int v = 0; v < 6; v++)
	{
		const SpriteCorner &c = part[kCorner[v]];
		const unsigned vertex[6] = { Bits(c.x), Bits(c.y), Bits(c.z), Bits(c.u), Bits(c.v), w[v * 6 + 5] };
		std::memcpy(out + v * 6, vertex, sizeof(vertex));
		refs[v] = ComputeGeneralRef(at / 6 + (unsigned)v);
	}
}

bool ComputePassDrawsRun(unsigned run, unsigned ticRuns, bool cameraPass)
{
	return !cameraPass || run >= ticRuns;
}

bool ComputeTicSpritesSupported(bool bindless, bool bindsEachMaterial)
{
	return bindless || bindsEachMaterial;
}

bool ComputeTicAtlasChanged(unsigned builtGen, bool builtActive, unsigned gen, bool active)
{
	return builtGen != gen || builtActive != active;
}

int ComputeClosedPlaces(const char *packed, int count, int *place)
{
	int kept = 0;
	for (int k = 0; k < count; k++) place[k] = packed[k] ? kept++ : -1;
	return kept;
}

}} // namespace zx::hwrender
