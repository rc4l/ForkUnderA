// [rc4l] A model's geometry on the CPU, which GL uploads and the backend resolves frames from: every keyframe's vertices back to back, and the indices an indexed format draws them by.

#ifndef ZX_MODELGEOMETRY_H
#define ZX_MODELGEOMETRY_H

#include "tarray.h"
#include "features/models/computation/modelnormal_compute.h"

struct FModelVertex
{
	float x, y, z;	// world position
	float u, v;		// texture coordinates
	unsigned packedNormal;   // [Doruk-Aksoy] UZDoom's 10:10:10 normal (ComputePackNormal), 0 for none

	void Set(float xx, float yy, float zz, float uu, float vv)
	{
		x = xx;
		y = yy;
		z = zz;
		u = uu;
		v = vv;
		packedNormal = 0;
	}

	void SetNormal(float nx, float ny, float nz)
	{
		packedNormal = zx::models::ComputePackNormal(nx, ny, nz);
	}
};

// [Doruk-Aksoy] Whether a backend holds a geometry resident: not yet asked, held, or refused (it does not fit), which its surfaces then draw from the CPU.
enum ModelGpuState { kModelGpuUnknown, kModelGpuResident, kModelGpuRefused };

// [rc4l] `indexed` says the surfaces are drawn by `indices` (MD3, voxels) rather than as consecutive vertices (MD2); `built` that the loader has filled it.
// [Doruk-Aksoy] `gpuState` and where the backend holds it, its vertices' and indices' first words, which only the main thread writes.
struct FModelGeometry
{
	TArray<FModelVertex> verts;
	TArray<unsigned int> indices;
	bool indexed;
	bool built;
	mutable int gpuState;
	mutable unsigned gpuVertWord, gpuIndexWord;

	FModelGeometry() : indexed(false), built(false), gpuState(kModelGpuUnknown), gpuVertWord(0), gpuIndexWord(0) {}
};

#endif // ZX_MODELGEOMETRY_H
