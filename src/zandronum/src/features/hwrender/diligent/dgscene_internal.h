// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What the Vulkan backend's own files share and nothing outside them includes: their headers, the pass record, the scene's records, and each file's calls.

#ifndef ZX_DGSCENE_INTERNAL_H
#define ZX_DGSCENE_INTERNAL_H

#include "features/hwrender/computation/tracedsprite_compute.h"   // [rc4l] TracedSprite
#include "features/hwrender/computation/texflags_compute.h"   // [rc4l] ComputePieceTexFlags, the bits the scene shaders test
#include "features/hwrender/computation/spriteatlas_compute.h"   // [Doruk-Aksoy] kAtlasMissKinds, the atlas misses counted by reason
#include "features/hwshaders/computation/hwshader_compute.h"   // [Doruk-Aksoy] ProgramKind
#include "c_dispatch.h"
#include "c_console.h"


#include "EngineFactory.h"
#include "RenderDevice.h"
#include "DeviceContext.h"
#include "SwapChain.h"
#include "Buffer.h"
#include "Texture.h"
#include "TextureView.h"
#include "Sampler.h"
#include "MapHelper.hpp"
// [rc4l] No #include "Query.h" here, deliberately: dxsdk/Include has a Query.h of its own that wins
// the search and drags in the reshaped windows headers (DWORD gets redefined). DeviceContext.h
// already pulls in Diligent's, since it declares BeginQuery/EndQuery over IQuery.
#include "RefCntAutoPtr.hpp"
#include "BottomLevelAS.h"
#include "TopLevelAS.h"

#include "features/levelmesh/staticmesh.h"
#include "features/hwrender/diligent/dgplatform.h"   // [rc4l] the backend window on this platform
#include "features/hwrender/diligent/dgdevice.h"   // [Doruk-Aksoy] SetViewport, SetScissor, DeviceTraits
#include "features/hwrender/computation/stereo_compute.h"   // [rc4l] StereoMode
#include "features/hwrender/computation/backendview_compute.h"   // [rc4l] BackendCamera
#include "features/surfaces/surfacebuild.h"
#include "features/levelmesh/wallcache.h"   // LevelGeneration, for the per-level auto setup
#include "d_main.h"                          // gamestate
#include "features/levelmesh/flatmesh.h"
#include "features/horizon/horizon.h"   // [rc4l] the horizon lines' sky halves
#include "features/hwrender/computation/skyportal_compute.h"   // [rc4l] what the portal pass may draw
#include "features/levelmesh/computation/packedcolor_compute.h"
#include "features/levelmesh/computation/flatmesh_compute.h"   // [rc4l] kSkyCapture*, the sky list a pass draws
#include "features/hwrender/computation/warp_compute.h"   // [rc4l] the warp texture ripple
#include "features/hwrender/computation/sceneconstants_compute.h"   // [rc4l] the constant block, packed in one place
#include "features/hwrender/computation/scenebinding_compute.h"
#include "features/hwrender/computation/worldpipelines_compute.h"   // [rc4l] the world pipelines, described once
#include "features/hwrender/computation/materialslots_compute.h"    // [rc4l] the material array's size and the shader defines that carry it
#include "features/hwrender/computation/planemirror_compute.h"   // [rc4l] reflective floors and ceilings   // [rc4l] a batch's pipeline, and when a resize rebuilds the targets
#include "features/hwrender/computation/growbuffer_compute.h"   // [rc4l] the per-frame vertex streams
#include "features/hwrender/computation/wallorder_compute.h"   // [Doruk-Aksoy] WallLine
#include "features/hwrender/computation/texfilter_compute.h"   // [rc4l] the engine's filter modes
#include "features/hwrender/computation/slotremap_compute.h"   // [rc4l] ANIMDEFS frames in the material array
#include "features/hwrender/computation/lighttouch_compute.h"   // [rc4l] GL's light links
#include "features/hwrender/computation/backendview_compute.h"   // [rc4l] the camera, as GL builds it
#include "features/hwrender/computation/sceneview_compute.h"   // [rc4l] GL's vertical field of view
#include "features/hwrender/diligent/dgshared.h"          // [rc4l] FUA_CONSTANTS_GLSL, the constant block every pass declares
#include "features/levelmesh/projdecals.h"   // [rc4l] the marks the decal pass draws
#include "features/hwrender/computation/surfaceorder_compute.h"   // the draw order, tested off-engine
#include "features/hwrender/computation/piecereach_compute.h"   // [Doruk-Aksoy] PieceReach
#include "features/hwrender/computation/batch_compute.h"   // [rc4l] ComputeStaysInBatch, for patching animated surfaces
#include "features/hwrender/computation/passname_compute.h"   // [rc4l] ComputeWorldPassName, for the per-pass timings
#include "features/hwrender/computation/mirrorsheen_compute.h"   // [rc4l] GL's sheen over a line mirror
#include "features/hwrender/computation/desaturate_compute.h"   // [rc4l] a sector's desaturation, as main.fp applies it
#include "features/levelmesh/computation/wallbatch_compute.h"   // [rc4l] ComputeFanTriangleVertex, a mirror quad split as GL fans it
#include "features/hwrender/backendonly.h"
#include "features/viewsetup/viewsetup.h"
#include "features/visibility/skyfog.h"
#include "features/horizon/computation/horizon_compute.h"   // [rc4l] ComputeQuadMayBeVisible for mirrors out of sight, ComputeEyeFromViewProjection for the horizon sky
#include "features/hwrender/diligent/dglight_glsl.h"   // [rc4l] the sector light, shared with the horizon pass
#include "features/view-fog/viewfog_frame.h"   // [Doruk-Aksoy] FrameFog
#include "v_video.h"
#include "features/rendersettings/rendersettings.h"   // [rc4l] the render settings it reads
#include "features/hwrender/computation/lightcluster_compute.h"
#include "features/dynlights/dynlight.h"   // [rc4l] ADynamicLight, FLightNode
#include "p_local.h"
#include "doomstat.h"
#include "templates.h"
#include "stats.h"   // [rc4l] cycle_t, the backend's clocks
#include "features/materials/materials.h"   // [rc4l] texture identity, frames, brightmaps and pixels
#include "r_sky.h"
#include "g_shared/a_sharedglobal.h"        // ASkyViewpoint: the sky that is a place, not a picture
#include "features/fixed64/computation/angle_interp_compute.h"   // InterpolateAngleBAM
#include "textures/textures.h"
#include "g_level.h"
#include "ShaderResourceVariable.h"
#include "r_utility.h"
#include "r_state.h"
#include "doomtype.h"
#include "i_system.h"
#include <math.h>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <vector>
#include <stdio.h>
#include "m_png.h"
#ifdef ZX_ENABLE_REPLAY
#include "features/replay/zx_replay.h"   // [rc4l] the Vulkan instant-replay stream
#endif


EXTERN_CVAR(Int, r_fogmode)
EXTERN_CVAR(Int, r_texture_filter)
EXTERN_CVAR(Float, skyoffset)
EXTERN_CVAR(Float, r_lights_size)
EXTERN_CVAR(Float, r_lights_intensity)
EXTERN_CVAR(Bool, r_lights_additive)
EXTERN_CVAR(Bool, r_mirrors)
EXTERN_CVAR(Bool, fua_dg_skyportal)
EXTERN_CVAR(Int, fua_dg_skyportal_scale)
EXTERN_CVAR(Int, fua_dg_skyportal_views)
EXTERN_CVAR(Float, fua_dg_skyportal_reach)

EXTERN_CVAR(Bool, fua_dg_bindless)
EXTERN_CVAR(Int, fua_dg_cull)
EXTERN_CVAR(Int, fua_dg_lightmode)
EXTERN_CVAR(Bool, fua_dg_loopcommits)
EXTERN_CVAR(Bool, fua_dg_mirrors_on)
EXTERN_CVAR(Bool, fua_dg_planemirrors)
EXTERN_CVAR(Bool, fua_dg_rtmirrors)
EXTERN_CVAR(Bool, fua_dg_stackportals)

// [rc4l] The camera pitch, which lives outside any header the backend already pulls in.
extern int viewpitch;

#include "features/hwrender/computation/spritepack_compute.h"   // [rc4l] ScenePieceData, ComputeSpritePack

namespace zx { namespace hwrender {

// [rc4l] Where a pass draws: its colour and depth, the normals its G-buffer writes and the depth and normals the decal pass reads back (none for a pass without them), and its size.
struct PassTargets
{
	Diligent::ITextureView *color = nullptr, *depth = nullptr, *normal = nullptr, *depthRead = nullptr, *normalRead = nullptr;
	int w = 0, h = 0;
	MirrorPictureRect shown = { 0, 0, 0, 0 };   // [Doruk-Aksoy] the texels of it that are ever read, the only ones drawn, or none for all of them
};

// [rc4l] What the pass being drawn is, and the state that follows from which: one record every pass sets and every draw reads, in place of eight globals.
struct PassContext
{
	PassTargets targets;             // [rc4l] set by BeginPassTargets before each DrawWorld
	bool  mainView = false;          // [rc4l] the player's own view, the only one that dumps its order or paints plane reflections
	bool  inSkyPortal = false;       // [rc4l] the skybox portal rendering its own view, whose sky is part of the skybox image and is drawn
	bool  inCameraPass = false;      // [rc4l] a camera texture, whose sky quads are its own walk's
	int   lineMirror = -1;           // [rc4l] the line mirror whose reflection is being drawn, the one pass that shows its viewer, or -1
	int   mirrorView = -1;           // [rc4l] the mirror view (MirrorViewOf) whose walk's sprites, models and decals this pass draws, or -1
	int   stackSlot = -1;            // [rc4l] the stacked view being rendered, or -1
	int   stackView = zx::levelmesh::kNoMirrorView;   // [Doruk-Aksoy] the view (StackViewKey) whose stacked views this pass paints or is one of, or kNoMirrorView
	bool  stackInSkybox = false;     // [Doruk-Aksoy] and this pass is one of those, that view a skybox's
	int   skyView = -1;              // [Doruk-Aksoy] the skybox record whose walk's sprites, models and decals this pass draws, or -1
	float skyCamX = 0.f, skyCamY = 0.f, skyCamZ = 0.f;   // [rc4l] where the skybox camera stood, for the reach test in the world draw
	bool  hasViewEye = false;        // [Doruk-Aksoy] a mirror or camera pass drawn from viewEye rather than the player's eye
	float viewEye[3] = { 0.f, 0.f, 0.f };   // [Doruk-Aksoy] that eye in map units, which its fog and light are measured from
	float clipPlane[4] = { 0.f, 0.f, 0.f, 0.f };   // [rc4l] a mirror's clip plane in mesh space (nx, ny, nz, d), all zero for none
	float clipLevel[2] = { 0.f, 0.f };   // [Doruk-Aksoy] and the reflective floor's or ceiling's a pass inside a mirror has besides, its side and offset (ComputePlaneMirrorClip's [1] and [3]), both zero for none
	bool  gbufBound = false;         // [rc4l] drawing into the G-buffer, which a pipeline with one colour target cannot do
	double fogCentre[3] = { 0, 0, 0 };   // [Doruk-Aksoy] the view fog's centre in map units when it is not each pass's eye, moved as the pass moves its eye
};
extern PassContext g_pass;

// [Doruk-Aksoy] This frame's view fog (features/view-fog), found before its passes.
extern zx::viewfog::FrameFog g_viewFog;

// [Doruk-Aksoy] Puts the view fog's centre back when it goes, for a pass that moves the centre as it moves its eye.
struct FogCentreKeep
{
	double was[3];
	FogCentreKeep() { for (int i = 0; i < 3; i++) was[i] = g_pass.fogCentre[i]; }
	~FogCentreKeep() { for (int i = 0; i < 3; i++) g_pass.fogCentre[i] = was[i]; }
};

// [Doruk-Aksoy] Runs `body` with the pass's fog and light measured from (x, y, z) in map units, the outer pass's eye put back after.
template <class F> inline void WithViewEye(float x, float y, float z, F body)
{
	const bool had = g_pass.hasViewEye;
	const float was[3] = { g_pass.viewEye[0], g_pass.viewEye[1], g_pass.viewEye[2] };
	g_pass.hasViewEye = true;
	g_pass.viewEye[0] = x; g_pass.viewEye[1] = y; g_pass.viewEye[2] = z;
	body();
	g_pass.hasViewEye = had;
	for (int i = 0; i < 3; i++) g_pass.viewEye[i] = was[i];
}

struct SceneVertex
{
	float x, y, z;
	float u, v;
	// [rc4l] The piece this vertex belongs to. Everything else moved into ScenePieceData.
	//
	// Nineteen floats a vertex was the price of having no per-draw state: colour, light, fog, the
	// surface normal and the material slot are all constant across a piece, and they were duplicated
	// onto every one of its vertices because a uniform would have meant a draw per piece. An INDEX
	// costs one float and buys the same thing -- the same trick bindless plays with textures, and for
	// the same reason. On Sunder MAP16 that is 796,566 vertices at 76 bytes coming down to 24.
	float pieceIndex;
};

// [rc4l] ScenePieceData, what a piece knows about itself, is in features/hwrender/computation/spritepack_compute.h beside the packed sprite made from it.

// [rc4l] One draw per material. Pieces arrive in bake order, so they are sorted by material first;
// with a few hundred materials on a map that is a few hundred draws, which is what the GL path does
// too once batched.
struct SceneBatch
{
	const void  *material;
	unsigned int first, count;
	bool         masked;
	// [rc4l] This batch's OWN resource binding -- see g_batchSRBs.
	Diligent::IShaderResourceBinding *srb;
	// [rc4l] Base texture and the frame we last resolved it to, so animated surfaces keep moving
	// without re-uploading geometry. NULL means "not animatable", which is most of a level.
	const void  *baseTex;
	const void  *resolved;
	// [rc4l] 0 opaque/alpha-tested, 1 translucent, 2 additive -- the same numbering the dynamic path
	// uses. A translucent batch is never merged with its neighbour and is drawn in its own pass.
	int          blend;
	// Centroid and surface normal, for sorting the translucent pass back to front each frame and for
	// dropping the face pointing away from the camera. Only meaningful when blend != 0; the opaque
	// pass is sorted by material and never consults these.
	float        sortX, sortY, sortZ;
	float        normX, normY, normZ;   // mesh space: (x, z-up, y)
	// [rc4l] The box this batch occupies, so a batch nobody can see costs nothing to skip.
	//
	// Every batch was drawn every frame, whatever the camera was looking at -- correct, and on a
	// level with thousands of batches it is thousands of resource bindings a frame for geometry
	// behind the player. The GPU never minded (0.18 ms for the whole world); the CPU did.
	float        minX, minY, minZ;
	float        maxX, maxY, maxZ;
	// [rc4l] A reflective plane's sector (-1 for none) and side.
	int          mirrorSector;
	bool         mirrorCeiling;
	int          walkId;   // [rc4l] a blended batch's one piece's PieceStackId, which the walk marks it reached by, or -1
	int          liftSlot = -1;   // [Doruk-Aksoy] a blended batch's one piece's lift table entry, which moves where it sorts, or -1
	int          userShader;   // [Doruk-Aksoy] the GLDEFS shader its pieces draw with (ScenePSO), or -1
	zx::hwrender::WallLine wall;   // [Doruk-Aksoy] a blended batch's one piece's line on the map when it stands upright, which the translucent pass orders the rest by
	unsigned int paintedIn = 0;   // [Doruk-Aksoy] the last pass that painted this reflective plane solid (PaintedAsMirror)
};

// [rc4l] One dynamic draw: a contiguous span of this frame's sprite stream sharing a material, a
// blend mode and a translation. File scope because the translucent ones are not drawn by the sprite
// pass at all -- they are merged into the world's translucent pass and sorted against it.
struct DynRun
{
	const void  *material;
	unsigned int first, count;
	int          blend;
	int          translation;
	bool         depthBias;    // decals: coplanar with their wall, so they need the biased pipeline
	bool         redAlpha;     // the texture is an alpha mask, not a colour image
	// [rc4l] A closed shell rather than a billboard, and the difference decides the pipeline.
	//
	// Sprites and decals are flat, so they cannot occlude themselves and the sorted depth-write-off
	// pass is exactly right for them. A model is a solid: its near panels have to hide its far ones,
	// and without depth writes whichever triangle the buffer happens to hold last wins. On a car
	// that draws the interior floor and seats straight through the bodywork.
	bool         solid;
	bool         flatPlane;    // [Doruk-Aksoy] a flat blended model surface the blend list orders as a plane (flatplane_compute)
	bool         hud;          // [rc4l] a HUD model's surface, whose blended pipelines write depth
	int          mirrorView;   // [rc4l] the mirror view whose walk alone drew it (MirrorCaptureView), or -1 for the frame's
	int          stackSlot;    // [rc4l] drawn only in this stacked view, whose walk took it, or -1 for every other pass
	int          skyView;      // [Doruk-Aksoy] drawn only in this skybox's picture (its record), whose walk took it, or -1 for every other pass
	int          onMirror;     // [rc4l] a decal on this line mirror's face, drawn over its surface by DrawMirrorFaceDecals, or -1
	float        cx, cy, cz;   // centroid, for the merged sort
	float        lo, hi;       // [rc4l] its height span, which sides of a translucent plane it is on
	float        minX, maxX, minZ, maxZ;   // [Doruk-Aksoy] its footprint on the map (SceneVertex x and z), which flat planes are ordered over
	float        lineX, lineY; // [Doruk-Aksoy] half the way from its left edge to its right when it stands upright (ComputeSpriteLine), which a translucent wall can cut, or 0
	int          sortWho;      // [Doruk-Aksoy] its piece's actor, whose record order breaks a tie at one distance, or -1
	int          ticPiece;     // [Doruk-Aksoy] the tic stream's piece it draws, or -1 for the frame's
	bool         hidden;       // [Doruk-Aksoy] left out this frame (its tic piece hidden, or fua_dg_gpuview)
	bool         eligible;     // [Doruk-Aksoy] an actor the tic stream may carry (MeshPiece::gpuEligible)
	int          atlasPage;    // [rc4l] the sprite atlas page it draws from, -1 for its own binding
	int          general;      // [rc4l] its first general vertex, or -1 for a packed sprite, which has none
	int          userShader;   // [Doruk-Aksoy] the GLDEFS shader it draws with (ScenePSO), or -1
};

// [rc4l] The array's size on this device (ComputeMaterialSlotCapacity), which CompileShader hands every shader as FUA_MAT_SLOTS; 0 means a binding per material.
unsigned MaterialSlotCapacity();

// [Doruk-Aksoy] Whether the scene stages bind each GLDEFS material's layers and row with it (FUA_LAYER_BINDINGS), where there is no material array (GL, Direct3D 11).
bool LayersBoundWithMaterial();

// [rc4l] The walk slot the pass being drawn draws alone (ComputePassWalkSlot), which the scene shader culls by, or -1 for one that draws everything.
int PassWalkSlot();

// [Doruk-Aksoy] A material and the key its translation is filed under (ComputeSlotTranslation), kBrightmapTranslation for its brightmap.
struct MatSlot { const void *material; int translation; };
// [Doruk-Aksoy] The texture a slot holds by its kind (ComputeSlotKind), for every pass that fills a material array.
Diligent::IDeviceObject *MaterialSlotSRV(const MatSlot &e);

// [rc4l] The scene as the backend holds it on the GPU: one owner for the buffers and batches every pass draws from.
struct SceneGeometry
{
	Diligent::RefCntAutoPtr<Diligent::IBuffer> vb;   // [rc4l] the material-sorted vertices
	int          verts = 0;
	TArray<SceneVertex> cpuVerts;                   // [rc4l] what the buffer is written from
	unsigned int vbCapacity = 0;                    // [rc4l] vertices the buffer holds, more than it draws, so a piece can be appended
	int          appendedVerts = 0;                 // [rc4l] how much of that slack has been spent since the last rebuild
	unsigned int builtLayoutGen = 0;                // [rc4l] the mesh layout generation the buffer was built for
	// [rc4l] The per-piece records the vertices index into, sized per level with slack like the vertex buffer.
	TArray<ScenePieceData> pieces;
	Diligent::RefCntAutoPtr<Diligent::IBuffer> pieceBuf;
	unsigned int pieceCapacity = 0;
	unsigned int dynPeak = 0;                       // [rc4l] the most dynamic pieces a frame has had, which the buffer keeps records for
	// [rc4l] The dynamic stream's words, its general vertices and packed sprites (kDynamicVS), which the dynamic pipelines bind statically, so it grows with the piece buffer.
	Diligent::RefCntAutoPtr<Diligent::IBuffer> dynDataBuf;
	unsigned int dynDataCapacity = 0;               // [rc4l] in 32-bit words
	unsigned int dynWordsPeak = 0;                  // [rc4l] the most words a frame's dynamic pieces could take
	// [Doruk-Aksoy] Model geometry resident for the dynamic vertex shader's model surfaces (dgmodelgeo.cpp), its capacity in 32-bit words.
	Diligent::RefCntAutoPtr<Diligent::IBuffer> modelGeoBuf;
	unsigned int modelGeoCapacity = 0;
	// [rc4l] The sector light table (fuaSectorLit), kSectorLightWords a sector, bound statically like the piece buffer, and what it holds.
	Diligent::RefCntAutoPtr<Diligent::IBuffer> sectorLightBuf;
	unsigned int sectorLightCapacity = 0;           // [rc4l] in sectors
	std::vector<unsigned> sectorLightWords;
	// [Doruk-Aksoy] The lift table (Lifts), which the level's vertex shader moves lifted flats' and walls' baked vertices by, its capacity in entries and whether it holds the table yet.
	Diligent::RefCntAutoPtr<Diligent::IBuffer> liftBuf;
	unsigned int liftCapacity = 0;
	bool liftsSent = false;
	TArray<SceneBatch> batches;
	TArray<int>  blendBatches;                      // [rc4l] the translucent batches, in build order
	// [rc4l] The stacked views' subsector bits (ComputeMarkStackVisible), ready once this frame's are uploaded.
	zx::hwrender::PieceReach reach;   // [Doruk-Aksoy] each record's vertices by the id a walk reaches it by, kept with the pieces
	zx::hwrender::PieceReach blendReach;   // [Doruk-Aksoy] blendBatches' places the same way
	Diligent::RefCntAutoPtr<Diligent::IBuffer> stackVisBuf;
	unsigned int stackVisCapacity = 0;
	bool         stackVisReady = false;
	// [rc4l] The player's sky holes (zx::levelmesh::SkyHoles), and how many this frame uploaded for the main pass to test.
	Diligent::RefCntAutoPtr<Diligent::IBuffer> skyHoleBuf;
	// [Doruk-Aksoy] The table and declaration generations the actor uniform rows after the sky holes were filled at (ComputeActorUniformRows).
	unsigned     actorUniformsTable = ~0u, actorUniformsDecls = ~0u;
	int          skyHoleCount = 0;
	TArray<DynRun> dynRuns;                         // [rc4l] this frame's sprite, model and decal draws
	unsigned     dynTicRuns = 0;                    // [Doruk-Aksoy] how many of dynRuns lead from the tic stream, which a camera pass leaves out
	bool         dynReady = false;
	unsigned int batchesGen = 0;                        // [rc4l] bumped when the batches are rebuilt or one is appended, for what is cached per batch
	TArray<zx::hwrender::TracedSprite> tracedSprites;   // [rc4l] this frame's sprites as a traced mirror's rays meet them
	std::vector<int> tracedSteps;                       // [rc4l] and how a ray goes from one mirror view to the next (ComputeMirrorSteps)
};
extern SceneGeometry g_scene;

// [rc4l] The world pipelines, one per blend mode and variant, and the two bindings the per-material path draws through.
struct ScenePipelines
{
	// [rc4l] One per WorldPipeline (ComputeWorldPipelineDesc): sprites never cull, since a billboard's winding is not promised, and decals carry GL's depth bias against the wall they lie flat on.
	Diligent::RefCntAutoPtr<Diligent::IPipelineState> world[kWorldPipelines];
};
extern ScenePipelines g_pso;

// [rc4l] What the frame being drawn shares across its passes.
struct FrameState
{
	// [rc4l] Bumped once a frame and once per camera texture, so the jobs every pass needs run once however many passes draw the world.
	unsigned int serial = 1;
	// [rc4l] A camera texture's own field of view and shape, zero for the screen's, which is every ordinary frame.
	float fovOverride = 0.f, aspectOverride = 0.f;
	int   drawRepeat = 1;   // [rc4l] how many times the bench draws the world a frame
};
extern FrameState g_frame;

// [rc4l] What the passes counted, for fua_dg_dynstats and fua_frametimes to report.
struct SceneStats
{
	// [rc4l] Why a patch gave up and rebuilt the scene: a translucent piece that moved or has no slot, one whose blend left its batch's, or one whose material did, and the last one's texture.
	int     bailBlend = 0, bailBlendedSlot = 0, bailMaterial = 0;
	FString bailLast;
	int     geomUpdates = 0, geomRebuilds = 0;      // [rc4l] scene rebuilds this frame and since load, because the world moved
	unsigned int lastDirtyLo = 0, lastDirtyHi = 0;
	int     geomPatches = 0, geomPatchVerts = 0;    // [rc4l] patches and the vertices they moved, which tell nudged from rewritten
	int     geomAppends = 0, appendNoSlot = 0, appendResized = 0, slotRevived = 0, appendRebatched = 0, slotRefilled = 0;   // [rc4l] pieces put on the end, and why
	int     geomRepaints = 0, repaintRuns = 0;
	int     fRepaints = 0, fRuns = 0, fPatchVerts = 0, fPatches = 0;   // [rc4l] what THIS frame did, so a p99 can be attributed
	int     batchesDrawn = 0, worldDraws = 0;       // [rc4l] batches drawn, and the draw CALLS that took
	// [rc4l] World passes in the last presented frame, their CPU time and kinds, and its phase times: geometry, lights, clusters, constants, animation, draw.
	int     lastFramePasses = 0;
	double  lastFrameWorldMs = 0.0;
	double  lastFrameScreens = 0.0;   // [Doruk-Aksoy] the shares of a screen those passes drew, together
	FString lastFramePassList;
	double  lastFramePhase[6] = {};
	int     dynDraws = 0, dynTris = 0;              // [rc4l] the sorted list's entries, not what was submitted
	int     blendSubmits = 0;                       // [rc4l] what was actually submitted
	int     dynByBlend[4] = {};                     // [rc4l] per blend mode: opaque, translucent, additive, fuzz
	double  dynBuildMs = 0.0;                       // [rc4l] the dynamic stream's cost, which no other clock covers
	int     animSwaps = 0;                          // [rc4l] animation frame swaps since load
	int     dynBindless = 0, dynPerMaterial = 0, dynMirrorRuns = 0, dynAtlas = 0;
	int     solidDynDraws = 0, solidDynCommits = 0;   // [Doruk-Aksoy] the solid dynamic pass's draws, and the bindings it committed
	int     blendBreaks[3] = {};   // [Doruk-Aksoy] sorted runs ended by a change of vertex stream, of pipeline, and of binding
	int     atlasMisses[kAtlasMissKinds] = {};   // [Doruk-Aksoy] atlas misses since the frame's reset by ComputeAtlasMissReason, kAtlasTakes counting images the atlas refused
	int     dynSlotRefused = 0, dynSlotNoMaterial = 0, dynSlotSeen = 0, dynSlotMax = 0;
	int     dynSlotUnfilled = 0, dynSlotUnfilledTotal = 0;   // [rc4l] dynamic slots past the array's fill this frame and since load
	// [rc4l] Per pipeline: '-' untouched, 'x' the array is not there, 'f' filled, 'b' filled and bound.
	// [Doruk-Aksoy] ...'s' sharing an earlier compatible pipeline's binding, and 'r' a retired binding filled again.
	char    fillState[kWorldPipelines + 1] = {};
	FString fillNames[8];
	const void *fillViews[8] = {};
	int     fillCount = 0, remapUploads = 0, matSlotsWhite = 0;
};
extern SceneStats g_stats;

Diligent::IRenderDevice  *GetDevice();
Diligent::ITextureView   *GetMaterialSRV(const void *materialPtr, int translation);
Diligent::ITextureView   *GetBrightmapSRV(const void *materialPtr);
int MaterialCount();
// [rc4l] Whether materials are made with a mip chain now, which the frame makes them again for when it changes.
bool MaterialsWithMips();
// [Doruk-Aksoy] Lets sprites take cropped materials while fua_dg_sprite_crop is on and materials have no mips.
void UpdateSpriteCropping();
bool MaterialIsMasked(const void *materialPtr);
Diligent::IDeviceContext *GetContext();
// [rc4l] A texture read back top-down as RGB the caller deletes, its channel order taken from its format; NULL with a reason in `report`.
unsigned char *ReadTextureRGB(Diligent::ITexture *tex, int &w, int &h, int &format, bool &bgra, FString &report);
// [rc4l] The same without waiting, for a device that cannot: tex copied now, and done called with its RGB on a later frame's PollLaterReadbacks; false when the copy could not be made.
bool ReadTextureLater(Diligent::ITexture *tex, std::function<void(const unsigned char *rgb, int w, int h)> done);
// [rc4l] Once a frame: hand each later read-back the GPU has finished to its caller.
void PollLaterReadbacks();
// [rc4l] Before a frame is drawn: a swapchain whose surface does not resize it (a browser's canvas) takes the surface's size.
void FollowBackendSurface();
// [rc4l] The screen wipe (dgwipe.cpp): the new screen taken from the frame just drawn, whether one is under way, and its mix drawn into the bound frame target.
void WipeTakeEnd();
bool WipeActive();
void WipeDraw(Diligent::IDeviceContext *ctx);
Diligent::ISwapChain     *GetSwapChain();
bool DiligentShowWindow(FString &report);
void *GetBackendWindow();
void Fua_SetBackendWindowSize(int w, int h);

// [rc4l] The texture cache (dgtexture.cpp).
void ReleaseMaterials();
// [Doruk-Aksoy] A destroyed material's textures, left white in place.
void ForgetMaterialTextures(const void *material);

// [rc4l] The world pass and frame composition (dgscene.cpp).
// [Doruk-Aksoy] In `format`, or the swapchain's when TEX_FORMAT_UNKNOWN.
bool CreateColorTarget(int w, int h, const char *name, Diligent::RefCntAutoPtr<Diligent::ITexture> &color,
	Diligent::TEXTURE_FORMAT format = Diligent::TEX_FORMAT_UNKNOWN);
bool CreateDepthTarget(int w, int h, const char *name, Diligent::RefCntAutoPtr<Diligent::ITexture> &depth);
zx::hwrender::BackendCamera CurrentCamera();
void DrawSceneOnce(bool present = true, bool pump = true);
// [rc4l] Whether the uploaded scene can be drawn: its geometry and pipelines are up.
bool SceneDrawable();
// [rc4l] Record, roll the frame's pass stats, present, and keep the window in step; the world's frames and the 2D-only ones alike.
void PresentFrame(Diligent::IDeviceContext *ctx, Diligent::ISwapChain *swap, bool pump);
// [rc4l] A frame drawn without presenting, submitted, finished and paced as Present does all three, so the dynamic memory its passes used comes back.
void EndUnpresentedFrame(Diligent::IDeviceContext *ctx);
void PhaseReport(FString &out);

// [rc4l] Pipelines and material bindings (dgpipelines.cpp).
int AnimationOf(const void *material);
Diligent::IPipelineState *BatchPSO(int blend);
Diligent::IShaderResourceBinding *BatchSRB(SceneBatch &b);
bool BindlessActive();
// [Doruk-Aksoy] Whether the material array is to carry the world once it is filled, so a batch needs no binding of its own until something draws it without the array.
bool BindlessWanted();
// [Doruk-Aksoy] A table overflow seen since the last frame began turns bindless off from this frame, before its pipelines are made.
void LatchMaterialSlotOverflow();
void CommitInLoop(Diligent::IDeviceContext *ctx, zx::hwrender::LoopCommits &loop, Diligent::IShaderResourceBinding *srb);
// [Doruk-Aksoy] Binds run unless it is bound already, counting the switch, and says whether it bound one, after which a binding must be committed again.
bool SwitchPipeline(Diligent::IDeviceContext *ctx, Diligent::IPipelineState *&bound, Diligent::IPipelineState *run);
void DirtyMaterialSlots();
// [Doruk-Aksoy] Every slot written again at the next fill, for when the textures behind the slots changed rather than the table.
void ForceMaterialRefill();
// [Doruk-Aksoy] The slots holding a material written again at the next fill, once a new texture stands behind it.
void NoteMaterialChanged(const void *material);
bool EnsureScenePipeline(FString &err);
void FlushTextureCache();
// [rc4l] Drop one material's per-material bindings and the batches' copies, so its next draw binds what it shows now.
void ForgetMaterialSRBs(const void *material);
void MaterialSRBCounts(int &cached, int &batch);
// [Doruk-Aksoy] How many layer-row buffers the materials' bindings share between them (OpenGL's, LayerRowBuffer).
int LayerRowCount();
int MaterialSlotCount();
// [Doruk-Aksoy] `inMesh` for a baked piece's key, whose slot is pinned with its ANIMDEFS frames, since the bake froze the number into its record.
int MaterialSlotFor(const void *material, int translation, bool inMesh);
// [Doruk-Aksoy] Slot `slot`'s layer row, for a material with a GLDEFS shader: its layers given slots like its own (`inMesh` alike) and the row uploaded at the next RefreshBindless when it changed.
void FillLayerRow(int slot, const void *material, bool inMesh);
// [Doruk-Aksoy] fua_Material actorMaterial's row (ComputeActorLayerRow): its Texture lines given slots as a dynamic piece's layers are, read by its vertex stage (FUA_ACTOR_LAYER_ROW).
void FillActorLayerRow(int actorMaterial);
// [Doruk-Aksoy] The fua_Material whose Texture lines a dynamic piece samples, or -1 (features/hwshaders ActorLayerMaterial).
int PieceActorLayers(const zx::levelmesh::MeshPiece &p);
// [Doruk-Aksoy] A key's slot, marked as used by the reservation running, or -1 when the table lacks it, found before any slot is given to a missing key.
int FindReservedSlot(const void *material, int translation);
// [Doruk-Aksoy] Whether slot `slot` still holds the key, marked as used by the reservation running when it does.
bool KeepReservedSlot(int slot, const void *material, int translation);
// [Doruk-Aksoy] Counts the slot table's resets, so slots kept for a sprite list are read only against the table they came from.
unsigned int MaterialSlotTableId();
// [Doruk-Aksoy] Starts a dynamic reservation, whose slots and the last one's never give way to a new key.
void BeginSlotReservation();
// [Doruk-Aksoy] From a frame's fill to its end no slot may give way, since the frame draws with that fill; preparing the next frame opens the table again.
void OpenMaterialSlots();
void SealMaterialSlots();
// [Doruk-Aksoy] Lets every baked slot go before a bake pins again those it still uses, so a texture the level no longer shows may give way.
void UnpinMaterialSlots();
void RefreshBindless();
void ReleaseBatchSRBs();
void ReleaseMaterialSRBs();
// [Doruk-Aksoy] What a level owns of the views (bindings, mirror and portal targets, decal bindings, sky pictures), the pipelines kept.
void ReleaseLevelViews();
// [Doruk-Aksoy] Every binding holding the level's buffers, released so the next ones hold the current buffers.
void ReleaseLevelBindings();
// [Doruk-Aksoy] Called once a level buffer was made anew: the bindings holding the old one go, or on OpenGL the materials' take the new one in place.
void LevelBuffersReplaced();
// [Doruk-Aksoy] The current level buffers on a binding, on whichever of its stages declares them; ALLOW_OVERWRITE in flags replaces those it holds.
void BindLevelBuffers(Diligent::IShaderResourceBinding *srb, Diligent::SET_SHADER_RESOURCE_FLAGS flags = Diligent::SET_SHADER_RESOURCE_FLAG_NONE);
// [Doruk-Aksoy] Under fua_dg_check_level_bindings, counts a binding about to be committed holding another level buffer than the current one.
void CheckLevelBindings(Diligent::IShaderResourceBinding *srb);
void ReleaseWorldSRBs();
void ResetMaterialSlots();
void SlotReport(int n, FString &out);
// [Doruk-Aksoy] Stamps the key a dynamic piece asked for, which slot holds, for the working set.
void NoteDynamicSlotUse(int slot, const void *material, int translation);
// [Doruk-Aksoy] The last frame's working set and each window's counted, their peaks kept and the gpu/slots/ counters sent.
void MeasureSlotWorkingSet();
Diligent::IShaderResourceBinding *WorldSRB(Diligent::IPipelineState *pso);
// [Doruk-Aksoy] World pipeline `pipeline` running GLDEFS shader userShader's own program, made the first time it is asked for, waited for while it is made, and committed with the plain one's bindings; the plain one for -1, for a shader that does not compile, or where none runs (ComputeWorldPipelineTakesUserShader).
Diligent::IPipelineState *ScenePSO(int pipeline, int userShader);
// [Doruk-Aksoy] The programs the level's own batches draw with made at upload rather than on the frame that first shows one, and every GLDEFS shader's sprite and model ones (ComputeDynamicUserPrewarm) made then too, or queued where starting one is free (QueuePipelines).
void PrewarmUserPipelines();
// [Doruk-Aksoy] Starts a few more of the sprite and model ones PrewarmUserPipelines queued, landing those done, once a frame.
void StepUserPrewarm();
// [Doruk-Aksoy] Up to `most` Vulkan shaders compiled since the last call have their SPIR-V kept on disk for the next launch.
void KeepSettledSpirv(int most);
const TArray<MatSlot> &MaterialSlots();
// [Doruk-Aksoy] How many of a piece's slots changed after the current fill, and so sample what they held before.
int MaterialSlotsUnfilled(int matSlot, int brightSlot);
// [Doruk-Aksoy] The slot table's generation, which a pass filling an array of its own compares with the one it filled at.
uint32_t MaterialSlotGeneration();
// [Doruk-Aksoy] The slots such a pass writes: every one when `fresh`, else those changed since `filledGen`.
void MaterialSlotsToWrite(uint32_t filledGen, bool fresh, std::vector<unsigned> &out);
// [Doruk-Aksoy] The table in one line for fua_dg_dynstats: its slots, those pinned and recycled, and whether bindless is on.
void MaterialSlotStats(FString &out);
void MarkMaterialSlotsCurrent();

// [rc4l] The sprite atlas (dgatlas.cpp): sprites on the per-material path drawn from shared pages, an entry's rectangle in texels on its page.
struct AtlasEntry { int page, x, y, w, h; };
bool AtlasActive();
int AtlasPageSize();
// [rc4l] Where a material's image sits on a page, placing it the first time, NULL when it may not or does not fit; sprite says the piece is a flat sprite.
const AtlasEntry *AtlasFor(const void *material, int translation, bool sprite);
Diligent::IShaderResourceBinding *AtlasSRB(Diligent::IPipelineState *pso, int page);
// [Doruk-Aksoy] The key the slot table and the bindings file a translation under (ComputeSlotTranslation), which redefined colours change.
int TranslationSlotKey(int translation);
// [Doruk-Aksoy] Counts the atlas's resets, so sprites packed with its page coordinates (the tic stream) know to pack again.
unsigned AtlasGeneration();
// [rc4l] How many images the pages hold, and how many pages.
int AtlasEntries(int &pages);
void ReleaseAtlasSRBs();
// [Doruk-Aksoy] The memo's answers for a destroyed material, whose address a new one may take.
void ForgetAtlasLookups(const void *material);

// [rc4l] The per-frame stream (dgdynamic.cpp).
void BuildDynamic(Diligent::IDeviceContext *ctx);
void DrawBlended(Diligent::IDeviceContext *ctx);
void DrawSolidDyn(Diligent::IDeviceContext *ctx);
// [rc4l] The decals on line mirror `line`'s face, over the surface just drawn, in the order its side holds them.
void DrawMirrorFaceDecals(Diligent::IDeviceContext *ctx, int line);
// [rc4l] Stereo 3D (dgstereo.cpp): vr_mode's eyes, the one being drawn (0 the middle), how it moves the camera and leans BuildMVP's frustum, and an anaglyph's eyes kept and blended.
zx::hwrender::StereoMode CurrentStereoMode();
// [Doruk-Aksoy] The level's reflective floors and ceilings among its batches, in whose pictures the player's actors are drawn from below or above the eye.
const std::vector<unsigned> &ReflectiveBatches();
void SetStereoEye(float shift);
void ShiftCameraForEye(zx::hwrender::BackendCamera &c, float &ndcShift);
void KeepEyePicture(Diligent::IDeviceContext *ctx, int eye);
void BlendEyes(Diligent::IDeviceContext *ctx, const zx::hwrender::StereoMode &mode);
// [rc4l] The hitbox view's boxes over the player's view (dglines.cpp), before the 2D.
void DrawHitboxes(Diligent::IDeviceContext *ctx);

// [rc4l] The scene buffer (dgupload.cpp).
void FillPieceData(const zx::levelmesh::MeshPiece &p, int translation, ScenePieceData &pd, bool inMesh);
// [rc4l] A piece's material and brightmap slots and whether its texture animates, which may give a material a slot, so they are found on one thread before records are filled on many.
// [Doruk-Aksoy] actorShader is what a piece of an actor with a fua_Material draws with (PieceActorShader), found on the main thread for the lanes, -1 for no shader, kActorShaderUnpicked where none was found.
const int kActorShaderUnpicked = -3;
struct PieceSlotSet { float mat, bright; bool animates; int actorShader = kActorShaderUnpicked; };
// [Doruk-Aksoy] The shader a piece of an actor with a fua_Material draws with: an over-texture material's pair with the piece's texture shader (CompoundShader), made on the main thread only, else the material's, or the actor's last look while that pair is built (HeldUserShader); -1 for an actor with none, or a kept look drawing no shader.
int PieceActorShader(const zx::levelmesh::MeshPiece &p);
PieceSlotSet PieceSlots(const zx::levelmesh::MeshPiece &p, int translation, bool inMesh);
// [Doruk-Aksoy] Dynamic piece `index`'s slots as ReserveDynamicSlots found them for this sprite list, or found now when it found none.
PieceSlotSet DynamicPieceSlots(int index, const zx::levelmesh::MeshPiece &p);
// [Doruk-Aksoy] How many times the tic stream's slots have been found, unchanged while its pieces keep the slots they had; 0 when none were reserved for this sprite list.
unsigned int TicSlotFinds();
// [rc4l] FillPieceData with the slots already found, which only reads, so lanes can run it.
void FillPieceDataWith(const zx::levelmesh::MeshPiece &p, const PieceSlotSet &slots, ScenePieceData &pd, bool inMesh);
void ForgetBatchSRBs();
void RefreshMovedGeometry(Diligent::IDeviceContext *ctx);
void ReserveDynamicSlots();
// [rc4l] Room in the piece buffer for this frame's dynamic pieces, made before anything is recorded.
void EnsureDynamicRecords();
// [Doruk-Aksoy] The model geometry (dgmodelgeo.cpp): this frame's new geometries placed and sent, true when the buffer must be made again with the pipelines; made at the size held; and a GPU surface's world box, false when it is not drawn.
bool EnsureModelGeometry(Diligent::IDeviceContext *ctx);
bool MakeModelGeoBuffer(FString &err);
bool ModelSurfaceWorldBox(const zx::levelmesh::MeshPiece &p, const float *matrix, float out[6]);
// [Doruk-Aksoy] Whether a resident model surface's texture coordinates stay inside 0..1 in both its keyframes, so its skin can sit in the sprite atlas.
bool ModelSurfaceUVInside(const zx::levelmesh::MeshPiece &p);
bool SceneUpload(FString &report);

// [rc4l] Mirrors (dgviews.cpp), and reflective planes and stacked views (dgviewtargets.cpp).
void CollectMirrors();
void DrawPlaneMirrorSurfaces(Diligent::IDeviceContext *ctx);
// [Doruk-Aksoy] Whether the pass being drawn has painted this batch solid already, which its translucent pass leaves out then.
bool PaintedAsMirror(const SceneBatch &b);
void DrawStackSurfaces(Diligent::IDeviceContext *ctx);
bool EnsureAccelerationStructure();
bool EnsureMirrorResources();
bool RayTracingAvailable();
void ReleaseAccelerationStructures();
void ReleaseLineMirrorPipeline();
void ReleaseMirrorBinding();
void ReleaseTracedMirrorPipeline();
void ReleasePlaneMirrors();
void ReleasePlaneMirrorTargets();
void ReleaseStackPortals();
void ReleaseStackPortalTargets();
// [rc4l] Every line mirror the player sees, and the mirrors in their reflections to r_mirror_recursions, drawn into pictures before the frame; DrawLineMirrorSurfaces paints each pass's own before its translucent pass.
void RenderMirrors(Diligent::IDeviceContext *ctx);
// [Doruk-Aksoy] Forgets the last frame's mirrors, before the frame's first view.
void BeginMirrorFrame();
// [Doruk-Aksoy] An eye a mirror or skybox pass looks from.
struct MirrorEye { fixed_t x, y, z; angle_t angle; };
// [Doruk-Aksoy] A skybox or a stacked view, by its step (ComputeSkyboxStep, ComputeStackStep), inside the view of node `parent` (-1 the player's) as the node its pass draws its line mirrors and line portals by, seen from the eye now in viewx, viewy, viewz and viewangle; -1 when the frame shows none.
int AddViewStep(Diligent::IDeviceContext *ctx, int step, int parent);
// [Doruk-Aksoy] Those of such a node drawn into pictures of their own, before its pass.
void RenderStepViews(Diligent::IDeviceContext *ctx, int node);
// [Doruk-Aksoy] The mirror view (MirrorViewOf) of skybox `record` as node `parent`'s reflection sees it, whose actors its picture draws.
int ReflectedSkyboxView(int record, int parent);
// [Doruk-Aksoy] The texels of node `node`'s pass that are ever read, all of the player's own (-1).
MirrorPictureRect MirrorPassShown(int node);
// [Doruk-Aksoy] While it stands, the pass being drawn paints the mirrors node `node` shows.
struct MirrorPassScope
{
	explicit MirrorPassScope(int node);
	~MirrorPassScope();
	int outer;
};
void DrawLineMirrorSurfaces(Diligent::IDeviceContext *ctx);
void RenderPlaneMirrors(Diligent::IDeviceContext *ctx);
// [Doruk-Aksoy] The reflections of the reflective planes that mirror node `node`'s pass shows, from the eye now in viewx, viewy and viewz, in the texels `rect` of it; the walk of its view `view` says which it reaches.
void RenderMirroredPlanes(Diligent::IDeviceContext *ctx, int node, int line, int view, const float clip[4], const MirrorPictureRect &rect);
// [Doruk-Aksoy] The mirror node whose reflection is being drawn, -1 for the player's view.
int MirrorPassNode();
// [Doruk-Aksoy] Whether a box can show in the pass being drawn: on its screen, in the texels of it that are read, and on the kept side of its clip planes.
struct PassReach
{
	zx::hwrender::PassPlanes planes;
	PassReach();
	bool Shows(const float mn[3], const float mx[3]) const;
};
// [Doruk-Aksoy] Readies the pictures of the frame's stacked views, before the first view that can show one.
void BeginStackFrame();
// [Doruk-Aksoy] The stacked views standing in `view` (StackViewKey) drawn into their pictures from its eye, now in viewx/viewy/viewz/viewangle; none for kNoMirrorView.
// [Doruk-Aksoy] For a reflection's pass, only the texels it shows (MirrorPassShown); `parent` is the view's node, -1 the player's, which theirs hang from.
void RenderStackViews(Diligent::IDeviceContext *ctx, int view, bool inSkybox, const MirrorPictureRect &shown, int parent);
// [Doruk-Aksoy] Lets the stacked views' pictures made in its scope go to the next view, once the pass showing them is drawn.
struct StackPictureScope
{
	StackPictureScope();
	~StackPictureScope();
	int outer;
};
void UploadWalkVisibility(Diligent::IDeviceContext *ctx);
void WriteSceneConstants(float *cb, const float *clip, float targetW, float targetH, float materialSlots);
// [Doruk-Aksoy] The texture shaders' fua_Uniform values into the vec4s after a constant block's own, when any are declared.
void WriteTextureUniforms(float *tail);
// [Doruk-Aksoy] The actor uniform rows from the render copy, sent only when its table or the declarations changed.
void UploadActorUniforms(Diligent::IDeviceContext *ctx);

// [rc4l] Camera textures (dgcamera.cpp).
void ReleaseCameraTargets();

// [rc4l] The frame driver (dgframe.cpp).
void RecordPresentInterval();
// [rc4l] The back buffer as drawn and not yet presented, as top-down RGB the caller deletes; NULL with the reason in report.
unsigned char *ReadBackBuffer(int &w, int &h, int &format, bool &bgra, FString &report);
bool StandaloneActive();
// [Doruk-Aksoy] Whether the resident scene is the current level's, set up and drawable.
bool LevelSceneCurrent();

#ifdef ZX_ENABLE_REPLAY
// [rc4l] Measurements (dgdiag.cpp).
void CaptureReplayFrame(Diligent::IDeviceContext *ctx, Diligent::ISwapChain *swap);
#endif


// [rc4l] The world camera's matrix and the scene constant buffer every pass writes before it draws.
extern float g_mvp[16];
extern Diligent::RefCntAutoPtr<Diligent::IBuffer> g_cb;
void BuildMVP(float *m);
void DrawWorld(Diligent::IDeviceContext *ctx);
// [rc4l] A pass's targets bound for DrawWorld and cleared: colour to clear, the normals to nothing drawn, depth to far, the G-buffer bound with them when the pass has one.
void BeginPassTargets(Diligent::IDeviceContext *ctx, const PassTargets &targets, const float clear[4]);
// [rc4l] An offscreen view's targets from its colour and depth textures and, for its marks, a normal texture of its size (NULL draws none); a screenView of the frame's size draws at the scene's scale.
PassTargets ViewPassTargets(Diligent::ITexture *color, Diligent::ITexture *depth, Diligent::ITexture *normal, bool screenView);
// [rc4l] The normals every frame-sized view shares, one view drawing at a time; NULL when it cannot be made.
Diligent::ITexture *FrameViewNormal();
// [rc4l] A w by h normal target the G-buffer writes and the decal pass reads.
bool CreateNormalTarget(int w, int h, const char *name, Diligent::RefCntAutoPtr<Diligent::ITexture> &normal);
// [rc4l] A GL vertex (x, y, height) as the mesh stores it (x, height, y), tagged with its piece.
SceneVertex ToSceneVertex(const zx::levelmesh::MeshVertex &sv, unsigned int pieceIndex);
Diligent::ITextureView *EnsureSceneDepth();
// [Doruk-Aksoy] The colour in `format`, or the swapchain's when TEX_FORMAT_UNKNOWN.
bool CreateViewTextures(int w, int h, const char *name,
	Diligent::RefCntAutoPtr<Diligent::ITexture> &color, Diligent::RefCntAutoPtr<Diligent::ITexture> &depth,
	Diligent::TEXTURE_FORMAT format = Diligent::TEX_FORMAT_UNKNOWN);
bool CreatePictureBinding(Diligent::IPipelineState *pso, const char *var, Diligent::ITexture *tex,
	Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> &srb);

// [rc4l] The sky (dgsky.cpp, dgskyportal.cpp, dgskylooks.cpp).
void EnsureSky();
// [Doruk-Aksoy] The block CompileShader puts at a kind's marker (ComputeProgramMarker): GLDEFS shader userShader's program, or the plain one for -1 (dgpipelines.cpp).
std::string ProgramBlock(zx::hwshaders::ProgramKind kind, int userShader);
// [rc4l] Each sky other than the level's that the player's sky surfaces show this frame, drawn into a picture of its own before the frame, which DrawSkySurfaces paints them from.
void RenderSkyLooks(Diligent::IDeviceContext *ctx);
// [rc4l] The same for another view about to be drawn at w by h from the eye in g_mvp (a camera texture, a stacked view by slot, a mirror), before its target is bound; ForgetViewSkyLooks once it is drawn.
void RenderViewSkyLooks(Diligent::IDeviceContext *ctx, bool cameraPass, int stackSlot, bool mirrorPass, int w, int h);
void ForgetViewSkyLooks();
bool RenderSkyPortal(Diligent::IDeviceContext *ctx);
// [Doruk-Aksoy] The skyboxes (records, the main one first) that node `parent`'s view sees, drawn from the eye the engine's view is set to into the pictures of `level`, which the next passes take their sky from until MirrorSkyScope ends.
struct MirrorSkyScope
{
	MirrorSkyScope(Diligent::IDeviceContext *ctx, const int *records, int count, int level, int parent);
	~MirrorSkyScope();
	int outer;
};
void DrawSkyBackground(Diligent::IDeviceContext *ctx);
void DrawSkySurfaces(Diligent::IDeviceContext *ctx);
void ReleaseSkyPipelines();
void ReleaseSkyLevel();
void ResetSkyForLevel();
// [rc4l] Every sky the level's sectors can show made at its set-up, with the player's view's pictures of them, so a transfer line's sky first seen in play costs no pipeline, texture or target.
void PrepareSkyLooks();
void GetSkyConstants(float &angle, float &xScale, float &vScale, unsigned char &capR, unsigned char &capG, unsigned char &capB);
int SkyDraws();
// [Doruk-Aksoy] Drawing into `rtvFormat`, or the swapchain's when TEX_FORMAT_UNKNOWN.
bool CreatePicturePSO(const char *name, const char *ps, Diligent::FILTER_TYPE filter, Diligent::TEXTURE_FORMAT dsvFormat,
	Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso, Diligent::TEXTURE_FORMAT rtvFormat = Diligent::TEX_FORMAT_UNKNOWN);
// [Doruk-Aksoy] This frame's post-process shaders decided, once before the main view; true when the 3D must be drawn apart from the frame for them.
bool BeginPostProcessFrame(bool stereo);
// [Doruk-Aksoy] The beforebloom and scene stages, which leave their result in the frame with the view's own 2D under the scene ones (first2D the quad the rest starts at); false when none ran.
bool RunScenePostProcess(Diligent::IDeviceContext *ctx, int viewQuads, bool present, int &first2D);
// [Doruk-Aksoy] The screen stage, over the frame and its 2D.
void RunScreenPostProcess(Diligent::IDeviceContext *ctx);
// [Doruk-Aksoy] A presented frame, the clock InputTimeDelta counts from.
void PostProcessPresented();

// [Doruk-Aksoy] The full-screen triangle every picture pipeline draws with, vUV 0,0 at the top left.
const char *PictureVS();
// [rc4l] CreatePicturePSO with `count` pictures named in `pictures`, each mutable and sampled with filter; any other resource of ps is static.
bool CreatePicturesPSO(const char *name, const char *ps, Diligent::FILTER_TYPE filter, Diligent::TEXTURE_FORMAT dsvFormat,
	const char *const *pictures, int count, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso,
	Diligent::TEXTURE_FORMAT rtvFormat = Diligent::TEX_FORMAT_UNKNOWN);
// [Doruk-Aksoy] pictureDiv is how many times smaller than the frame the pictures it paints with are.
Diligent::RefCntAutoPtr<Diligent::IPipelineState> CreateScreenSurfacePSO(const char *name,
	Diligent::SHADER_RESOURCE_VARIABLE_TYPE texType, bool depthOnly = false, int pictureDiv = 1);
bool BindScreenSurfaces(Diligent::IDeviceContext *ctx, Diligent::RefCntAutoPtr<Diligent::IBuffer> &vb,
	unsigned int &capacity, const TArray<SceneVertex> &sv, Diligent::IPipelineState *pso, const char *name);
void DrawScreenSurfaceRun(Diligent::IDeviceContext *ctx, Diligent::IShaderResourceBinding *srb, unsigned int first, unsigned int count);

}} // namespace zx::hwrender

#endif // ZX_DGSCENE_INTERNAL_H
