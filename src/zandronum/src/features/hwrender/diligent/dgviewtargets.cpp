// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Views drawn into pooled targets at the window's size and painted onto surfaces from them: reflective floors and ceilings, and stacked sectors.

#include "features/hwrender/diligent/dgscene_internal.h"

namespace zx { namespace hwrender {

// [rc4l] The pipeline that paints a stacked plane from its view.
static Diligent::RefCntAutoPtr<Diligent::IPipelineState> g_stackSurfPSO;
static Diligent::RefCntAutoPtr<Diligent::IBuffer> g_stackSurfVB;
static unsigned int g_stackSurfVBCapacity = 0;

// [rc4l] The world from another eye, at the window's size, and the binding that paints a surface from it: a reflective plane's reflection, a stacked view.
struct ViewTarget
{
	Diligent::RefCntAutoPtr<Diligent::ITexture> color;
	Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> srb;
	int w, h;
	ViewTarget() : w(0), h(0) {}
	void Release() { srb.Release(); color.Release(); w = h = 0; }
};

// [rc4l] The depth every view target is rendered with, one view at a time, since a view's picture is all that outlives its render.
static Diligent::RefCntAutoPtr<Diligent::ITexture> g_viewDepth;
// [rc4l] And the normals their G-buffer writes and their decal pass reads, at the frame's size like every view but a camera's.
static Diligent::RefCntAutoPtr<Diligent::ITexture> g_viewNormal;

Diligent::ITexture *FrameViewNormal()
{
	const int w = FrameWidth(), h = FrameHeight();
	if (g_viewNormal && (int)g_viewNormal->GetDesc().Width == w && (int)g_viewNormal->GetDesc().Height == h) return g_viewNormal;
	if (!CreateNormalTarget(w, h, "fua view", g_viewNormal)) return NULL;
	return g_viewNormal;
}

// [rc4l] Makes a target's picture at the window's size, and its binding on pso's texture variable, whenever it has none at that size.
static bool EnsureViewTarget(ViewTarget &t, Diligent::IPipelineState *pso, const char *var, const char *name)
{
	auto *dev = GetDevice();
	auto *swap = GetSwapChain();
	if (!dev || !swap || !pso) return false;
	const int w = FrameWidth(), h = FrameHeight();
	if (t.color && t.srb && t.w == w && t.h == h) return true;
	t.Release();
	if (!CreateColorTarget(w, h, name, t.color, SceneColorFormat()) ||
		!CreatePictureBinding(pso, var, t.color, t.srb)) return false;
	t.w = w; t.h = h;
	return true;
}

// [rc4l] Every target of a pool made at the window's size at once, the pool `size` long, so no view in sight waits on one being made; false when one cannot be.
static bool FitViewPool(TArray<ViewTarget> &pool, unsigned size, Diligent::IPipelineState *pso, const char *var, const char *name)
{
	if (pool.Size() != size) pool.Resize(size);
	for (unsigned k = 0; k < size; k++)
		if (!EnsureViewTarget(pool[k], pso, var, name)) return false;
	return true;
}

// [rc4l] The shared view depth at a target's size, made when it has none at that size.
static Diligent::ITexture *ViewDepth(const ViewTarget &t)
{
	if (g_viewDepth)
	{
		const auto &d = g_viewDepth->GetDesc();
		if ((int)d.Width == t.w && (int)d.Height == t.h) return g_viewDepth;
	}
	if (!CreateDepthTarget(t.w, t.h, "fua view", g_viewDepth)) return NULL;
	return g_viewDepth;
}

// [rc4l] The world into a target, from the eye now in viewx/viewy/viewz/viewpitch and through g_pass.clipPlane.
// [Doruk-Aksoy] Only the texels `shown`, or all of them when that is none.
static void RenderWorldInto(Diligent::IDeviceContext *ctx, ViewTarget &t, const MirrorPictureRect &shown)
{
	Diligent::ITexture *depth = ViewDepth(t);
	if (depth == NULL) return;
	BuildMVP(g_mvp);
	// [rc4l] A stacked view's other skies from its own walk's, a plane mirror's from the player's and the mirrors'.
	RenderViewSkyLooks(ctx, false, g_pass.stackSlot, g_pass.stackSlot < 0, t.w, t.h);
	const float clear[4] = { 0.05f, 0.06f, 0.09f, 1.0f };
	PassTargets targets = ViewPassTargets(t.color, depth, FrameViewNormal(), true);
	targets.shown = shown;
	BeginPassTargets(ctx, targets, clear);
	DrawWorld(ctx);
	ForgetViewSkyLooks();
}

// [rc4l] A rendered target changes hands here, outside the frame's render pass, for the reason RenderSkyPortal gives.
static void HandOverViewTarget(Diligent::IDeviceContext *ctx, ViewTarget &t)
{
	Diligent::StateTransitionDesc barrier(t.color, Diligent::RESOURCE_STATE_UNKNOWN,
		Diligent::RESOURCE_STATE_SHADER_RESOURCE, Diligent::STATE_TRANSITION_FLAG_UPDATE_STATE);
	ctx->TransitionResourceStates(1, &barrier);
}

// [rc4l] Reflective floors and ceilings as GL's GLPlaneMirrorPortal draws them: each visible plane gets the world rendered from the mirrored eye into a slot before the frame, and the world pass paints its pieces from that picture, flipped, under the translucent floor (decisions in planemirror_compute).
// [rc4l] One target per distinct reflective plane the level has now, as GL has no limit, all made before any comes into view.
static TArray<ViewTarget> g_pm;
static Diligent::RefCntAutoPtr<Diligent::IPipelineState> g_pmPSO;
// [Doruk-Aksoy] The planes in depth only (DrawPlaneMirrorDepth).
static Diligent::RefCntAutoPtr<Diligent::IPipelineState> g_pmDepthPSO;
static Diligent::RefCntAutoPtr<Diligent::IShaderResourceBinding> g_pmDepthSRB;
// [rc4l] Reflections rendered this frame.
static int g_pmUsed = 0;

// [Doruk-Aksoy] The level's reflection targets and their bindings, the pipeline kept for the next level.
void ReleasePlaneMirrorTargets()
{
	g_pm.Clear();
	g_viewDepth.Release();
	g_viewNormal.Release();
	g_pmUsed = 0;
}

void ReleasePlaneMirrors()
{
	ReleasePlaneMirrorTargets();
	g_pmPSO.Release();
	g_pmDepthSRB.Release();
	g_pmDepthPSO.Release();
}

// [rc4l] The plane-mirror pipeline, and a target for each of the level's `planes` reflective planes.
static bool EnsurePlaneMirrorResources(int planes)
{
	auto *dev = GetDevice();
	auto *swap = GetSwapChain();
	if (!dev || !swap || !g_cb) return false;
	const auto &sd = swap->GetDesc();
	if (!g_pmPSO)
	{
		static const char *kPlaneMirrorVS =
			"#version 450\n"
			"layout(location = 0) in vec3 aPos;\n"
			"layout(location = 1) in vec2 aUV;\n"
			"layout(location = 2) in float aPiece;\n"
			FUA_CONSTANTS_GLSL
			"void main() { gl_Position = uMVP * vec4(aPos, 1.0); }\n";
		// [rc4l] The mirrored eye sees the reflection upright, so the plane samples it upside down at its own screen position.
		static const char *kPlaneMirrorPS =
			"#version 450\n"
			"layout(binding = 1) uniform texture2D uReflection; uniform sampler uReflection_sampler;\n"
			"layout(location = 0) out vec4 outColor;\n"
			"void main() {\n"
			"    ivec2 size = textureSize(sampler2D(uReflection, uReflection_sampler), 0);\n"
			"    ivec2 p = ivec2(gl_FragCoord.xy);\n"
			"    outColor = vec4(texelFetch(sampler2D(uReflection, uReflection_sampler), ivec2(p.x, size.y - 1 - p.y), 0).rgb, 1.0);\n"
			"}\n";
		Diligent::RefCntAutoPtr<Diligent::IShader> vs, ps;
		vs = CompileShader(Diligent::SHADER_TYPE_VERTEX, "fua plane mirror VS", kPlaneMirrorVS);
		ps = CompileShader(Diligent::SHADER_TYPE_PIXEL, "fua plane mirror PS", kPlaneMirrorPS);
		if (!vs || !ps) return false;
		static Diligent::ShaderResourceVariableDesc vars[] = {
			{ Diligent::SHADER_TYPE_VERTEX, "Constants", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC },
			{ Diligent::SHADER_TYPE_PIXEL, "uReflection", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
		};
		Diligent::LayoutElement elems[] = {
			Diligent::LayoutElement{0, 0, 3, Diligent::VT_FLOAT32, false},
			Diligent::LayoutElement{1, 0, 2, Diligent::VT_FLOAT32, false},
			Diligent::LayoutElement{2, 0, 1, Diligent::VT_FLOAT32, false},
		};
		Diligent::GraphicsPipelineStateCreateInfo pci;
		pci.PSODesc.Name = "fua plane mirror PSO";
		pci.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;
		ClampDepthLikeGL(pci.GraphicsPipeline);
		pci.GraphicsPipeline.NumRenderTargets = 1;
		pci.GraphicsPipeline.RTVFormats[0] = SceneColorFormat();
		pci.GraphicsPipeline.DSVFormat = sd.DepthBufferFormat;
		pci.GraphicsPipeline.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
		pci.GraphicsPipeline.RasterizerDesc.CullMode = Diligent::CULL_MODE_NONE;
		// [rc4l] Tested so nearer walls hide it, never written, so the translucent floor drawn over it still passes on the same plane.
		pci.GraphicsPipeline.DepthStencilDesc.DepthEnable = true;
		pci.GraphicsPipeline.DepthStencilDesc.DepthWriteEnable = false;
		pci.GraphicsPipeline.DepthStencilDesc.DepthFunc = Diligent::COMPARISON_FUNC_LESS_EQUAL;
		pci.GraphicsPipeline.InputLayout.LayoutElements = elems;
		pci.GraphicsPipeline.InputLayout.NumElements = 3;
		pci.PSODesc.ResourceLayout.Variables = vars;
		pci.PSODesc.ResourceLayout.NumVariables = 2;
		// [rc4l] A combined image sampler needs a sampler in its descriptor even though texelFetch never uses it; without one the driver faults writing the binding.
		Diligent::SamplerDesc samp;
		samp.MinFilter = samp.MagFilter = Diligent::FILTER_TYPE_POINT;
		samp.MipFilter = Diligent::FILTER_TYPE_POINT;
		samp.AddressU = samp.AddressV = Diligent::TEXTURE_ADDRESS_CLAMP;
		Diligent::ImmutableSamplerDesc samplers[] = { { Diligent::SHADER_TYPE_PIXEL, "uReflection", samp } };
		pci.PSODesc.ResourceLayout.ImmutableSamplers = samplers;
		pci.PSODesc.ResourceLayout.NumImmutableSamplers = 1;
		pci.pVS = vs;
		pci.pPS = ps;
		CreatePipeline(pci, &g_pmPSO);
		if (!g_pmPSO) return false;
		BindSceneConstants(g_pmPSO);
	}
	if (!g_pmDepthPSO)
	{
		g_pmDepthPSO = CreateScreenSurfacePSO("fua plane mirror depth", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC, true, 1, true);
		if (g_pmDepthPSO) g_pmDepthPSO->CreateShaderResourceBinding(&g_pmDepthSRB, true);
	}
	return FitViewPool(g_pm, (unsigned)planes, g_pmPSO, "uReflection", "fua plane mirror");
}

// [rc4l] Before the frame: pick the reflective planes the eye faces and can see, and render each one's reflection.
void RenderPlaneMirrors(Diligent::IDeviceContext *ctx)
{
	g_pmUsed = 0;
	for (unsigned i = 0; i < g_scene.blendBatches.Size(); i++) g_scene.batches[g_scene.blendBatches[i]].mirrorSlot = -1;
	if (!fua_dg_planemirrors || sectors == NULL || !g_scene.vb) return;

	float mvp[16];
	BuildMVP(mvp);
	const float vz = FIXED2FLOAT(viewz);
	// [rc4l] Every reflective plane the level has now, and of those the ones the eye faces and can see, each the slot it is rendered into.
	static TArray<zx::hwrender::MirrorPlane> planes, slots;
	planes.Resize(g_scene.blendBatches.Size());
	slots.Resize(g_scene.blendBatches.Size());
	// [Doruk-Aksoy] And the texels of each slot's picture its pieces read.
	static std::vector<MirrorPictureRect> shown;
	shown.assign(g_scene.blendBatches.Size(), { 0, 0, 0, 0 });
	int planeCount = 0;
	const int maxSlots = (int)planes.Size();
	for (unsigned i = 0; i < g_scene.blendBatches.Size(); i++)
	{
		SceneBatch &b = g_scene.batches[g_scene.blendBatches[i]];
		if (b.mirrorSector < 0 || b.mirrorSector >= numsectors || b.count == 0) continue;
		const sector_t &s = sectors[b.mirrorSector];
		zx::hwrender::MirrorPlane p;
		p.ceiling = b.mirrorCeiling;
		p.z = FIXED2FLOAT((b.mirrorCeiling ? s.rc.ceilingplane : s.rc.floorplane).ZatPoint(viewx, viewy));
		zx::hwrender::ComputePlaneMirrorSlot(&planes[0], planeCount, maxSlots, p);
		if (!zx::hwrender::ComputePlaneMirrorFaces(b.mirrorCeiling, p.z, vz)) continue;
		const float mn[3] = { b.minX, b.minY, b.minZ }, mx[3] = { b.maxX, b.maxY, b.maxZ };
		if (!zx::hwrender::ComputeBoxMayBeVisible(mvp, mn, mx)) continue;
		b.mirrorSlot = zx::hwrender::ComputePlaneMirrorSlot(&slots[0], g_pmUsed, maxSlots, p);
		if (b.mirrorSlot >= 0) shown[b.mirrorSlot] = ComputePlaneMirrorRect(mvp, mn, mx, SceneWidth(), SceneHeight(), FrameWidth(), FrameHeight(), shown[b.mirrorSlot]);
	}
	if (planeCount == 0) return;
	if (!EnsurePlaneMirrorResources(planeCount)) { g_pmUsed = 0; return; }
	if (g_pmUsed == 0) return;

	const fixed_t sz = viewz;
	const int sp = viewpitch;
	float savedMVP[16];
	for (int k = 0; k < 16; k++) savedMVP[k] = g_mvp[k];
	// [Doruk-Aksoy] The view fog's centre mirrored in each plane as the eye is.
	const FogCentreKeep keepFog;
	for (int k = 0; k < g_pmUsed; k++)
	{
		g_pass.fogCentre[2] = zx::hwrender::ComputePlaneMirrorEyeZ(slots[k].z, (float)keepFog.was[2]);
		viewz = FLOAT2FIXED(zx::hwrender::ComputePlaneMirrorEyeZ(slots[k].z, vz));
		viewpitch = -sp;
		zx::hwrender::ComputePlaneMirrorClip(slots[k].ceiling, slots[k].z, g_pass.clipPlane);
		RenderWorldInto(ctx, g_pm[k], shown[k]);
	}
	viewz = sz;
	viewpitch = sp;
	for (int k = 0; k < 16; k++) g_mvp[k] = savedMVP[k];
	g_pass.clipPlane[0] = g_pass.clipPlane[1] = g_pass.clipPlane[2] = g_pass.clipPlane[3] = 0.f;
	for (int k = 0; k < g_pmUsed; k++) HandOverViewTarget(ctx, g_pm[k]);
}

// [rc4l] In the player's view, before the translucent pass: each reflective piece painted from its plane's reflection.
void DrawPlaneMirrorSurfaces(Diligent::IDeviceContext *ctx)
{
	if (!g_pass.mainView || g_pmUsed == 0 || !g_pmPSO || !g_scene.vb) return;
	Diligent::IBuffer *vbs[] = { g_scene.vb };
	const Diligent::Uint64 offsets[] = { 0 };
	ctx->SetVertexBuffers(0, 1, vbs, offsets, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION,
		Diligent::SET_VERTEX_BUFFERS_FLAG_RESET);
	ctx->SetPipelineState(g_pmPSO);
	int bound = -1;
	for (unsigned i = 0; i < g_scene.blendBatches.Size(); i++)
	{
		const SceneBatch &b = g_scene.batches[g_scene.blendBatches[i]];
		if (b.mirrorSlot < 0 || b.mirrorSlot >= g_pmUsed || b.mirrorSlot >= (int)g_pm.Size() || !g_pm[b.mirrorSlot].srb) continue;
		if (b.mirrorSlot != bound)
		{
			ctx->CommitShaderResources(g_pm[b.mirrorSlot].srb, Diligent::RESOURCE_STATE_TRANSITION_MODE_VERIFY);
			bound = b.mirrorSlot;
		}
		Diligent::DrawAttribs d;
		d.NumVertices = b.count;
		d.StartVertexLocation = b.first;
		ctx->Draw(d);
	}
}

// [Doruk-Aksoy] uzdoom@62afe5f0 hw_portal.cpp RemoveStencil: a reflective plane's depth is there before anything translucent, so it hides a sprite's foot sunk in it, in a reflection's pass too; a stacked view, which leaves pieces out, takes none.
void DrawPlaneMirrorDepth(Diligent::IDeviceContext *ctx)
{
	if (!fua_dg_planemirrors || g_pass.stackSlot >= 0 || !g_pmDepthSRB || !g_scene.vb) return;
	const float vz = FIXED2FLOAT(viewz);
	bool bound = false;
	for (unsigned i = 0; i < g_scene.blendBatches.Size(); i++)
	{
		const SceneBatch &b = g_scene.batches[g_scene.blendBatches[i]];
		if (b.mirrorSector < 0 || b.mirrorSector >= numsectors || b.count == 0) continue;
		const sector_t &s = sectors[b.mirrorSector];
		if (!zx::hwrender::ComputePlaneMirrorFaces(b.mirrorCeiling, FIXED2FLOAT((b.mirrorCeiling ? s.rc.ceilingplane : s.rc.floorplane).ZatPoint(viewx, viewy)), vz)) continue;
		if (!bound)
		{
			Diligent::IBuffer *vbs[] = { g_scene.vb };
			const Diligent::Uint64 offsets[] = { 0 };
			ctx->SetVertexBuffers(0, 1, vbs, offsets, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION, Diligent::SET_VERTEX_BUFFERS_FLAG_RESET);
			ctx->SetPipelineState(g_pmDepthPSO);
			bound = true;
		}
		DrawScreenSurfaceRun(ctx, g_pmDepthSRB, b.first, b.count);
	}
}

// [rc4l] Stacked sectors as GL's GLSectorStackPortal draws them: each view the player's walk saw is the world from the eye moved by its portal, clipped at its planes, and the planes are painted from that picture.
// [rc4l] One target per stacked view the level can show (StackViewCapacity), all made before any comes into view.
// [Doruk-Aksoy] Taken as views need them (g_stackPictureOf, by slot) and given back past g_stackPicturesHeld, so reflections share a few rather than hold one each.
static TArray<ViewTarget> g_stack;
static TArray<int> g_stackPictureOf;
static int g_stackPicturesHeld = 0;
static int g_stackDrawn = 0;   // [rc4l] Views rendered this frame.

// [Doruk-Aksoy] The level's stacked view targets and their bindings, the pipeline kept for the next level.
void ReleaseStackPortalTargets()
{
	g_stack.Clear();
	g_viewDepth.Release();
	g_viewNormal.Release();
	g_stackDrawn = 0;
	g_scene.stackVisReady = false;
}

void ReleaseStackPortals()
{
	ReleaseStackPortalTargets();
	g_stackSurfPSO.Release();
}

// [rc4l] What GL's walks drew this frame and the player's sky holes, uploaded before any pass, outside the frame's render pass, since the stacked views and the main pass both read them.
void UploadWalkVisibility(Diligent::IDeviceContext *ctx)
{
	int visWords = 0;
	const unsigned int *visBits = zx::levelmesh::StackVisibility(visWords);
	g_scene.stackVisReady = visBits != NULL && g_scene.stackVisBuf && (unsigned int)visWords <= g_scene.stackVisCapacity;
	if (g_scene.stackVisReady)
		UpdateBufferInPages(ctx, g_scene.stackVisBuf, 0, (size_t)visWords * sizeof(unsigned int), visBits);
	int holes = 0;
	const float *hole = zx::levelmesh::SkyHoles(holes);
	g_scene.skyHoleCount = (g_scene.stackVisReady && hole != NULL && g_scene.skyHoleBuf) ? holes : 0;
	if (g_scene.skyHoleCount > 0)
		UpdateBufferInPages(ctx, g_scene.skyHoleBuf, 0, (size_t)g_scene.skyHoleCount * zx::levelmesh::kSkyHoleFloats * sizeof(float), hole);
}

// [Doruk-Aksoy] At least `used` pictures ready, and one a portal whatever is in sight.
static bool FitStackPictures(int used)
{
	const int wanted = zx::levelmesh::ComputeStackPicturesWanted(zx::levelmesh::StackViewPortals(), used, (int)g_stack.Size());
	return FitViewPool(g_stack, (unsigned)wanted, g_stackSurfPSO, "uSky", "fua stacked view");
}

void BeginStackFrame()
{
	g_stackDrawn = g_stackPicturesHeld = 0;
	const int capacity = zx::levelmesh::StackViewCapacity();
	if (!fua_dg_stackportals || capacity <= 0 || !g_scene.vb || !g_cb) return;
	if (!g_stackSurfPSO)
		g_stackSurfPSO = CreateScreenSurfacePSO("fua stack surface", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE);
	if (!g_stackSurfPSO) return;
	const int n = zx::levelmesh::StackViewCount() < capacity ? zx::levelmesh::StackViewCount() : capacity;
	if (!FitStackPictures(0) || n <= 0) return;
	g_stackDrawn = n;
	g_stackPictureOf.Resize(n);
	for (int k = 0; k < n; k++) g_stackPictureOf[k] = -1;
}

StackPictureScope::StackPictureScope() : outer(g_stackPicturesHeld) {}
StackPictureScope::~StackPictureScope() { g_stackPicturesHeld = outer; }

// [rc4l] Before the frame and after the sky's picture, which each view paints behind its own world.
void RenderStackViews(Diligent::IDeviceContext *ctx, int view, bool inSkybox, const MirrorPictureRect &shown)
{
	if (view == zx::levelmesh::kNoMirrorView) return;
	const fixed_t sx = viewx, sy = viewy;
	float savedMVP[16];
	for (int k = 0; k < 16; k++) savedMVP[k] = g_mvp[k];
	// [Doruk-Aksoy] The view fog's centre moved through each portal as the eye is.
	const FogCentreKeep keepFog;
	// [Doruk-Aksoy] Last first, since a view seen through another takes a later slot and its picture is painted in that one's pass.
	g_pass.stackView = view;
	g_pass.stackInSkybox = inSkybox;
	for (int k = g_stackDrawn; k-- > 0; )
	{
		const zx::levelmesh::StackViewInfo v = zx::levelmesh::StackView(k);
		if (v.view != view || !FitStackPictures(g_stackPicturesHeld + 1)) continue;
		const int picture = g_stackPictureOf[k] = g_stackPicturesHeld++;
		// [rc4l] No clip plane: GL's stacked walk clips nothing, and the cull already keeps to what it drew.
		viewx = sx + FLOAT2FIXED(v.dx);
		viewy = sy + FLOAT2FIXED(v.dy);
		g_pass.fogCentre[0] = keepFog.was[0] + v.dx;
		g_pass.fogCentre[1] = keepFog.was[1] + v.dy;
		g_pass.stackSlot = k;
		RenderWorldInto(ctx, g_stack[picture], shown);
		// [Doruk-Aksoy] Readable before the pass of the view it is seen through, its target unbound first.
		ctx->SetRenderTargets(0, NULL, NULL, Diligent::RESOURCE_STATE_TRANSITION_MODE_NONE);
		HandOverViewTarget(ctx, g_stack[picture]);
	}
	g_pass.stackSlot = -1;
	g_pass.stackView = zx::levelmesh::kNoMirrorView;
	g_pass.stackInSkybox = false;
	viewx = sx; viewy = sy;
	for (int k = 0; k < 16; k++) g_mvp[k] = savedMVP[k];
}

// [rc4l] In the player's view, with the sky: each stacked plane painted from its view's picture, and depth-written so nothing behind it shows through.
// [Doruk-Aksoy] And in a stacked view's pass, the stacked planes seen through it, and in a mirror's or a skybox's, those standing in it.
void DrawStackSurfaces(Diligent::IDeviceContext *ctx)
{
	const int passView = g_pass.mainView ? -1 : g_pass.stackView;
	if (passView == zx::levelmesh::kNoMirrorView || g_stackDrawn == 0 || !g_stackSurfPSO) return;
	static TArray<SceneVertex> sv;
	static TArray<unsigned int> first, count;
	first.Resize(g_stackDrawn);
	count.Resize(g_stackDrawn);
	sv.Clear();
	for (int k = 0; k < g_stackDrawn; k++)
	{
		int n = 0;
		first[k] = sv.Size();
		count[k] = 0;
		const zx::levelmesh::StackViewInfo v = zx::levelmesh::StackView(k);
		if (g_stackPictureOf[k] < 0 || !zx::levelmesh::ComputeStackPaintedInPass(v.view, v.parent, passView, g_pass.stackSlot)) continue;
		const zx::levelmesh::MeshVertex *src = zx::levelmesh::StackViewVertices(k, n);
		for (int i = 0; i < n; i++) sv.Push(ToSceneVertex(src[i], 0));
		// [rc4l] And the cap GL closes the stack's stencil with, so every unblocked ray past the plane sees the view, not only those through it.
		for (int c = 0; c < 6; c++)
		{
			float x, y, z;
			zx::levelmesh::ComputeStackCapCorner(v.ceiling, c, x, y, z);
			zx::levelmesh::MeshVertex fv;
			fv.Set(x, z, y, 0.f, 0.f);
			sv.Push(ToSceneVertex(fv, 0));
		}
		count[k] = sv.Size() - first[k];
	}
	if (sv.Size() == 0 || !BindScreenSurfaces(ctx, g_stackSurfVB, g_stackSurfVBCapacity, sv, g_stackSurfPSO, "fua stack surface VB")) return;
	for (int k = 0; k < g_stackDrawn; k++)
		if (count[k] != 0 && g_stack[g_stackPictureOf[k]].srb) DrawScreenSurfaceRun(ctx, g_stack[g_stackPictureOf[k]].srb, first[k], count[k]);
}

}} // namespace zx::hwrender
