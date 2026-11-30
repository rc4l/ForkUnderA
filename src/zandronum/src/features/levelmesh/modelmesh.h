// [rc4l] Models, resolved on the CPU and handed to the dynamic mesh.
//
// A model is drawn by GL as two frames of vertices plus an interpolation factor, lerped in the
// vertex shader, under a per-object matrix. None of that survives the trip to a backend that has
// neither an interpolation factor nor a per-piece transform. So the frame is resolved here instead:
// lerp the two frames, apply the matrix, and append world-space triangles to the same dynamic
// stream sprites and decals use -- which already carries material, translation, blend mode and the
// CPU-folded lighting, and already sorts back to front.
//
// This is Option A in docs/models-scope.md. Option B (port the model renderer, keep the lerp on the
// GPU) is the better end state and a second draw path; this is the one that makes models visible.

#ifndef ZX_LEVELMESH_MODELMESH_H
#define ZX_LEVELMESH_MODELMESH_H

#include "features/levelmesh/staticmesh.h"   // [rc4l] MeshPiece
#include "features/sprites/computation/spritestyle_compute.h"   // [rc4l] SpriteDrawLook

class FMaterial;
struct FModelGeometry;
struct FColormap;

namespace zx { namespace levelmesh {

// [rc4l] The look a model's surfaces share, the same for GL's capture and the derived model: light, colour, the actor's dynamic light, Draw's translucent setup and sort point.
// [Doruk-Aksoy] fogLevel is the light its fog takes, Draw's foglevel (ComputeSpriteFogLevel).
void ModelPieceLook(int lightLevel, int fogLevel, int extraLight, const FColormap &cm, bool fullbright, const float dyn[3], unsigned thingColor,
	const zx::sprites::SpriteDrawLook &look, int blendMode, float x, float y, float z, MeshPiece &mp);

// [rc4l] What becomes of a model's surfaces: drawn, drawn and noted as derived for fua_sprite_check, or GL's, only noted for it.
enum ModelCaptureKind { kModelDraw, kModelChecked, kModelFromGL };

// [rc4l] Bracket one actor's model: its look, its column-major model-to-world matrix and its actor, which is where its surfaces' light, translucency and sort position come from.
void ModelCaptureBegin(const MeshPiece &look, const float *modelToWorld, const void *who, ModelCaptureKind kind);
void ModelCaptureEnd();

// True when a backend is carrying the frame and a surface should be captured rather than rasterised.
bool ModelCaptureActive();

// [rc4l] One surface: an index range into the model's geometry, the two frames to lerp between (base1/base2, vertex offsets including the frame stride) and the skin's material.
void CaptureModelSurface(const FModelGeometry *geometry, unsigned int base1, unsigned int base2,
	float inter, unsigned int firstIndex, unsigned int indexCount,
	const void *material, int translation);
// [Doruk-Aksoy] A surface whose corners are already resolved (ComputeModelSurfaceCorners), handed on as CaptureModelSurface hands its own, from the main thread.
void EmitModelSurface(const MeshVertex *tris, unsigned int indexCount, const void *material, int translation);
// [Doruk-Aksoy] A surface the GPU blends and places from its resident geometry (GpuModelWanted), handed on from the main thread with no corners.
void EmitGpuModelSurface(const FModelGeometry *geometry, unsigned base1, unsigned base2, float inter, unsigned firstIndex, unsigned indexCount,
	const void *material, int translation);
// [Doruk-Aksoy] Whether a surface of `geometry` captured as `kind` from a model whose look is a flat surface or not goes to the GPU (ComputeGpuModelWanted), from any thread.
bool GpuModelWanted(const FModelGeometry *geometry, ModelCaptureKind kind, bool flatSurface);

// [Doruk-Aksoy] fua_mesh_modellights: whether models may be lit per pixel (ComputeModelPerPixelLight's enabled).
bool ModelLightsPerPixel();
// [Doruk-Aksoy] The span a GPU model surface's piece carries in place of corners.
void GpuModelSurfacePiece(const FModelGeometry *geometry, unsigned base1, unsigned base2, float inter, unsigned firstIndex, MeshPiece &mp);
// [Doruk-Aksoy] What one storage buffer of a backend's device binds, set by a backend that draws model surfaces from resident geometry (a Vulkan device), 0 until then.
void SetGpuModelStorage(unsigned long long maxStorageBytes);
unsigned long long GpuModelStorage();
// [Doruk-Aksoy] A surface whose corners were refused, counted for fua_models as CaptureModelSurface counts its own.
void ModelSurfaceSkipped();

// [Doruk-Aksoy] What a model surface's piece takes from the capture, read once on the main thread so lanes may build pieces: whether the capture takes models at all, and the walk's mirror view and stack slot.
struct ModelPlacing { bool active; int mirrorView, stackSlot; };
ModelPlacing ModelPlacingNow();

// [Doruk-Aksoy] A surface's piece as EmitModelSurface appends it, from any thread; its range is the caller's.
void ModelSurfacePiece(const MeshPiece &look, const ModelPlacing &at, const void *material, int translation, int matrixIndex, MeshPiece &out);

// [Doruk-Aksoy] A model whose surfaces its caller places (DynPlace), counted for fua_models as ModelCaptureBegin and EmitModelSurface count one, from its look, its last surface's material and its surfaces' corners; the index DynAddMatrix gave its matrix, -1 when nothing of it is drawn.
int ModelPlaced(const float *matrix, const MeshPiece &look, const void *lastMaterial, const MeshVertex *verts, unsigned int nverts, unsigned int surfaces, unsigned int triangles, unsigned int skipped);

// Per-frame counters, for fua_models.
void ModelStatsReset();
void ModelStatsGet(int &models, int &surfaces, int &triangles, int &skipped);

// The world-space box the captured triangles occupy, and the last actor they came from. A count
// proves the capture ran; this says whether what it produced is anywhere near the camera.
void ModelBoundsGet(float *mn, float *mx, float *lastSort);
void ModelPieceGet(float &alpha, int &blend, int &light, float *rgb, const void *&material);


// [rc4l] Who hears each model piece captured, GL's (fromGL) or the one derived for the same actor, which features/sprites' fua_sprite_check does; NULL for no one.
typedef void (*ModelPieceListener)(const void *who, bool fromGL, const MeshPiece &piece, const MeshVertex *verts, int count);
void SetModelPieceListener(ModelPieceListener listener);

}} // namespace zx::levelmesh

#endif
