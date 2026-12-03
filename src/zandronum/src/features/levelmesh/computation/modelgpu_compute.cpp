// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] A model surface drawn from geometry resident on the GPU.
#include "features/levelmesh/computation/modelgpu_compute.h"
#include "features/models/computation/modelnormal_compute.h"

#include <cmath>
#include <cstddef>
#include <cstring>

namespace zx { namespace levelmesh {

bool ComputeGpuModelWanted(bool enabled, bool supported, bool drawnOnly, bool flatSurface, int gpuState)
{
	return enabled && supported && drawnOnly && !flatSurface && gpuState != 2;
}

unsigned ComputeModelGeoWords(unsigned nverts, unsigned nindices)
{
	return nverts * kModelVertexWords + nindices;
}

unsigned ComputeModelGeoCapacity(unsigned long long need, unsigned long long maxWords)
{
	if (need > maxWords) return 0;
	unsigned long long want = need + need / 2;
	if (want < (1ull << 20)) want = 1ull << 20;
	if (want > maxWords) want = maxWords;
	return want > 0xFFFFFFFFull ? 0xFFFFFFFFu : (unsigned)want;
}

ModelGeoPlace ComputeModelGeoPack(const float *verts, unsigned nverts, const unsigned *indices, unsigned nindices, unsigned at, unsigned *out)
{
	const ModelGeoPlace place = { at, at + nverts * kModelVertexWords };
	if (nverts > 0) memcpy(out, verts, (size_t)nverts * kModelVertexWords * sizeof(unsigned));
	if (nindices > 0) memcpy(out + nverts * kModelVertexWords, indices, (size_t)nindices * sizeof(unsigned));
	return place;
}

void ComputeModelRecord(const ModelRecordIn &in, unsigned out[kModelRecordWords])
{
	const bool lerp = in.base1 != in.base2 && in.inter > 0.f;
	const float inter = lerp ? in.inter : 0.f;
	out[0] = in.firstRef;
	out[1] = in.piece;
	out[2] = in.place.vertWord + in.base1 * kModelVertexWords;
	out[3] = in.place.vertWord + in.base2 * kModelVertexWords;
	memcpy(&out[4], &inter, sizeof(inter));
	out[5] = in.indexed ? in.place.indexWord + in.firstIndex : (kModelSequential | in.firstIndex);
	out[6] = in.matrixWord;
	out[7] = 0;
}

unsigned ComputeModelRef(unsigned recordWord)
{
	return kModelRefFlag | (recordWord & (kModelRefFlag - 1));
}

// [Doruk-Aksoy] Word i of a buffer of n, held to its last as the shader holds its reads.
static unsigned Held(const unsigned *words, unsigned n, unsigned i)
{
	return n == 0 ? 0u : words[i < n ? i : n - 1];
}

static float HeldF(const unsigned *words, unsigned n, unsigned i)
{
	const unsigned w = Held(words, n, i);
	float f;
	memcpy(&f, &w, sizeof(f));
	return f;
}

// [Doruk-Aksoy] The geometry words a corner reads from both keyframes, its record's lerp and its matrix's first word, as ComputeModelCorner and the shader find them.
struct CornerWords { unsigned a, b, matrixWord; float inter; };

static bool CornerOf(const unsigned *dynWords, unsigned ndyn, const unsigned *geoWords, unsigned ngeo, unsigned ref, unsigned vertexIndex, CornerWords &out)
{
	if ((ref & 0xC0000000u) != kModelRefFlag) return false;
	const unsigned r = ref & (kModelRefFlag - 1);
	const unsigned i = vertexIndex - Held(dynWords, ndyn, r);
	const unsigned idx = Held(dynWords, ndyn, r + 5);
	const unsigned vi = (idx & kModelSequential) != 0 ? (idx & ~kModelSequential) + i : Held(geoWords, ngeo, idx + i);
	out.a = Held(dynWords, ndyn, r + 2) + vi * kModelVertexWords;
	out.b = Held(dynWords, ndyn, r + 3) + vi * kModelVertexWords;
	out.inter = HeldF(dynWords, ndyn, r + 4);
	out.matrixWord = Held(dynWords, ndyn, r + 6);
	return true;
}

bool ComputeModelCorner(const unsigned *dynWords, unsigned ndyn, const unsigned *geoWords, unsigned ngeo, unsigned ref, unsigned vertexIndex, float out[5])
{
	CornerWords w;
	if (!CornerOf(dynWords, ndyn, geoWords, ngeo, ref, vertexIndex, w)) return false;
	const unsigned a = w.a, b = w.b;
	const float inter = w.inter;
	float p[3];
	for (unsigned c = 0; c < 3; c++)
	{
		const float pa = HeldF(geoWords, ngeo, a + c);
		p[c] = pa + (HeldF(geoWords, ngeo, b + c) - pa) * inter;
	}
	const unsigned mw = w.matrixWord;
	float m[16];
	for (unsigned k = 0; k < 16; k++) m[k] = HeldF(dynWords, ndyn, mw + k);
	for (unsigned c = 0; c < 3; c++) out[c] = m[c] * p[0] + m[4 + c] * p[1] + m[8 + c] * p[2] + m[12 + c];
	out[3] = HeldF(geoWords, ngeo, a + 3);
	out[4] = HeldF(geoWords, ngeo, a + 4);
	return true;
}

bool ComputeModelCornerNormal(const unsigned *dynWords, unsigned ndyn, const unsigned *geoWords, unsigned ngeo, unsigned ref, unsigned vertexIndex, float out[3])
{
	CornerWords w;
	if (!CornerOf(dynWords, ndyn, geoWords, ngeo, ref, vertexIndex, w)) return false;
	out[0] = out[1] = out[2] = 0.f;
	float na[3], nb[3], n[3];
	zx::models::ComputeUnpackNormal(Held(geoWords, ngeo, w.a + 5), na);
	zx::models::ComputeUnpackNormal(Held(geoWords, ngeo, w.b + 5), nb);
	for (unsigned c = 0; c < 3; c++) n[c] = na[c] + (nb[c] - na[c]) * w.inter;
	if (n[0] * n[0] + n[1] * n[1] + n[2] * n[2] < 1e-12f) return true;
	// [Doruk-Aksoy] The 3x3's columns a, b and c; the inverse transpose's are b x c, c x a and a x b over the determinant, of which only the sign survives the normalize, keeping a mirrored model's normals facing out.
	float col[3][3];
	for (unsigned k = 0; k < 3; k++)
		for (unsigned r = 0; r < 3; r++) col[k][r] = HeldF(dynWords, ndyn, w.matrixWord + k * 4 + r);
	float cross[3][3];
	for (unsigned k = 0; k < 3; k++)
	{
		const float *p = col[(k + 1) % 3], *q = col[(k + 2) % 3];
		cross[k][0] = p[1] * q[2] - p[2] * q[1];
		cross[k][1] = p[2] * q[0] - p[0] * q[2];
		cross[k][2] = p[0] * q[1] - p[1] * q[0];
	}
	const float det = col[0][0] * cross[0][0] + col[0][1] * cross[0][1] + col[0][2] * cross[0][2];
	if (std::fabs(det) < 1e-12f) return true;
	const float sign = det < 0.f ? -1.f : 1.f;
	float t[3];
	for (unsigned r = 0; r < 3; r++) t[r] = sign * (n[0] * cross[0][r] + n[1] * cross[1][r] + n[2] * cross[2][r]);
	const float tl = std::sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
	for (unsigned c = 0; c < 3; c++) out[c] = t[c] / tl;
	return true;
}

// [Doruk-Aksoy] Each corner of a span from keyframe base, in order, to visit(i, vertex); false when the span reads outside or has no corner.
template <typename Visit>
static bool ForEachSpanCorner(const float *verts, unsigned nverts, const unsigned *indices, unsigned nindices, unsigned base, unsigned firstIndex, unsigned count, Visit visit)
{
	if (verts == nullptr || count == 0) return false;
	if (indices != nullptr && (firstIndex > nindices || count > nindices - firstIndex)) return false;
	for (unsigned i = 0; i < count; i++)
	{
		const unsigned vi = indices != nullptr ? indices[firstIndex + i] : firstIndex + i;
		if (base + vi >= nverts) return false;
		visit(i, verts + kModelVertexWords * (base + vi));
	}
	return true;
}

bool ComputeModelSpanBox(const float *verts, unsigned nverts, const unsigned *indices, unsigned nindices, unsigned base, unsigned firstIndex, unsigned count, float box[6])
{
	return ForEachSpanCorner(verts, nverts, indices, nindices, base, firstIndex, count, [box](unsigned i, const float *v)
	{
		for (unsigned c = 0; c < 3; c++)
		{
			if (i == 0 || v[c] < box[c]) box[c] = v[c];
			if (i == 0 || v[c] > box[3 + c]) box[3 + c] = v[c];
		}
	});
}

bool ComputeModelSpanUVInside(const float *verts, unsigned nverts, const unsigned *indices, unsigned nindices, unsigned base, unsigned firstIndex, unsigned count)
{
	bool inside = true;
	const bool read = ForEachSpanCorner(verts, nverts, indices, nindices, base, firstIndex, count, [&inside](unsigned, const float *v)
	{
		if (!(v[3] >= 0.f && v[3] <= 1.f && v[4] >= 0.f && v[4] <= 1.f)) inside = false;
	});
	return read && inside;
}

void ComputeModelBoxUnder(const float a[6], const float b[6], const float *m, float out[6])
{
	float lo[3], hi[3];
	for (unsigned c = 0; c < 3; c++)
	{
		lo[c] = a[c] < b[c] ? a[c] : b[c];
		hi[c] = a[3 + c] > b[3 + c] ? a[3 + c] : b[3 + c];
	}
	for (unsigned k = 0; k < 8; k++)
	{
		const float p[3] = { (k & 1) ? hi[0] : lo[0], (k & 2) ? hi[1] : lo[1], (k & 4) ? hi[2] : lo[2] };
		for (unsigned c = 0; c < 3; c++)
		{
			const float w = m[c] * p[0] + m[4 + c] * p[1] + m[8 + c] * p[2] + m[12 + c];
			if (k == 0 || w < out[c]) out[c] = w;
			if (k == 0 || w > out[3 + c]) out[3 + c] = w;
		}
	}
}

}} // namespace zx::levelmesh
