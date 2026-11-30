// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/levelmesh/modelmesh.h"
#include "features/levelmesh/staticmesh.h"
#include "features/levelmesh/captureshading.h"   // [rc4l] CaptureShading, the light model for a GL colormap
#include "features/levelmesh/flatmesh.h"   // [rc4l] DynamicCaptureActive, StackCaptureSlot, MirrorCaptureView
#include "features/levelmesh/computation/modelsurface_compute.h"   // [Doruk-Aksoy] ComputeModelSurfaceCorners
#include "features/levelmesh/computation/modelgpu_compute.h"   // [Doruk-Aksoy] ComputeGpuModelWanted

#include "features/models/modelgeometry.h"
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads
#include "tarray.h"
#include "c_dispatch.h"
#include "c_cvars.h"

// [rc4l] Off switch for the whole capture, so a model fault can be told apart from a mesh fault
// without a rebuild -- the same role fua_dg_skyportal plays for the sky.
CVAR(Bool, fua_mesh_models, true, CVAR_ARCHIVE)
// [Doruk-Aksoy] Off: every model surface is blended and placed on the CPU again, to compare against the GPU's.
CVAR(Bool, fua_mesh_gpumodels, true, CVAR_FUA_DEV_MODE)
// [Doruk-Aksoy] Off: every model takes its actor's single light from the CPU again, as Zandronum 3.3 lights it, for an A/B against per-pixel lights.
CVAR(Bool, fua_mesh_modellights, true, CVAR_FUA_DEV_MODE)

namespace zx { namespace levelmesh {

// [Doruk-Aksoy] ComputeModelSurfaceCorners reads kModelVertexWords words a model vertex and writes five floats a mesh vertex.
static_assert(sizeof(FModelVertex) == kModelVertexWords * sizeof(float) && sizeof(MeshVertex) == 5 * sizeof(float), "a model vertex's words and a mesh vertex's five floats");

// [rc4l] Who hears the captured pieces (SetModelPieceListener).
static ModelPieceListener g_pieceListener = NULL;

void SetModelPieceListener(ModelPieceListener listener) { g_pieceListener = listener; }

// [Doruk-Aksoy] What one storage buffer of the backend's device binds, set only by a Vulkan device, which draws model surfaces from resident geometry; 0 for none.
static unsigned long long g_gpuModelStorage = 0;
void SetGpuModelStorage(unsigned long long maxStorageBytes) { g_gpuModelStorage = maxStorageBytes; }
unsigned long long GpuModelStorage() { return g_gpuModelStorage; }

bool ModelLightsPerPixel() { return fua_mesh_modellights; }

bool GpuModelWanted(const FModelGeometry *geometry, ModelCaptureKind kind, bool flatSurface)
{
	return geometry != NULL && ComputeGpuModelWanted(fua_mesh_gpumodels, g_gpuModelStorage > 0, kind == kModelDraw, flatSurface, geometry->gpuState);
}

void GpuModelSurfacePiece(const FModelGeometry *geometry, unsigned base1, unsigned base2, float inter, unsigned firstIndex, MeshPiece &mp)
{
	mp.gpuGeometry = geometry;
	mp.gpuBase1 = base1;
	mp.gpuBase2 = base2;
	mp.gpuInter = inter;
	mp.gpuFirstIndex = firstIndex;
}

namespace {

// [rc4l] The model being captured: its look, its matrix, its actor, and whether it was derived and only checked.
MeshPiece g_look;
const float *g_matrix = NULL;
const void *g_who = NULL;
ModelCaptureKind g_kind = kModelDraw;
// [Doruk-Aksoy] The matrix's index among the frame's (DynAddMatrix), added with the model's first surface, or -1.
int g_matrixIndex = -1;

int g_models = 0, g_surfaces = 0, g_triangles = 0, g_skipped = 0;
// [rc4l] Every model GL started to draw, captured or not, and the walk the last one was in, so "not drawn" and "not ours" read apart.
int g_begins = 0;
bool g_lastMainView = false;

// [rc4l] Where the triangles LANDED. A count proves the capture ran and says nothing about whether
// what it produced is in front of the camera -- and from outside, those two failures look the same.
float g_bbMin[3] = { 0, 0, 0 }, g_bbMax[3] = { 0, 0, 0 };
float g_lastSort[3] = { 0, 0, 0 };
// The piece as handed over, so "invisible" can be told from "drawn black" or "drawn at alpha zero".
float g_lastAlpha = 0.f, g_lastRGB[3] = { 0, 0, 0 };
int g_lastBlend = -1, g_lastLight = -1;
const void *g_lastMaterial = NULL;
bool g_haveBB = false;

// Scratch, kept across surfaces: a model surface is a few hundred triangles and this function runs
// per surface per model per frame, so the allocation is worth not repeating.
TArray<MeshVertex> g_tris;

} // namespace

void ModelPieceLook(int lightLevel, int fogLevel, int extraLight, const FColormap &cm, bool fullbright, const float dyn[3], unsigned thingColor,
	const zx::sprites::SpriteDrawLook &look, int blendMode, float x, float y, float z, MeshPiece &mp)
{
	mp = MeshPiece();
	mp.range.offset = 0;
	mp.range.count = 0;
	mp.dynLightIndex = -1;
	mp.lightLevel = lightLevel;
	mp.lightColor = cm.LightColor.d;
	mp.fadeColor = cm.FadeColor.d;
	// [rc4l] GL's shader multiplies a model by the actor's ThingColor as it does a sprite.
	CaptureSpriteShading(lightLevel, fogLevel, extraLight, cm, look, thingColor, mp);
	// [rc4l] The light is the CPU's, exactly as it is for a sprite: gl_SetDynSpriteLight has already
	// run for this actor and left its answer in the render state, having applied r_light_sprites and
	// DONTLIGHTSELF. A shader loop over the level's lights knows neither.
	if (!fullbright) { mp.dynR = dyn[0]; mp.dynG = dyn[1]; mp.dynB = dyn[2]; }
	mp.cpuLight = true;   // [rc4l] its dynamic light is the CPU's, as a sprite's is
	// [rc4l] No plane normal, so the backend skips its surface facing test, as for a billboard.
	// [Doruk-Aksoy] A per-pixel model's normals come per vertex from its resident geometry instead (ModelPixelLight, the dynamic vertex shader's fuaModelNormal).
	mp.normX = mp.normY = mp.normZ = 0.f;
	mp.blendMode = blendMode;
	// The actor's own position, so the back-to-front sort puts a translucent model where the actor
	// is rather than where its first triangle happens to be.
	mp.sortX = x; mp.sortY = y; mp.sortZ = z;
	mp.quad = false;
	// [rc4l] Solid, which is what separates a model from every other dynamic piece: it is a closed
	// shell, so its near panels must hide its far ones. Left in the sorted depth-write-off pass
	// with the sprites, a car draws its own interior floor and seats through the bodywork.
	mp.solid = true;
}

void ModelCaptureBegin(const MeshPiece &look, const float *modelToWorld, const void *who, ModelCaptureKind kind)
{
	g_look = look;
	g_matrix = modelToWorld;
	g_who = who;
	g_kind = kind;
	g_matrixIndex = -1;
	g_begins++;
	g_lastMainView = MainView();
	if (ModelCaptureActive()) g_models++;
}

void ModelCaptureEnd()
{
	g_matrix = NULL;
	g_who = NULL;
}

bool ModelCaptureActive()
{
	// [rc4l] NOT gated on the backend presenting, and that is deliberate -- the sprites are not
	// either. BackendPresenting means the Diligent window is covering GL's, which is false in a
	// side-by-side session where BOTH windows are live: gating on it left the Vulkan window with no
	// models in exactly the configuration used to compare the two renderers. The mesh is what a
	// backend draws from, so it is filled whenever there is something to put in it.
	// [rc4l] ...and only from a walk the backend draws again, each kept for its own pass, since wdiexsec's mirror walks once wiped a barrel the player's had already drawn.
	return fua_mesh_models && g_matrix != NULL && DynamicCaptureActive();
}

void ModelStatsReset() { g_models = g_surfaces = g_triangles = g_skipped = g_begins = 0; g_haveBB = false; }
static void ModelBeginsGet(int &begins, bool &mainView) { begins = g_begins; mainView = g_lastMainView; }

void ModelStatsGet(int &models, int &surfaces, int &triangles, int &skipped)
{
	models = g_models; surfaces = g_surfaces; triangles = g_triangles; skipped = g_skipped;
}

void ModelBoundsGet(float *mn, float *mx, float *lastSort)
{
	for (int c = 0; c < 3; c++) { mn[c] = g_bbMin[c]; mx[c] = g_bbMax[c]; lastSort[c] = g_lastSort[c]; }
}

void ModelPieceGet(float &alpha, int &blend, int &light, float *rgb, const void *&material)
{
	alpha = g_lastAlpha; blend = g_lastBlend; light = g_lastLight; material = g_lastMaterial;
	for (int c = 0; c < 3; c++) rgb[c] = g_lastRGB[c];
}

void CaptureModelSurface(const FModelGeometry *geometry, unsigned int base1, unsigned int base2,
	float inter, unsigned int firstIndex, unsigned int indexCount,
	const void *material, int translation)
{
	if (!ModelCaptureActive() || geometry == NULL || material == NULL) return;
	if (GpuModelWanted(geometry, g_kind, g_look.flatSurface))
	{
		EmitGpuModelSurface(geometry, base1, base2, inter, firstIndex, indexCount, material, translation);
		return;
	}
	// [rc4l] No index buffer means the draw was sequential, not that there is nothing to draw: MD2 keeps one vertex per corner, MD3 and voxels are indexed.
	const unsigned int *idx = geometry->indexed && geometry->indices.Size() ? &geometry->indices[0] : NULL;
	g_tris.Resize(indexCount);
	if (!ComputeModelSurfaceCorners(geometry->verts.Size() ? &geometry->verts[0].x : NULL, geometry->verts.Size(), idx, geometry->indices.Size(),
		ModelSurfaceSpan{ base1, base2, inter, firstIndex, indexCount }, g_matrix, indexCount ? &g_tris[0].x : NULL))
	{
		g_skipped++;
		return;
	}
	EmitModelSurface(&g_tris[0], indexCount, material, translation);
}

void ModelSurfaceSkipped()
{
	if (ModelCaptureActive()) g_skipped++;
}

// [Doruk-Aksoy] The box fua_models reports grown to take in a surface's corners.
static void NoteBounds(const MeshVertex *tris, unsigned int count)
{
	for (unsigned int i = 0; i < count; i++)
	{
		const float w[3] = { tris[i].x, tris[i].z, tris[i].y };
		for (int c = 0; c < 3; c++)
		{
			if (!g_haveBB || w[c] < g_bbMin[c]) g_bbMin[c] = w[c];
			if (!g_haveBB || w[c] > g_bbMax[c]) g_bbMax[c] = w[c];
		}
		g_haveBB = true;
	}
}

// [Doruk-Aksoy] The piece fua_models reports as the last one handed over: its look and its material.
static void NoteLast(const MeshPiece &mp, const void *material)
{
	g_lastSort[0] = mp.sortX; g_lastSort[1] = mp.sortY; g_lastSort[2] = mp.sortZ;
	g_lastAlpha = mp.alpha; g_lastBlend = mp.blendMode; g_lastLight = mp.lightLevel;
	g_lastRGB[0] = mp.colorR; g_lastRGB[1] = mp.colorG; g_lastRGB[2] = mp.colorB;
	g_lastMaterial = material;
}

ModelPlacing ModelPlacingNow()
{
	const ModelPlacing at = { fua_mesh_models && DynamicCaptureActive(), MirrorCaptureView(), StackCaptureSlot() };
	return at;
}

void ModelSurfacePiece(const MeshPiece &look, const ModelPlacing &at, const void *material, int translation, int matrixIndex, MeshPiece &out)
{
	out = look;
	// [rc4l] The FMaterial itself, not its FTexture, as the backend resolves MeshPiece::material AS an FMaterial and faults on the inner pointer.
	out.material = material;
	out.mirrorView = at.mirrorView;
	out.stackSlot = at.stackSlot;
	out.translation = translation;
	out.modelMatrix = matrixIndex;
}

int ModelPlaced(const float *matrix, const MeshPiece &look, const void *lastMaterial, const MeshVertex *verts, unsigned int nverts, unsigned int surfaces, unsigned int triangles, unsigned int skipped)
{
	g_begins++;
	g_lastMainView = MainView();
	if (!fua_mesh_models || !DynamicCaptureActive()) return -1;
	g_models++;
	g_skipped += (int)skipped;
	if (surfaces == 0) return -1;
	NoteBounds(verts, nverts);
	NoteLast(look, lastMaterial);
	g_surfaces += (int)surfaces;
	g_triangles += (int)triangles;
	return DynAddMatrix(matrix);
}

void EmitGpuModelSurface(const FModelGeometry *geometry, unsigned base1, unsigned base2, float inter, unsigned firstIndex, unsigned indexCount,
	const void *material, int translation)
{
	if (!ModelCaptureActive() || material == NULL || indexCount == 0) return;
	MeshPiece mp;
	const ModelPlacing at = { true, MirrorCaptureView(), StackCaptureSlot() };
	ModelSurfacePiece(g_look, at, material, translation, g_look.modelMatrix, mp);
	NoteLast(mp, mp.material);
	if (g_matrixIndex < 0) g_matrixIndex = DynAddMatrix(g_matrix);
	mp.modelMatrix = g_matrixIndex;
	GpuModelSurfacePiece(geometry, base1, base2, inter, firstIndex, mp);
	DynAppendGpuModel(indexCount, mp);
	g_surfaces++;
	g_triangles += (int)(indexCount / 3);
}

void EmitModelSurface(const MeshVertex *tris, unsigned int indexCount, const void *material, int translation)
{
	if (!ModelCaptureActive() || material == NULL || indexCount == 0) return;
	NoteBounds(tris, indexCount);
	MeshPiece mp;
	const ModelPlacing at = { true, MirrorCaptureView(), StackCaptureSlot() };
	ModelSurfacePiece(g_look, at, material, translation, g_look.modelMatrix, mp);
	NoteLast(mp, mp.material);

	// [rc4l] GL's surfaces are only compared: GL draws its frame before the backend's scene, which clears the stream they would go to.
	if (g_kind == kModelFromGL)
	{
		if (g_pieceListener != NULL) g_pieceListener(g_who, true, mp, tris, (int)indexCount);
		return;
	}
	if (g_kind == kModelChecked && g_pieceListener != NULL) g_pieceListener(g_who, false, mp, tris, (int)indexCount);
	if (g_matrixIndex < 0) g_matrixIndex = DynAddMatrix(g_matrix);
	mp.modelMatrix = g_matrixIndex;
	DynAppend(tris, indexCount, mp);
	g_surfaces++;
	g_triangles += (int)(indexCount / 3);
}

}} // namespace zx::levelmesh

DEV_MODE_CCMD(fua_models)
{
	int models = 0, surfaces = 0, triangles = 0, skipped = 0;
	zx::levelmesh::ModelStatsGet(models, surfaces, triangles, skipped);
	Printf("models: %d captured last frame, %d surfaces, %d triangles, %d surfaces skipped\n",
		models, surfaces, triangles, skipped);
	{
		float mn[3], mx[3], sort[3];
		zx::levelmesh::ModelBoundsGet(mn, mx, sort);
		Printf("  world bounds x %.0f..%.0f  up %.0f..%.0f  y %.0f..%.0f   last actor at %.0f,%.0f,%.0f\n",
			mn[0], mx[0], mn[1], mx[1], mn[2], mx[2], sort[0], sort[1], sort[2]);
	}
	{
		float alpha = 0.f, rgb[3] = { 0, 0, 0 };
		int blend = -1, light = -1;
		const void *material = NULL;
		zx::levelmesh::ModelPieceGet(alpha, blend, light, rgb, material);
		Printf("  last piece: alpha %.3f  blend %d  light %d  rgb %.2f,%.2f,%.2f  material %s\n",
			alpha, blend, light, rgb[0], rgb[1], rgb[2], material ? "yes" : "NULL");
	}
	{
		int begins = 0;
		bool mainView = false;
		zx::levelmesh::ModelBeginsGet(begins, mainView);
		Printf("  %d model draws started since the reset, the last in %s view\n", begins, mainView ? "the player's" : "a camera's");
	}
	Printf("  capture is %s\n", fua_mesh_models ? "on" : "off");
}
