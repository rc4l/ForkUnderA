// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The skybox portal: the world rendered from a sky viewpoint into the picture that is the sky, the pipelines that paint a picture over a target or onto surfaces by screen position, and the sky surfaces and occluders cut from the world.

#include "features/hwrender/diligent/dgsky_internal.h"
#include <memory>
#include <string>
#include <vector>
#include "features/gamecopy/players.h"   // [rc4l] the sky viewpoints as the render copy holds them

namespace zx { namespace hwrender {

// [rc4l] ZDoom's other skybox is a place, an ASkyViewpoint whose view of the world is the sky, rendered like a mirror into a picture painted first as the frame's background.
// [Doruk-Aksoy] One picture per skybox the frame sees, up to fua_dg_skyportal_views, the first the frame's main sky.
struct SkyPortalView
{
	Diligent::RefCntAutoPtr<Diligent::ITexture> color, depth;
	// [rc4l] The normals the skybox view's G-buffer writes and its decal pass reads, at its own scale.
	Diligent::RefCntAutoPtr<Diligent::ITexture> normal;
	Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> surfSRB;
	bool failed = false;   // [Doruk-Aksoy] couldn't be made at this size, so not tried again until it changes
};
// [Doruk-Aksoy] The pictures one view takes its sky from.
struct SkyPortalSet
{
	SkyPortalView views[kMaxSkyPortalViews];
	int records[kMaxSkyPortalViews];
	int slots[kMaxSkyPortalViews];   // [Doruk-Aksoy] the view each picture is drawn into
	int srbView = -1;                // [Doruk-Aksoy] the view the main sky's binding samples
	int count = 0;                   // [Doruk-Aksoy] the pictures it holds now
	Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> srb;
};
// [Doruk-Aksoy] The player's view's first, then one for the reflections of each depth, each finished with before the next of its depth begins.
static std::vector<std::unique_ptr<SkyPortalSet> > g_skySets;
// [Doruk-Aksoy] The set the pass's sky comes from, -1 when it is no skybox's.
static int g_skySet = -1;
// [Doruk-Aksoy] What every reflection's skybox draws with, one at a time, since only its colour outlives its pass.
static Diligent::RefCntAutoPtr<Diligent::ITexture> g_reflectedSkyDepth, g_reflectedSkyNormal;
static Diligent::RefCntAutoPtr<Diligent::IPipelineState> g_skyPortalPSO;
static int  g_skyPortalW = 0, g_skyPortalH = 0;
static Diligent::RefCntAutoPtr<Diligent::IPipelineState> g_skySurfPSO;
static Diligent::RefCntAutoPtr<Diligent::IBuffer> g_skySurfVB;
static unsigned int g_skySurfVBCapacity = 0;

// [rc4l] The skyboxes this frame's sky comes from as records into out, none for an ordinary sky, capped since each is a full scene render (docs/tdr-crash-after-map-loads.md).
static int CurrentSkyViewpoints(int *out, int max)
{
	if (!fua_dg_skyportal) return 0;
	// [rc4l] The viewpoints the visible sky surfaces name come first, since the camera sector's shows the right city from the wrong room on a map with several skyboxes.
	int ranked[kMaxSkyPortalViews];
	const int voted = zx::levelmesh::SkyQuadViewpoints(ranked, max);
	int n = 0;
	for (int i = 0; i < voted; i++) if (zx::gamecopy::Record(ranked[i]) != NULL) out[n++] = ranked[i];
	if (n > 0) return n;
	const zx::gamecopy::ActorRecord *const camera = zx::gamecopy::CameraOf(consoleplayer);
	sector_t *sec = camera != NULL ? camera->Sector : NULL;
	// [rc4l] A stacked ceiling's "skybox" is the stack's anchor, as GLWall::SkyPlane knows, and a sky rendered from it is the town seen from a rooftop.
	int sb = (sec != NULL && sec->portals[sector_t::ceiling] == NULL) ? zx::gamecopy::SkyBoxOf(sec, sector_t::ceiling) : -1;
	if (zx::gamecopy::Record(sb) == NULL) sb = zx::gamecopy::DefaultSkyBox();
	if (zx::gamecopy::Record(sb) == NULL) return 0;
	out[0] = sb;
	return 1;
}

// [rc4l] A full-screen triangle built from the vertex index, with no buffer and no input layout.
static const char *kSkyPortalVS =
	"#version 450\n"
	"layout(location = 0) out vec2 vUV;\n"
	"void main() {\n"
	"    vec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));\n"
	// [rc4l] V is flipped, since clip space's +Y is down while the picture was rasterised with row 0 at the top, which stood the skybox on its head.
	"    vUV = vec2(p.x, 1.0 - p.y);\n"
	"    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
	"}\n";

static const char *kSkyPortalPS =
	"#version 450\n"
	"layout(location = 0) in vec2 vUV;\n"
	"layout(binding = 1) uniform texture2D uTex; uniform sampler uTex_sampler;\n"
	"layout(location = 0) out vec4 outColor;\n"
	// [Doruk-Aksoy] By screen position as the sky surfaces sample it (kScreenSurfPS), since under dynamic resolution only the picture's top left holds this frame's sky.
	"void main() { outColor = vec4(texture(sampler2D(uTex, uTex_sampler), gl_FragCoord.xy / (PICTURE_DIV * vec2(textureSize(sampler2D(uTex, uTex_sampler), 0)))).rgb, 1.0); }\n";

const char *PictureVS() { return kSkyPortalVS; }

// [rc4l] A pipeline that paints one picture, uTex, over its whole target with kSkyPortalVS's triangle and the fragment stage ps, never against depth; dsvFormat is whatever depth buffer is bound beside it.
bool CreatePicturePSO(const char *name, const char *ps, Diligent::FILTER_TYPE filter, Diligent::TEXTURE_FORMAT dsvFormat,
	Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso, Diligent::TEXTURE_FORMAT rtvFormat)
{
	static const char *const kPicture[] = { "uTex" };
	return CreatePicturesPSO(name, ps, filter, dsvFormat, kPicture, 1, pso, rtvFormat);
}

bool CreatePicturesPSO(const char *name, const char *ps, Diligent::FILTER_TYPE filter, Diligent::TEXTURE_FORMAT dsvFormat,
	const char *const *pictures, int count, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso, Diligent::TEXTURE_FORMAT rtvFormat)
{
	auto *dev = GetDevice();
	auto *swap = GetSwapChain();
	if (!dev || !swap) return false;
	FString vsName, psName, psoName;
	vsName.Format("%s VS", name); psName.Format("%s PS", name); psoName.Format("%s PSO", name);
	Diligent::RefCntAutoPtr<Diligent::IShader> vs, fs;
	vs = CompileShader(Diligent::SHADER_TYPE_VERTEX, vsName.GetChars(), kSkyPortalVS);
	fs = CompileShader(Diligent::SHADER_TYPE_PIXEL, psName.GetChars(), ps);
	if (!vs || !fs) return false;
	Diligent::SamplerDesc samp;
	samp.MinFilter = samp.MagFilter = samp.MipFilter = filter;
	samp.AddressU = Diligent::TEXTURE_ADDRESS_CLAMP;
	samp.AddressV = Diligent::TEXTURE_ADDRESS_CLAMP;
	std::vector<Diligent::ImmutableSamplerDesc> samplers;
	std::vector<Diligent::ShaderResourceVariableDesc> vars;
	for (int i = 0; i < count; i++)
	{
		samplers.push_back(Diligent::ImmutableSamplerDesc(Diligent::SHADER_TYPE_PIXEL, pictures[i], samp));
		vars.push_back(Diligent::ShaderResourceVariableDesc(Diligent::SHADER_TYPE_PIXEL, pictures[i], Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE));
	}
	Diligent::GraphicsPipelineStateCreateInfo pci;
	pci.PSODesc.Name = psoName.GetChars();
	pci.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;
	pci.GraphicsPipeline.NumRenderTargets = 1;
	pci.GraphicsPipeline.RTVFormats[0] = rtvFormat != Diligent::TEX_FORMAT_UNKNOWN ? rtvFormat : swap->GetDesc().ColorBufferFormat;
	pci.GraphicsPipeline.DSVFormat = dsvFormat;
	pci.GraphicsPipeline.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	pci.GraphicsPipeline.RasterizerDesc.CullMode = Diligent::CULL_MODE_NONE;
	pci.GraphicsPipeline.DepthStencilDesc.DepthEnable = false;
	pci.GraphicsPipeline.DepthStencilDesc.DepthWriteEnable = false;
	pci.PSODesc.ResourceLayout.Variables = vars.data();
	pci.PSODesc.ResourceLayout.NumVariables = (Diligent::Uint32)vars.size();
	pci.PSODesc.ResourceLayout.ImmutableSamplers = samplers.data();
	pci.PSODesc.ResourceLayout.NumImmutableSamplers = (Diligent::Uint32)samplers.size();
	pci.pVS = vs;
	pci.pPS = fs;
	pso.Release();
	CreatePipeline(pci, &pso);
	return pso.RawPtr() != nullptr;
}

// [rc4l] A surface painted from a picture of the world by its own screen position -- the sky's from the skybox's view, a stacked plane from its view -- and depth-written like any wall.
#define FUA_SCREEN_SURF_VS(offset) \
	"#version 450\n" \
	"layout(location = 0) in vec3 aPos;\n" \
	"layout(location = 1) in vec2 aUV;\n" \
	"layout(location = 2) in float aPiece;\n" \
	FUA_CONSTANTS_GLSL \
	"layout(location = 0) out vec3 vWorld;\n" \
	"void main() {\n" \
	"    vWorld = aPos;\n" \
	"    gl_Position = uMVP * vec4(aPos, 1.0);\n" \
	offset \
	"}\n"
static const char *kScreenSurfVS = FUA_SCREEN_SURF_VS("");
// [Doruk-Aksoy] Here and not by a depth bias, whose step grows with a triangle's deepest corner and is huge for one reaching behind the eye.
static const char *kScreenSurfFartherVS = FUA_SCREEN_SURF_VS("    gl_Position.z += 1e-6 * gl_Position.w;\n");
// [rc4l] No cut at the horizon: GL fills a sky wall through its stencil over the whole visible wall, below eye level too, which is what hides what stands behind it.
// [rc4l] A mirror's pass draws these from the main walk, so one beyond the glass, between the reflected eye and the mirror, would paint over the reflection; the clip drops it as it drops the world there.
static const char *kScreenSurfPS =
	"#version 450\n"
	FUA_CONSTANTS_GLSL
	"layout(binding = 1) uniform texture2D uSky; uniform sampler uSky_sampler;\n"
	"layout(location = 0) in vec3 vWorld;\n"
	"layout(location = 0) out vec4 outColor;\n"
	"void main() {\n"
	FUA_MIRROR_CLIP_GLSL("vWorld")
	// [rc4l] Sampled by screen fraction against the sky picture's own size, since a texel fetch or uScreen is wrong whenever the picture is not the window's size (a side-by-side window, a mirror's constants).
	// [Doruk-Aksoy] PICTURE_DIV is how many times smaller than the frame it is drawn (fua_dg_skyportal_scale).
	"    vec2 uv = gl_FragCoord.xy / (PICTURE_DIV * vec2(textureSize(sampler2D(uSky, uSky_sampler), 0)));\n"
	"    outColor = vec4(texture(sampler2D(uSky, uSky_sampler), uv).rgb, 1.0);\n"
	"}\n";

// [rc4l] A fragment stage for a pass that only writes depth, clipped at a mirror as the coloured one is.
static const char *kScreenSurfDepthPS =
	"#version 450\n"
	FUA_CONSTANTS_GLSL
	"layout(location = 0) in vec3 vWorld;\n"
	"void main() {\n"
	FUA_MIRROR_CLIP_GLSL("vWorld")
	"}\n";

// [rc4l] The pipeline for such surfaces: texType says whether uSky is one fixed picture (the sky) or one per binding (each stacked view).
Diligent::RefCntAutoPtr<Diligent::IPipelineState> CreateScreenSurfacePSO(const char *name,
	Diligent::SHADER_RESOURCE_VARIABLE_TYPE texType, bool depthOnly, int pictureDiv, bool farther)
{
	Diligent::RefCntAutoPtr<Diligent::IPipelineState> pso;
	auto *dev = GetDevice();
	auto *swap = GetSwapChain();
	if (!dev || !swap || !g_cb) return pso;
	const auto &sd = swap->GetDesc();
	const std::string ps = ComputePictureDivShader(depthOnly ? kScreenSurfDepthPS : kScreenSurfPS, pictureDiv);
	Diligent::RefCntAutoPtr<Diligent::IShader> svs, sps;
	svs = CompileShader(Diligent::SHADER_TYPE_VERTEX, name, farther ? kScreenSurfFartherVS : kScreenSurfVS);
	sps = CompileShader(Diligent::SHADER_TYPE_PIXEL, name, ps.c_str());
	if (!svs || !sps) return pso;

	Diligent::ShaderResourceVariableDesc surfVars[] = {
		{ Diligent::SHADER_TYPE_PIXEL, "uSky", texType },
		{ Diligent::SHADER_TYPE_PIXEL, "Constants", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC },
	};
	// [rc4l] uSky's sampler, uSky_sampler, is immutable, or it is a variable nothing binds.
	Diligent::SamplerDesc ssamp;
	ssamp.MinFilter = Diligent::FILTER_TYPE_LINEAR;
	ssamp.MagFilter = Diligent::FILTER_TYPE_LINEAR;
	ssamp.MipFilter = Diligent::FILTER_TYPE_POINT;
	ssamp.AddressU = Diligent::TEXTURE_ADDRESS_CLAMP;
	ssamp.AddressV = Diligent::TEXTURE_ADDRESS_CLAMP;
	Diligent::ImmutableSamplerDesc surfSamplers[] = {
		{ Diligent::SHADER_TYPE_PIXEL, "uSky", ssamp },
	};
	Diligent::LayoutElement selems[] = {
		Diligent::LayoutElement{0, 0, 3, Diligent::VT_FLOAT32, false},
		Diligent::LayoutElement{1, 0, 2, Diligent::VT_FLOAT32, false},
		Diligent::LayoutElement{2, 0, 1, Diligent::VT_FLOAT32, false},
	};
	Diligent::GraphicsPipelineStateCreateInfo pci;
	pci.PSODesc.Name = name;
	pci.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;
	pci.GraphicsPipeline.NumRenderTargets = 1;
	pci.GraphicsPipeline.RTVFormats[0] = SceneColorFormat();
	pci.GraphicsPipeline.DSVFormat = sd.DepthBufferFormat;
	pci.GraphicsPipeline.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	pci.GraphicsPipeline.RasterizerDesc.CullMode = Diligent::CULL_MODE_NONE;
	ClampDepthLikeGL(pci.GraphicsPipeline);
	pci.GraphicsPipeline.DepthStencilDesc.DepthEnable = true;
	// [rc4l] Depth tested and written, which measured cheaper at all three vantages tried than leaving the passes after it to draw over the sky.
	pci.GraphicsPipeline.DepthStencilDesc.DepthWriteEnable = true;
	// [rc4l] LESS_EQUAL as GL's GL_LEQUAL, since a sky surface is coplanar with the wall it replaces and fails LESS every time while looking correct from outside.
	pci.GraphicsPipeline.DepthStencilDesc.DepthFunc = Diligent::COMPARISON_FUNC_LESS_EQUAL;
	// [rc4l] No depth bias, since a surface coplanar with the wall it replaces would lose every such contest, and GL's own quads need none.
	pci.GraphicsPipeline.InputLayout.LayoutElements = selems;
	pci.GraphicsPipeline.InputLayout.NumElements = 3;
	pci.PSODesc.ResourceLayout.Variables = surfVars;
	pci.PSODesc.ResourceLayout.NumVariables = 2;
	pci.PSODesc.ResourceLayout.ImmutableSamplers = surfSamplers;
	pci.PSODesc.ResourceLayout.NumImmutableSamplers = 1;
	if (depthOnly)
	{
		// [rc4l] A depth-only pass reads no picture, so it declares just the constants, surfVars' second entry.
		pci.PSODesc.ResourceLayout.Variables = &surfVars[1];
		pci.PSODesc.ResourceLayout.NumVariables = 1;
		pci.PSODesc.ResourceLayout.NumImmutableSamplers = 0;
		pci.GraphicsPipeline.BlendDesc.RenderTargets[0].RenderTargetWriteMask = Diligent::COLOR_MASK_NONE;
	}
	pci.pVS = svs;
	pci.pPS = sps;
	CreatePipeline(pci, &pso);
	if (!pso) return pso;
	if (!BindSceneConstants(pso))
	{
		Printf("vulkan %s OFF: pipeline missing its constants\n", name);
		pso.Release();
	}
	return pso;
}

// [Doruk-Aksoy] A test's stand-in for running out of memory: this view gets its colour but never its depth.
CVAR(Int, fua_dg_skyportal_failview, -1, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

// [Doruk-Aksoy] A view's depth and normals, its own in the player's set and the shared ones in a reflection's.
static void MakeSkyPortalDepth(bool player, SkyPortalView &v, int w, int h)
{
	if (player || !g_reflectedSkyDepth)
	{
		CreateDepthTarget(w, h, "fua sky portal", v.depth);
		CreateNormalTarget(w, h, "fua sky portal", v.normal);
		if (player) return;
		g_reflectedSkyDepth = v.depth;
		g_reflectedSkyNormal = v.normal;
	}
	v.depth = g_reflectedSkyDepth;
	v.normal = g_reflectedSkyNormal;
}

// [Doruk-Aksoy] View i of set `set` whole, or released and marked failed when any part of it can't be made.
static bool MakeSkyPortalView(int set, int i, int w, int h)
{
	SkyPortalView &v = g_skySets[set]->views[i];
	if (v.failed) return false;
	const auto complete = [&] { return ComputeSkyViewComplete(!!v.color, !!v.depth, !g_skySurfPSO || !!v.surfSRB); };
	if (complete()) return true;
	const bool made = CreateColorTarget(w, h, "fua sky portal", v.color, SceneColorFormat());
	if (made) MakeSkyPortalDepth(set == 0, v, w, h);
	if (i == fua_dg_skyportal_failview) v.depth.Release();
	if (made && v.depth && g_skySurfPSO) CreatePictureBinding(g_skySurfPSO, "uSky", v.color, v.surfSRB);
	if (complete()) return true;
	v = SkyPortalView();
	v.failed = true;
	return false;
}

// [Doruk-Aksoy] Every view's pictures let go, at another size or for good.
static void ReleaseSkyPortalSets()
{
	g_skySets.clear();
	g_skySet = -1;
	g_reflectedSkyDepth.Release();
	g_reflectedSkyNormal.Release();
}

// [Doruk-Aksoy] Set `set` ready to take `views` pictures; returns how many it can, 0 for none.
static int EnsureSkyPortalResources(int set, int views)
{
	auto *dev = GetDevice();
	auto *swap = GetSwapChain();
	if (!dev || !swap) return 0;

	// [rc4l] Full resolution, since a sky portal is a view of a city whose pixels land 1:1 and halved looked softer than GL, with fua_dg_skyportal_scale left to halve it when a map needs the frame time.
	const int div = ComputeSkyPortalDivisor(fua_dg_skyportal_scale);
	const int w = FrameWidth() / div, h = FrameHeight() / div;
	if (w <= 0 || h <= 0) return 0;
	if (g_skyPortalW != w || g_skyPortalH != h)
	{
		ReleaseSkyPortalSets();
		g_skyPortalPSO.Release();	// [Doruk-Aksoy] its shader holds the divisor, as the surfaces' does
		g_skySurfPSO.Release();
		g_skyPortalW = w; g_skyPortalH = h;
	}

	// [rc4l] Same standing as the dome it replaces: drawn first, never against the depth buffer, into the frame's own targets.
	if (!g_skyPortalPSO && !CreatePicturePSO("fua sky portal", ComputePictureDivShader(kSkyPortalPS, div).c_str(), Diligent::FILTER_TYPE_LINEAR, swap->GetDesc().DepthBufferFormat, g_skyPortalPSO, SceneColorFormat()))
		return 0;
	// [Doruk-Aksoy] Mutable, so each picture binds its own.
	if (!g_skySurfPSO) g_skySurfPSO = CreateScreenSurfacePSO("fua sky surface", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE, false, div);
	// [Doruk-Aksoy] Made as the frame first needs each and kept until the size changes, a view that fails passed over for the next.
	while ((int)g_skySets.size() <= set) g_skySets.emplace_back(new SkyPortalSet);
	SkyPortalSet &s = *g_skySets[set];
	const int ready = ComputeSkyViewSlots(kMaxSkyPortalViews, views, [&](int i) { return MakeSkyPortalView(set, i, w, h); }, s.slots);
	if (ready == 0) return 0;
	if (s.srbView != s.slots[0])
	{
		s.srb.Release();
		s.srbView = -1;
		if (!CreatePictureBinding(g_skyPortalPSO, "uTex", s.views[s.slots[0]].color, s.srb)) return 0;
		s.srbView = s.slots[0];
	}
	return ready;
}

// [Doruk-Aksoy] One skybox's picture: the world from record `record` into view v, `level` portals deep inside node `parent`'s view.
static void RenderSkyPortalView(Diligent::IDeviceContext *ctx, int record, SkyPortalView &v, int level, int parent)
{
	const zx::gamecopy::ActorRecord *const sb = zx::gamecopy::Record(record);
	const fixed_t sx = viewx, sy = viewy, sz = viewz;
	const angle_t sa = viewangle;

	// [rc4l] The viewpoint interpolated with its own angle added to the camera's, which is how a skybox parallaxes and turns, and only when it has a previous position, since one that never moved lerps from the map's origin.
	const fixed_t frac = r_TicFrac;
	const bool moved = (sb->PrevX != 0 || sb->PrevY != 0 || sb->PrevZ != 0);
	viewx = moved ? sb->PrevX + FixedMul(frac, sb->x - sb->PrevX) : sb->x;
	viewy = moved ? sb->PrevY + FixedMul(frac, sb->y - sb->PrevY) : sb->y;
	viewz = moved ? sb->PrevZ + FixedMul(frac, sb->z - sb->PrevZ) : sb->z;
	viewangle = sa + (moved ? zx::InterpolateAngleBAM(sb->PrevAngle, sb->angle, (int64_t)frac)
	                        : sb->angle);

	// [rc4l] The eye never sits inside the skybox room's floor or ceiling.
	if (sb->Sector != NULL)
	{
		const fixed_t fl = sb->Sector->rc.floorplane.ZatPoint(sb->x, sb->y);
		const fixed_t ce = sb->Sector->rc.ceilingplane.ZatPoint(sb->x, sb->y);
		if (viewz < fl + 4 * FRACUNIT) viewz = fl + 4 * FRACUNIT;
		if (viewz > ce - 4 * FRACUNIT) viewz = ce - 4 * FRACUNIT;
	}

	// [Doruk-Aksoy] Its own stacked views and mirrors first, at this eye, into pictures only a sky drawn at their size can show.
	int node = -1;
	const bool showsPictures = g_skyPortalW == FrameWidth() && g_skyPortalH == FrameHeight();
	const int view = parent >= 0 ? ReflectedSkyboxView(record, parent) : zx::levelmesh::ComputeSkyboxStep(record);
	const StackPictureScope stackPictures;
	if (showsPictures)
	{
		RenderStackViews(ctx, view, true, MirrorPassShown(parent));
		const MirrorEye eye = { viewx, viewy, viewz, viewangle };
		node = RenderSkyboxMirrors(ctx, record, eye, level, parent);
	}
	const MirrorPassScope mirrors(node);

	// [rc4l] Where the portal camera stands, recorded before the restore below hands back the player's position, which made the reach test exclude everything.
	g_pass.skyCamX = FIXED2FLOAT(viewx);
	g_pass.skyCamY = FIXED2FLOAT(viewy);
	g_pass.skyCamZ = FIXED2FLOAT(viewz);
	BuildMVP(g_mvp);
	viewx = sx; viewy = sy; viewz = sz; viewangle = sa;

	const float clearCol[4] = { 0.f, 0.f, 0.f, 1.f };
	PassTargets targets = ViewPassTargets(v.color, v.depth, v.normal, true);
	// [Doruk-Aksoy] Read texel for texel at the frame's size, so a reflection's shows no more of it than of its own pass.
	if (showsPictures) targets.shown = MirrorPassShown(parent);
	BeginPassTargets(ctx, targets, clearCol);
	if (g_cb)
	{
		Diligent::MapHelper<float> cb(ctx, g_cb, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
		for (int k = 0; k < 16; k++) cb[k] = g_mvp[k];
		WriteTextureUniforms(&cb[0] + zx::hwrender::kSceneConstantFloats);
	}
	g_pass.inSkyPortal = true;
	// [Doruk-Aksoy] The actors this skybox's walk built, or with no skybox walked the frame's, as before the walk drew any.
	// [Doruk-Aksoy] In a reflection, those built for that view of it.
	if (parent >= 0) g_pass.mirrorView = view;
	else g_pass.skyView = zx::levelmesh::SkyboxWalked() ? record : -1;
	if (showsPictures) g_pass.stackView = view;
	DrawWorld(ctx);
	g_pass.stackView = zx::levelmesh::kNoMirrorView;
	g_pass.skyView = -1;
	g_pass.mirrorView = -1;
	g_pass.inSkyPortal = false;
}

// [Doruk-Aksoy] Every picture of set `set`, for the view of node `parent` that many portals deep.
static void RenderSkySet(Diligent::IDeviceContext *ctx, int set, const int *records, int pictures, int parent)
{
	for (int i = 0; i < pictures; i++)
	{
		SkyPortalSet &s = *g_skySets[set];
		RenderSkyPortalView(ctx, records[i], s.views[s.slots[i]], set + 1, parent);
		s.records[i] = records[i];
	}
	g_skySets[set]->count = pictures;
}

// [Doruk-Aksoy] A drawn set's pictures readied to be read, outside any render pass, and the next passes' sky from now on.
static void HandOverSkySet(Diligent::IDeviceContext *ctx, int set)
{
	SkyPortalSet &s = *g_skySets[set];
	Diligent::StateTransitionDesc barriers[kMaxSkyPortalViews];
	for (int i = 0; i < s.count; i++)
		barriers[i] = Diligent::StateTransitionDesc(s.views[s.slots[i]].color, Diligent::RESOURCE_STATE_UNKNOWN,
			Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
	ctx->TransitionResourceStates((Diligent::Uint32)s.count, barriers);
	g_skySet = set;
}

// [rc4l] The world from the skybox viewpoint, rendered before the frame's own world pass, since the world draw derives its visible set once per call and re-entering it loses the map.
// [Doruk-Aksoy] Once per skybox the frame sees, up to fua_dg_skyportal_views.
bool RenderSkyPortal(Diligent::IDeviceContext *ctx)
{
	g_skySet = -1;
	if (!fua_dg_skyportal) return false;
	int records[kMaxSkyPortalViews];
	const int count = CurrentSkyViewpoints(records, ComputeSkyPortalViewCap(fua_dg_skyportal_views));
	if (count == 0) return false;
	const int pictures = EnsureSkyPortalResources(0, count);
	if (pictures == 0) return false;

	auto *brtv = FrameRTV();
	// [rc4l] The world pass's own readable depth buffer, since the frame's is one nothing has written to.
	Diligent::ITextureView *bdsv = EnsureSceneDepth();
	if (!bdsv) bdsv = FrameDSV();
	float savedMVP[16];
	for (int i = 0; i < 16; i++) savedMVP[i] = g_mvp[i];

	RenderSkySet(ctx, 0, records, pictures, -1);

	// [rc4l] The screen gets back its own target and full viewport, which the frame assumes.
	for (int k = 0; k < 16; k++) g_mvp[k] = savedMVP[k];
	BindTargets(ctx, 1, &brtv, bdsv);
	ctx->SetViewports(1, nullptr, 0, 0);
	if (g_cb)
	{
		Diligent::MapHelper<float> cb(ctx, g_cb, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
		for (int k = 0; k < 16; k++) cb[k] = g_mvp[k];
		WriteTextureUniforms(&cb[0] + zx::hwrender::kSceneConstantFloats);
	}
	// [rc4l] The picture changes hands here, outside the frame's render pass, since a transition asked for mid-pass ends the pass and the world drawn after lands outside it.
	HandOverSkySet(ctx, 0);
	return true;
}

MirrorSkyScope::MirrorSkyScope(Diligent::IDeviceContext *ctx, const int *records, int count, int level, int parent) : outer(g_skySet)
{
	// [Doruk-Aksoy] With no portal walked nothing says what the reflection sees, so it keeps the player's sky.
	if (!fua_dg_skyportal || !zx::levelmesh::PortalViewsDerived()) return;
	g_skySet = -1;
	const int pictures = count > 0 ? EnsureSkyPortalResources(level, count) : 0;
	if (pictures == 0) return;
	RenderSkySet(ctx, level, records, pictures, parent);
	ctx->SetRenderTargets(0, nullptr, nullptr, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
	HandOverSkySet(ctx, level);
}
MirrorSkyScope::~MirrorSkyScope() { g_skySet = outer; }

// [rc4l] See dgshared.h: the portal pass's camera, for passes that apply the same reach as the world.
bool SkyPortalReach(float &camX, float &camY, float &reach)
{
	if (!g_pass.inSkyPortal || fua_dg_skyportal_reach <= 0.f) return false;
	camX = g_pass.skyCamX;
	camY = g_pass.skyCamY;
	reach = fua_dg_skyportal_reach;
	return true;
}

// [Doruk-Aksoy] See dgshared.h: what this pass leaves out of a box in the map plane, the world's batches and its translucent and dynamic draws alike.
bool SkyPortalLeavesOut(float minX, float maxX, float minY, float maxY)
{
	return zx::hwrender::ComputeSkyPortalLeavesOut(g_pass.inSkyPortal, zx::levelmesh::SkyboxWalked(), fua_dg_skyportal_reach,
		minX, maxX, minY, maxY, g_pass.skyCamX, g_pass.skyCamY);
}

// [rc4l] What the viewpoint saw, laid down as the background with depth left open, so the world draws over it in the same pass.
bool BlitSkyPortal(Diligent::IDeviceContext *ctx)
{
	if (g_skySet < 0 || !g_skyPortalPSO || !g_skySets[g_skySet]->srb) return false;
	ctx->SetPipelineState(g_skyPortalPSO);
	ctx->CommitShaderResources(g_skySets[g_skySet]->srb, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
	Diligent::DrawAttribs dr;
	dr.NumVertices = 3;
	dr.Flags = Diligent::DRAW_FLAG_VERIFY_ALL;
	ctx->Draw(dr);
	return true;
}

// [rc4l] The sky as depth-writing surfaces -- GL's captured quads plus the horizon lines' -- painted from the sky image by screen position.
// [rc4l] Uploads a frame's screen-sampled surfaces and binds them under pso, ready for a draw per picture; false when there is nothing to draw.
bool BindScreenSurfaces(Diligent::IDeviceContext *ctx, Diligent::RefCntAutoPtr<Diligent::IBuffer> &vb,
	unsigned int &capacity, const TArray<SceneVertex> &sv, Diligent::IPipelineState *pso, const char *name)
{
	if (sv.Size() < 3 || !UploadGrowingVB(ctx, vb, capacity, &sv[0], sv.Size(), sizeof(SceneVertex), 256, name)) return false;
	Diligent::IBuffer *vbs[] = { vb };
	const Diligent::Uint64 offsets[] = { 0 };
	ctx->SetVertexBuffers(0, 1, vbs, offsets, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION,
		Diligent::SET_VERTEX_BUFFERS_FLAG_RESET);
	ctx->SetPipelineState(pso);
	return true;
}

// [rc4l] One run of bound surfaces, painted from the picture srb carries.
void DrawScreenSurfaceRun(Diligent::IDeviceContext *ctx, Diligent::IShaderResourceBinding *srb, unsigned int first, unsigned int count)
{
	ctx->CommitShaderResources(srb, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
	Diligent::DrawAttribs dr;
	dr.NumVertices = count;
	dr.StartVertexLocation = first;
	dr.Flags = Diligent::DRAW_FLAG_VERIFY_ALL;
	ctx->Draw(dr);
}

// [rc4l] This pass's sky surfaces: GL's own sky quads for the view being drawn, plus the sky halves of the horizon lines, which come from the map.
// [Doruk-Aksoy] meshVerts, when given, gets how many lead the horizon's.
static void GatherSkySurfaces(TArray<SceneVertex> &sv, int *meshVerts = NULL)
{
	int nverts = 0, nhorizon = 0;
	// [Doruk-Aksoy] A mirror's or skybox's pass takes those its own walk saw, or what stands behind one would show.
	const int view = g_pass.skyView >= 0 ? zx::levelmesh::ComputeSkyboxStep(g_pass.skyView) : g_pass.mirrorView;
	const zx::levelmesh::MeshVertex *src = view != -1 ? zx::levelmesh::ViewSkyVertices(nverts, view) :
		zx::levelmesh::SkyQuadVertices(nverts, zx::levelmesh::ComputeSkyDrawList(g_pass.inCameraPass, g_pass.stackSlot));
	// [rc4l] A horizon line is built for the player's eye, so a stacked view, which stands somewhere else, takes none; the sky starts at this pass's eye, where the horizon pass stops the floor half.
	float eye[3];
	const zx::levelmesh::MeshVertex *hsrc = (g_pass.stackSlot < 0 && zx::horizon::ComputeEyeFromViewProjection(g_mvp, eye))
		? zx::horizon::HorizonSkyVertices(nhorizon, eye[1]) : NULL;
	if (src == NULL) nverts = 0;
	if (hsrc == NULL) nhorizon = 0;
	// [rc4l] Sized once and filled, as a Push a vertex was 3% of a Sunder MAP14 frame's main thread.
	sv.Resize((unsigned)(nverts + nhorizon));
	SceneVertex *out = sv.Size() > 0 ? &sv[0] : NULL;
	for (int i = 0; i < nverts; i++) out[i] = ToSceneVertex(src[i], 0);
	for (int i = 0; i < nhorizon; i++) out[nverts + i] = ToSceneVertex(hsrc[i], 0);
	if (meshVerts != NULL) *meshVerts = nverts;
}

// [rc4l] Under a plain sky dome, the same surfaces in depth only, before the world: GL's sky walls reach to 32768 and hide whatever stands behind them, and the dome is already the colour there.
static Diligent::RefCntAutoPtr<Diligent::IPipelineState> g_skyOccluderPSO;
static Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> g_skyOccluderSRB;
static Diligent::RefCntAutoPtr<Diligent::IBuffer> g_skyOccluderVB;
static unsigned int g_skyOccluderVBCapacity = 0;

void DrawSkyOccluders(Diligent::IDeviceContext *ctx)
{
	if (g_skySet >= 0) return;
	if (!g_skyOccluderPSO)
	{
		g_skyOccluderPSO = CreateScreenSurfacePSO("fua sky occluder", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC, true);
		if (!g_skyOccluderPSO) return;
		g_skyOccluderPSO->CreateShaderResourceBinding(&g_skyOccluderSRB, true);
	}
	if (!g_skyOccluderSRB) return;
	static TArray<SceneVertex> sv;
	GatherSkySurfaces(sv);
	if (!BindScreenSurfaces(ctx, g_skyOccluderVB, g_skyOccluderVBCapacity, sv, g_skyOccluderPSO, "fua sky occluder VB")) return;
	DrawScreenSurfaceRun(ctx, g_skyOccluderSRB, 0, sv.Size());
}

// [Doruk-Aksoy] The surfaces in sv regrouped into sorted, one run per picture, each mesh quad (6 vertices) by the skybox its v names and the horizon's with the main picture; runFirst and runCount in vertices.
static void SortSkySurfaces(const SkyPortalSet &s, const TArray<SceneVertex> &sv, int meshVerts, TArray<SceneVertex> &sorted, int *runFirst, int *runCount)
{
	static std::vector<int> picture, order;
	const int quads = meshVerts / 6;
	const int blocks = quads + ((int)sv.Size() > quads * 6 ? 1 : 0);
	picture.resize(blocks);
	order.resize(blocks);
	for (int q = 0; q < quads; q++) picture[q] = ComputeSkyPicture((int)sv[q * 6].v, s.records, s.count);
	if (blocks > quads) picture[quads] = 0;
	int blockFirst[kMaxSkyPortalViews], blockCount[kMaxSkyPortalViews];
	ComputeSkyPictureRuns(blocks > 0 ? &picture[0] : NULL, blocks, s.count, blocks > 0 ? &order[0] : NULL, blockFirst, blockCount);
	sorted.Resize(sv.Size());
	unsigned at = 0;
	for (int p = 0; p < s.count; p++)
	{
		runFirst[p] = (int)at;
		for (int k = blockFirst[p]; k < blockFirst[p] + blockCount[p]; k++)
		{
			const int b = order[k];
			const unsigned first = (unsigned)(b * 6), count = b < quads ? 6u : sv.Size() - (unsigned)(quads * 6);
			for (unsigned i = 0; i < count; i++) sorted[at++] = sv[first + i];
		}
		runCount[p] = (int)at - runFirst[p];
	}
}

// [rc4l] The sky surfaces painted from the portal's picture when this frame's sky is one; false when none drew.
// [Doruk-Aksoy] Each from its own skybox's picture when the frame drew several.
bool DrawSkyPortalSurfaces(Diligent::IDeviceContext *ctx)
{
	if (g_skySet < 0 || !g_skySurfPSO) return false;
	const SkyPortalSet &s = *g_skySets[g_skySet];
	if (s.count == 0 || !s.views[s.slots[0]].surfSRB) return false;

	// [rc4l] Its own buffer, rebuilt each frame, since GL clears the shared dynamic stream when it re-enters its scene builder for the skybox portal, between the walk that produces these and the draw.
	static TArray<SceneVertex> sv, sorted;
	int meshVerts = 0;
	GatherSkySurfaces(sv, &meshVerts);
	int runFirst[kMaxSkyPortalViews] = { 0 }, runCount[kMaxSkyPortalViews] = { (int)sv.Size() };
	if (s.count > 1) SortSkySurfaces(s, sv, meshVerts, sorted, runFirst, runCount);
	const TArray<SceneVertex> &draw = s.count > 1 ? sorted : sv;
	if (!BindScreenSurfaces(ctx, g_skySurfVB, g_skySurfVBCapacity, draw, g_skySurfPSO, "fua sky surface VB")) return false;
	for (int p = 0; p < s.count; p++)
		if (runCount[p] > 0) DrawScreenSurfaceRun(ctx, s.views[s.slots[p]].surfSRB, (unsigned)runFirst[p], (unsigned)runCount[p]);
	return true;
}

bool SkyPortalActive() { return g_skySet >= 0; }

void ReleaseSkyPortal()
{
	ReleaseSkyPortalSets();
	g_skyPortalPSO.Release();
	g_skySurfPSO.Release();
	g_skyPortalW = g_skyPortalH = 0;
	g_skyOccluderSRB.Release();
	g_skyOccluderPSO.Release();
}

}} // namespace zx::hwrender
