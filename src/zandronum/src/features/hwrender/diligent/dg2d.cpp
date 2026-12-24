// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The 2D pass: the status bar, weapon, messages, menus and console, drawn over the world from the quads hud2d captured.


#include "MapHelper.hpp"
#include "RefCntAutoPtr.hpp"

#include "features/hwrender/diligent/dgshared.h"
#include "features/hwrender/diligent/dgreport.h"   // [Doruk-Aksoy] DgReport
#include "features/draw2d/record.h"
#include "features/hwrender/computation/sceneconstants_compute.h"   // [rc4l] ComputeFixedColormapConstants
#include "features/hwrender/computation/warp_compute.h"   // [rc4l] ComputeWarpTimer, the fuzz clock
#include "features/rendersettings/rendersettings.h"   // [rc4l] gl_frameMS, the frame's clock
#include "features/viewsetup/viewsetup.h"   // [rc4l] FixedColormapShadeFor
#include "features/materials/materials.h"   // [Doruk-Aksoy] a quad's GLDEFS shader and its speed
#include "features/postprocess/postprocess.h"   // [Doruk-Aksoy] the texture shaders' fua_Uniform values
#include "features/hwshaders/computation/hwshader_compute.h"   // [Doruk-Aksoy] kTextureUniformSlots
#include "features/hwrender/computation/drawrun_compute.h"   // [Doruk-Aksoy] quads in one state drawn at once
#include <cstddef>
#include <deque>
#include "stats.h"   // [Doruk-Aksoy] cycle_t, the 2D prewarm's clock
#include <map>
#include "features/hwshaders/hwshaders.h"   // [Doruk-Aksoy] UserShaderCount
#include "features/hwrender/computation/worldpipelines_compute.h"   // [Doruk-Aksoy] ComputeUser2DPrewarm
#include "v_video.h"
#include "tarray.h"
#include "c_cvars.h"
#include "features/telemetry/telemetry.h"


namespace zx { namespace hwrender {

// ---------------------------------------------------------------------------
// 2D / HUD
// ---------------------------------------------------------------------------
//
// [rc4l] The status bar, weapon, messages, menus and console, from the quad list features/hwrender
// captured off the engine's own 2D path (see hud2d.h). Its own pipeline because 2D is a different
// problem from 3D: orthographic, no depth at all, painter's order, and blended throughout.
//
// Submission order is draw order and must not be reordered -- no material batching here. A 2D layer
// sorted by texture would put the status bar behind the world and the console behind the menu.
// [rc4l] fixedCm is 1 for a weapon layer, which takes the view's fixed colormap, and fuzz its fuzz shader (fuzz_compute's kFuzz*).
// [Doruk-Aksoy] speed is the GLDEFS shader's, which its timer runs at.
struct Vertex2D { float x, y, u, v, r, g, b, a, texMode, fixedCm, fuzz, tint[4], tintRange[3], speed; };

// [rc4l] The 2D constant block both stages read: the screen's reciprocal size and the fuzz clock in seconds (z), then the weapon's fixed colormap as the scene block carries it.
// [Doruk-Aksoy] Then the texture shaders' fua_Uniform values, as the scene's block has them.
#define FUA_SCREEN2D_GLSL "layout(binding = 0) uniform Screen { vec4 uInvScreen; vec4 uFixedColormap; vec4 uFixedRange; " FUA_TEX_UNIFORMS_GLSL " };\n"
enum { kScreen2DFloats = 12 };

// [rc4l] One 2D pipeline per blend mode: 0 alpha, 1 additive, 2 multiply.
//
// There used to be one, always alpha, and Quad2D::blend was recorded and then ignored -- so additive
// 2D drew as ordinary alpha. Multiply is what a fixed colormap needs (invulnerability tints the
// screen by multiplying it), and neither can be faked with the alpha state.
// [Doruk-Aksoy] Each in two formats: the frame's (slot 0), and the 16-bit scene's (slot 1) for the weapon drawn under the scene's post-process shaders.
static Diligent::RefCntAutoPtr<Diligent::IPipelineState> g_pso2D[2][3];
// [rc4l] A polygon's triangles, alpha-blended with the texture repeating, as FillSimplePoly samples a flat.
static Diligent::RefCntAutoPtr<Diligent::IPipelineState> g_pso2DWrap[2];
// [Doruk-Aksoy] Each GLDEFS shader's twin of a 2D pipeline (0 to 2 by blend, 3 the polygons'), started the first time a quad draws with it, empty for one that could not be made.
static UserPipelineTable g_user2D[2];
// [Doruk-Aksoy] The twins Queue2DUserPipelines queued, by slot, started a few at a time by Step2DPrewarm.
static std::deque<std::pair<int, int>> g_user2DQueued[2];
static Diligent::RefCntAutoPtr<Diligent::IBuffer>        g_vb2D;
static Diligent::RefCntAutoPtr<Diligent::IBuffer>        g_cb2D;
static unsigned int g_vb2DCapacity = 0;
static int g_draws2D = 0, g_quads2D = 0;

// [Doruk-Aksoy] Off draws each quad on its own again, for an A/B against quads in one state drawn at once (ComputeDrawRunAppend).
CVAR(Bool, fua_dg_merge2d, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

static const char *k2DVS =
	"#version 450\n"
	"layout(location = 0) in vec2 aPos;\n"
	"layout(location = 1) in vec2 aUV;\n"
	"layout(location = 2) in vec4 aColor;\n"
	"layout(location = 3) in float aTexMode;\n"
	"layout(location = 4) in float aFixed;\n"
	"layout(location = 5) in float aFuzz;\n"
	"layout(location = 6) in vec4 aTint;\n"
	"layout(location = 7) in vec3 aTintRange;\n"
	"layout(location = 8) in float aSpeed;\n"
	FUA_SCREEN2D_GLSL
	"layout(location = 0) out vec2 vUV;\n"
	"layout(location = 1) out vec4 vColor;\n"
	"layout(location = 2) flat out int vTexMode;\n"
	"layout(location = 3) flat out float vFixed;\n"
	"layout(location = 4) flat out float vFuzz;\n"
	"layout(location = 5) flat out vec4 vTint;\n"
	"layout(location = 6) flat out vec3 vTintRange;\n"
	"layout(location = 7) flat out float vSpeed;\n"
	"void main() {\n"
	// Engine 2D space is ortho(0, W, H, 0): origin top-left, Y down. The Y is INVERTED here rather
	// than passed through, because Diligent's Vulkan backend renders with a negative-height viewport
	// so that GL- and D3D-style projections both come out upright -- which means the shader has to
	// hand it GL-style NDC (+1 at the top). Passing Vulkan-native NDC put the status bar along the
	// top of the screen, mirrored.
	"    vec2 ndc = vec2(aPos.x * uInvScreen.x * 2.0 - 1.0, 1.0 - aPos.y * uInvScreen.y * 2.0);\n"
	"    gl_Position = vec4(ndc, 0.0, 1.0);\n"
	"    vUV = aUV;\n"
	"    vColor = aColor;\n"
	"    vTexMode = int(aTexMode);\n"
	"    vFixed = aFixed;\n"
	"    vFuzz = aFuzz;\n"
	"    vTint = aTint;\n"
	"    vTintRange = aTintRange;\n"
	"    vSpeed = aSpeed;\n"
	"}\n";

// [rc4l] The texture modes from gl_interface.h's TexMode, transcribed from getTexel() in main.fp.
//
// TM_MASK is the one that matters: coloured text is drawn with the glyph as a pure coverage MASK and
// the vertex colour supplying RGB. Multiplying by the texel instead -- which is what a naive
// `t * vColor` does -- renders every font muddy and dark, and it looks like a palette problem rather
// than a texture-mode one. The mode is captured per quad off the render state.
static const char *k2DPS =
	"#version 450\n"
	"layout(location = 0) in vec2 vUV;\n"
	"layout(location = 1) in vec4 vColor;\n"
	"layout(location = 2) flat in int vTexMode;\n"
	"layout(location = 3) flat in float vFixed;\n"
	"layout(location = 4) flat in float vFuzz;\n"
	"layout(location = 5) flat in vec4 vTint;\n"
	"layout(location = 6) flat in vec3 vTintRange;\n"
	"layout(location = 7) flat in float vSpeed;\n"
	FUA_SCREEN2D_GLSL
	FUA_FIXED_COLORMAP_GLSL
	FUA_FUZZ_GLSL
	FUA_DAMAGE_TINT_GLSL
	"layout(binding = 1) uniform texture2D uTex; uniform sampler uTex_sampler;\n"
	/* [Doruk-Aksoy] The quad's GLDEFS Texture lines (MaterialLayer kLayerCustom up), bound per material in every 2D shader, so a GLDEFS program takes the plain one's bindings. */
	"layout(binding = 2) uniform texture2D uExtra0; uniform sampler uExtra0_sampler;\n"
	"layout(binding = 3) uniform texture2D uExtra1; uniform sampler uExtra1_sampler;\n"
	"layout(binding = 4) uniform texture2D uExtra2; uniform sampler uExtra2_sampler;\n"
	"layout(binding = 5) uniform texture2D uExtra3; uniform sampler uExtra3_sampler;\n"
	"layout(binding = 6) uniform texture2D uExtra4; uniform sampler uExtra4_sampler;\n"
	"layout(binding = 7) uniform texture2D uExtra5; uniform sampler uExtra5_sampler;\n"
	"layout(binding = 8) uniform texture2D uExtra6; uniform sampler uExtra6_sampler;\n"
	"layout(binding = 9) uniform texture2D uExtra7; uniform sampler uExtra7_sampler;\n"
	"layout(location = 0) out vec4 outColor;\n"
	/* [Doruk-Aksoy] Every extra read where no texture mode reaches (vTexMode is 0 to 5), so no compiler drops one and a plain 2D pipeline takes them all. */
	/* [Doruk-Aksoy] First of every function, as each program's resources are numbered in the order its functions first read them, and Direct3D's pipelines match only in the same order. */
	"vec4 fuaExtrasRead(vec2 uv) { return texture(sampler2D(uExtra0, uExtra0_sampler), uv) + texture(sampler2D(uExtra1, uExtra1_sampler), uv) + texture(sampler2D(uExtra2, uExtra2_sampler), uv) + texture(sampler2D(uExtra3, uExtra3_sampler), uv) + texture(sampler2D(uExtra4, uExtra4_sampler), uv) + texture(sampler2D(uExtra5, uExtra5_sampler), uv) + texture(sampler2D(uExtra6, uExtra6_sampler), uv) + texture(sampler2D(uExtra7, uExtra7_sampler), uv); }\n"
	"vec4 fua2DRaw(vec2 uv) { return texture(sampler2D(uTex, uTex_sampler), uv); }\n"
	/* [Doruk-Aksoy] What a GLDEFS program reads beside its texel: a custom layer (black past them), and no brightmap, normal or specular settings, as a 2D draw lights nothing. */
	"#ifdef FUA_USER_SHADER\n"
	FUA_MATERIAL_STRUCT_GLSL
	"vec4 fuaLayerTexel(int layer, vec2 uv) {\n"
	"    switch (layer) {\n"
	"    case 8: return texture(sampler2D(uExtra0, uExtra0_sampler), uv);\n"
	"    case 9: return texture(sampler2D(uExtra1, uExtra1_sampler), uv);\n"
	"    case 10: return texture(sampler2D(uExtra2, uExtra2_sampler), uv);\n"
	"    case 11: return texture(sampler2D(uExtra3, uExtra3_sampler), uv);\n"
	"    case 12: return texture(sampler2D(uExtra4, uExtra4_sampler), uv);\n"
	"    case 13: return texture(sampler2D(uExtra5, uExtra5_sampler), uv);\n"
	"    case 14: return texture(sampler2D(uExtra6, uExtra6_sampler), uv);\n"
	"    case 15: return texture(sampler2D(uExtra7, uExtra7_sampler), uv);\n"
	"    default: return vec4(0.0);\n"
	"    }\n"
	"}\n"
	"bool fuaHasLayer(int layer) { return layer >= 8; }\n"
	/* [Doruk-Aksoy] No actor draws in 2D, so a fua_Material's uniforms read zero there. */
	"vec4 fuaActorUniform(int i) { return vec4(0.0); }\n"
	/* [Doruk-Aksoy] A layer's size and one texel: the quad's own texture (-3), a custom one, else 1x1 and black. */
	"#define FUA_EXTRA_CASES(op) \\\n"
	"    case 8: return op(sampler2D(uExtra0, uExtra0_sampler)); case 9: return op(sampler2D(uExtra1, uExtra1_sampler)); \\\n"
	"    case 10: return op(sampler2D(uExtra2, uExtra2_sampler)); case 11: return op(sampler2D(uExtra3, uExtra3_sampler)); \\\n"
	"    case 12: return op(sampler2D(uExtra4, uExtra4_sampler)); case 13: return op(sampler2D(uExtra5, uExtra5_sampler)); \\\n"
	"    case 14: return op(sampler2D(uExtra6, uExtra6_sampler)); case 15: return op(sampler2D(uExtra7, uExtra7_sampler));\n"
	"ivec2 fuaLayerSize(int layer, int lod) {\n"
	"#define FUA_OP(s) textureSize(s, lod)\n"
	"    switch (layer) { case -3: return FUA_OP(sampler2D(uTex, uTex_sampler)); FUA_EXTRA_CASES(FUA_OP) default: return ivec2(1); }\n"
	"#undef FUA_OP\n"
	"}\n"
	"vec4 fuaLayerFetch(int layer, ivec2 p, int lod) {\n"
	"#define FUA_OP(s) texelFetch(s, p, lod)\n"
	"    switch (layer) { case -3: return FUA_OP(sampler2D(uTex, uTex_sampler)); FUA_EXTRA_CASES(FUA_OP) default: return vec4(0.0); }\n"
	"#undef FUA_OP\n"
	"}\n"
	"#undef FUA_EXTRA_CASES\n"
	"vec4 fuaBrightTexel(vec2 uv) { return vec4(0.0); }\n"
	"vec2 fuaSpecularMaterial() { return vec2(10.0, 0.1); }\n"
	"vec3 fuaNormalMapped(vec3 n, vec3 map) { return n; }\n"
	"#endif\n"
	"vec4 fua2DTexel(vec2 uv) {\n"
	// [rc4l] A fuzzy weapon under r_fuzztype takes GL's fuzz shader on its texel, the jagged one sampling a splat of its coordinate.
	"    int fuzz = int(vFuzz + 0.5);\n"
	"    vec4 t = fua2DRaw(fuzz == 5 ? fuaFuzzSplat(uv, uInvScreen.z) : uv);\n"
	"    if (vTexMode == 1)      t.rgb = vec3(1.0);\n"                       // TM_MASK
	"    else if (vTexMode == 2) t.a = 1.0;\n"                               // TM_OPAQUE
	"    else if (vTexMode == 3) t = vec4(1.0-t.r, 1.0-t.b, 1.0-t.g, t.a);\n"// TM_INVERSE
	"    else if (vTexMode == 4) t = vec4(1.0, 1.0, 1.0, t.r * t.a);\n"      // TM_REDTOALPHA, as main.fp
	"    else if (vTexMode == 5 && (uv.t < 0.0 || uv.t > 1.0)) t.a = 0.0;\n"// TM_CLAMPY
	/* [rc4l] getTexel's damage tint on the weapon or the status bar face, before the fuzz shader takes the texel. */
	/* [Doruk-Aksoy] Or a weapon's sector colours, which a negative slot holds; an empty one is still the single test. */
	"    if (vTint.a != 0.0) t = vTint.a < 0.0 ? fuaSurfaceColor(t, vTint, 0.0) : fuaDamageTint(t, uv.t, vTint, vTintRange);\n"
	"    if (fuzz > 0) t = fuaFuzz(fuzz, uv, uInvScreen.z, t);\n"
	"    return t;\n"
	"}\n"
	/* [Doruk-Aksoy] The quad's colour, through its GLDEFS shader in that shader's own program; defined at the block below. */
	"vec4 fua2DColor(vec2 fuaUV);\n"
	"void main() {\n"
	"    outColor = fua2DColor(vUV);\n"
	/* [Doruk-Aksoy] The quad's own texture too, which a GLDEFS program that never samples it would otherwise lose. */
	"    if (vTexMode == 1000) outColor += fuaExtrasRead(vUV) + fua2DRaw(vUV);\n"
	"    if (vFixed > 0.5 && uFixedColormap.w > 0.5) outColor.rgb = fuaFixedColormap(outColor.rgb);\n"
	"}\n"
	"//FUA_2D_SHADERS\n";

// [rc4l] The 2D constants on both stages of a 2D pipeline.
static void BindScreen2D(Diligent::IPipelineState *pso)
{
	for (Diligent::SHADER_TYPE stage : { Diligent::SHADER_TYPE_VERTEX, Diligent::SHADER_TYPE_PIXEL })
		if (auto *v = pso->GetStaticVariableByName(stage, "Screen")) v->Set(g_cb2D);
}

static const Diligent::LayoutElement k2DLayout[] = {
	Diligent::LayoutElement{0, 0, 2, Diligent::VT_FLOAT32, false},
	Diligent::LayoutElement{1, 0, 2, Diligent::VT_FLOAT32, false},
	Diligent::LayoutElement{2, 0, 4, Diligent::VT_FLOAT32, false},
	Diligent::LayoutElement{3, 0, 1, Diligent::VT_FLOAT32, false},
	Diligent::LayoutElement{4, 0, 1, Diligent::VT_FLOAT32, false},
	Diligent::LayoutElement{5, 0, 1, Diligent::VT_FLOAT32, false},
	Diligent::LayoutElement{6, 0, 4, Diligent::VT_FLOAT32, false},
	Diligent::LayoutElement{7, 0, 3, Diligent::VT_FLOAT32, false},
	Diligent::LayoutElement{8, 0, 1, Diligent::VT_FLOAT32, false},
};
static const Diligent::ShaderResourceVariableDesc k2DVars[] = {
	{ Diligent::SHADER_TYPE_PIXEL, "uTex", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	{ Diligent::SHADER_TYPE_PIXEL, "uExtra0", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	{ Diligent::SHADER_TYPE_PIXEL, "uExtra1", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	{ Diligent::SHADER_TYPE_PIXEL, "uExtra2", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	{ Diligent::SHADER_TYPE_PIXEL, "uExtra3", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	{ Diligent::SHADER_TYPE_PIXEL, "uExtra4", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	{ Diligent::SHADER_TYPE_PIXEL, "uExtra5", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	{ Diligent::SHADER_TYPE_PIXEL, "uExtra6", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
	{ Diligent::SHADER_TYPE_PIXEL, "uExtra7", Diligent::SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE },
};

// [rc4l] 2D pipeline `mode` over these shaders, its constants bound: 0 alpha, 1 additive, 2 multiply, and 3 a polygon's triangles, alpha-blended with the texture repeating.
// [Doruk-Aksoy] A GLDEFS shader's (`user`) is made on the device's pool when fua_dg_async_pipelines is on, its constants bound once it is ready (Pso2D); `slot` 1 draws into the 16-bit scene.
static void Make2DPipeline(int mode, Diligent::IShader *vs, Diligent::IShader *ps, const char *name, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &out, int slot, bool user = false)
{
	auto *swap = GetSwapChain();
	if (swap == NULL) return;
	Diligent::SamplerDesc samp;
	// [rc4l] CLAMP, and no mips: the engine draws 2D with CLAMP_XY_NOMIP. Wrapping would bleed the
	// opposite edge of a font glyph into its neighbour, and a mipped status bar goes soft.
	samp.MinFilter = Diligent::FILTER_TYPE_POINT;
	samp.MagFilter = Diligent::FILTER_TYPE_POINT;
	samp.MipFilter = Diligent::FILTER_TYPE_POINT;
	samp.AddressU = samp.AddressV = mode == 3 ? Diligent::TEXTURE_ADDRESS_WRAP : Diligent::TEXTURE_ADDRESS_CLAMP;
	const Diligent::ImmutableSamplerDesc samplers[] = { { Diligent::SHADER_TYPE_PIXEL, "uTex", samp },
		{ Diligent::SHADER_TYPE_PIXEL, "uExtra0", samp },
		{ Diligent::SHADER_TYPE_PIXEL, "uExtra1", samp },
		{ Diligent::SHADER_TYPE_PIXEL, "uExtra2", samp },
		{ Diligent::SHADER_TYPE_PIXEL, "uExtra3", samp },
		{ Diligent::SHADER_TYPE_PIXEL, "uExtra4", samp },
		{ Diligent::SHADER_TYPE_PIXEL, "uExtra5", samp },
		{ Diligent::SHADER_TYPE_PIXEL, "uExtra6", samp },
		{ Diligent::SHADER_TYPE_PIXEL, "uExtra7", samp },
	};

	Diligent::GraphicsPipelineStateCreateInfo pci;
	pci.PSODesc.Name = name;
	pci.PSODesc.PipelineType = Diligent::PIPELINE_TYPE_GRAPHICS;
	pci.GraphicsPipeline.NumRenderTargets = 1;
	pci.GraphicsPipeline.RTVFormats[0] = slot == 1 ? Diligent::TEX_FORMAT_RGBA16_FLOAT : swap->GetDesc().ColorBufferFormat;
	pci.GraphicsPipeline.DSVFormat = Diligent::TEX_FORMAT_UNKNOWN;
	pci.GraphicsPipeline.PrimitiveTopology = Diligent::PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	pci.GraphicsPipeline.RasterizerDesc.CullMode = Diligent::CULL_MODE_NONE;
	pci.GraphicsPipeline.RasterizerDesc.ScissorEnable = true;
	pci.GraphicsPipeline.DepthStencilDesc.DepthEnable = false;
	pci.GraphicsPipeline.DepthStencilDesc.DepthWriteEnable = false;
	auto &rt = pci.GraphicsPipeline.BlendDesc.RenderTargets[0];
	rt.BlendEnable = true;
	// GL_DST_COLOR / GL_ZERO -- the screen multiplied by the blend colour.
	rt.SrcBlend  = mode == 2 ? Diligent::BLEND_FACTOR_DEST_COLOR : Diligent::BLEND_FACTOR_SRC_ALPHA;
	rt.DestBlend = mode == 2 ? Diligent::BLEND_FACTOR_ZERO : mode == 1 ? Diligent::BLEND_FACTOR_ONE : Diligent::BLEND_FACTOR_INV_SRC_ALPHA;
	rt.BlendOp = Diligent::BLEND_OPERATION_ADD;
	rt.SrcBlendAlpha  = Diligent::BLEND_FACTOR_ONE;
	rt.DestBlendAlpha = Diligent::BLEND_FACTOR_INV_SRC_ALPHA;
	rt.BlendOpAlpha = Diligent::BLEND_OPERATION_ADD;
	pci.GraphicsPipeline.InputLayout.LayoutElements = k2DLayout;
	pci.GraphicsPipeline.InputLayout.NumElements = sizeof(k2DLayout) / sizeof(k2DLayout[0]);
	pci.PSODesc.ResourceLayout.DefaultVariableType = Diligent::SHADER_RESOURCE_VARIABLE_TYPE_STATIC;
	pci.PSODesc.ResourceLayout.Variables = k2DVars;
	pci.PSODesc.ResourceLayout.NumVariables = sizeof(k2DVars) / sizeof(k2DVars[0]);
	pci.PSODesc.ResourceLayout.ImmutableSamplers = samplers;
	pci.PSODesc.ResourceLayout.NumImmutableSamplers = sizeof(samplers) / sizeof(samplers[0]);
	pci.pVS = vs;
	pci.pPS = ps;
	if (user && AsyncPipelines()) pci.Flags |= Diligent::PSO_CREATE_FLAG_ASYNCHRONOUS;
	CreatePipeline(pci, &out);
	if (out && !user) BindScreen2D(out);
}

// [Doruk-Aksoy] The plain 2D pipelines of the frame's format and, while the scene is 16-bit, of the scene's, made together so a frame never waits on them.
static bool Ensure2DPipeline()
{
	if (g_pso2D[0][0] && (g_pso2D[1][0] || !Scene16())) return true;
	auto *dev = GetDevice();
	auto *swap = GetSwapChain();
	if (!dev || !swap) return false;

	Diligent::RefCntAutoPtr<Diligent::IShader> vs, ps;
	vs = CompileShader(Diligent::SHADER_TYPE_VERTEX, "fua 2D VS", k2DVS);
	ps = CompileShader(Diligent::SHADER_TYPE_PIXEL, "fua 2D PS", k2DPS);
	if (!vs || !ps) return false;

	// [Doruk-Aksoy] One constant buffer for both formats, made once, as the pipelines already made keep it bound.
	if (!g_cb2D)
	{
		Diligent::BufferDesc cbd;
		cbd.Name = "fua 2D constants";
		cbd.Size = sizeof(float) * (kScreen2DFloats + 4 * zx::hwshaders::kTextureUniformSlots);
		cbd.Usage = Diligent::USAGE_DYNAMIC;
		cbd.BindFlags = Diligent::BIND_UNIFORM_BUFFER;
		cbd.CPUAccessFlags = Diligent::CPU_ACCESS_WRITE;
		CreateDeviceBuffer(cbd, nullptr, &g_cb2D);
		if (!g_cb2D) return false;
	}

	for (int slot = 0; slot < (Scene16() ? 2 : 1); slot++)
	{
		if (g_pso2D[slot][0]) continue;
		for (int mode = 0; mode < 3; mode++)
		{
			Make2DPipeline(mode, vs, ps, slot == 1 ? "fua 2D scene PSO" : "fua 2D PSO", g_pso2D[slot][mode], slot);
			if (!g_pso2D[slot][mode]) return false;
		}
		Make2DPipeline(3, vs, ps, slot == 1 ? "fua 2D scene polygon PSO" : "fua 2D polygon PSO", g_pso2DWrap[slot], slot);
		if (!g_pso2DWrap[slot]) return false;
	}
	return true;
}

// [Doruk-Aksoy] The plain 2D pipeline a GLDEFS shader's twin of `mode` stands in for.
static Diligent::IPipelineState *Plain2D(int mode, int slot)
{
	return mode == 3 ? g_pso2DWrap[slot].RawPtr() : g_pso2D[slot][mode].RawPtr();
}

// [Doruk-Aksoy] A 2D twin of `slot` once ready: its constants bound and kept only if it takes the plain one's bindings.
static bool Finish2D(int slot, const std::pair<int, int> &key, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso)
{
	if (pso) BindScreen2D(pso);
	return KeepUserPipeline(key.second, Plain2D(key.first, slot), pso);
}

// [Doruk-Aksoy] 2D pipeline `mode` of format `slot` running GLDEFS shader `shader`'s own program, started the first time it is asked for and committed with the plain one's bindings, a quad waiting for it while it is made (`wait`) rather than drawing the plain one; the plain one for -1 and for a shader left out.
static Diligent::IPipelineState *Pso2D(int mode, int shader, int slot, bool wait = true)
{
	Diligent::IPipelineState *plain = Plain2D(mode, slot);
	if (plain == NULL || !UserShaderUsable(shader)) return plain;
	auto start = [&]() {
		Diligent::RefCntAutoPtr<Diligent::IPipelineState> made;
		auto vs = CompileShader(Diligent::SHADER_TYPE_VERTEX, "fua 2D VS", k2DVS);
		auto ps = Compile2DUserShader(shader);
		FString name;
		name.Format("fua 2D PSO %s", UserShaderName(shader));
		if (vs && ps) Make2DPipeline(mode, vs, ps, name.GetChars(), made, slot, true);
		return made;
	};
	auto finish = [slot](const std::pair<int, int> &key, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso) { return Finish2D(slot, key, pso); };
	Diligent::RefCntAutoPtr<Diligent::IPipelineState> *made =
		ComputeUserPipeline(g_user2D[slot], std::make_pair(mode, shader), wait, start, UserPipelineStatus, finish, UserShaderVersion(shader));
	return made != NULL ? made->RawPtr() : plain;
}

void Queue2DUserPipelines()
{
	if (!Ensure2DPipeline()) return;
	cycle_t clock;
	clock.Reset();
	clock.Clock();
	size_t before = 0, queued = 0;
	for (int slot = 0; slot < 2; slot++) before += g_user2D[slot].made.size();
	for (int slot = 0; slot < 2; slot++)
	{
		g_user2DQueued[slot].clear();
		for (int shader = 0; shader < zx::hwshaders::UserShaderCount(); shader++)
			for (int mode = 0; mode < 4; mode++)
			{
				if (!UserShaderUsable(shader) || !ComputeUser2DPrewarm(mode, slot, Scene16())) continue;
				if (QueuePipelines()) g_user2DQueued[slot].emplace_back(mode, shader);
				else Pso2D(mode, shader, slot, false);
			}
		// [Doruk-Aksoy] Those made now (no pool to start them on) are waited for here, at launch, rather than by a frame.
		ComputeLandAllUserPipelines(g_user2D[slot], UserPipelineStatus,
			[slot](const std::pair<int, int> &key, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso) { return Finish2D(slot, key, pso); });
		queued += g_user2DQueued[slot].size();
	}
	clock.Unclock();
	size_t after = 0;
	for (int slot = 0; slot < 2; slot++) after += g_user2D[slot].made.size();
	if (after > before || queued > 0)
		zx::hwrender::DgReport("vulkan: %d GLDEFS shader 2D pipelines made ahead in %.0f ms, %d queued\n", (int)(after - before), clock.TimeMS(), (int)queued);
}

void Step2DPrewarm()
{
	for (int slot = 0; slot < 2; slot++)
	{
		if (g_user2DQueued[slot].empty()) continue;
		ComputeStepQueuedPipelines(g_user2D[slot], g_user2DQueued[slot], kUserPrewarmInFlight, UserProgramsInFor,
			[slot](const std::pair<int, int> &key) { Pso2D(key.first, key.second, slot, false); }, UserPipelineStatus,
			[slot](const std::pair<int, int> &key, Diligent::RefCntAutoPtr<Diligent::IPipelineState> &pso) { return Finish2D(slot, key, pso); });
	}
}

const char *Ps2DSource() { return k2DPS; }

Diligent::RefCntAutoPtr<Diligent::IShader> Compile2DUserShader(int shader, bool async)
{
	FString name;
	name.Format("fua 2D PS %s", UserShaderName(shader));
	return (async ? CompileShaderAsync : CompileShader)(Diligent::SHADER_TYPE_PIXEL, name.GetChars(), k2DPS, shader);
}

void Draw2D(Diligent::IDeviceContext *ctx, int first, int end, Diligent::ITextureView *target, int viewW, int viewH)
{
	ZX_ZONE("draw/2d");   // [rc4l] the frame's 2D layer
	if (first == 0) g_draws2D = g_quads2D = 0;

	int nq = 0;
	const zx::draw2d::Quad2D *quads = zx::draw2d::Quads2D(nq);
	if (quads == NULL || nq <= 0) return;
	if (!Ensure2DPipeline()) return;

	int scrW = 0, scrH = 0;
	zx::draw2d::GetScreen2D(scrW, scrH);
	if (scrW <= 0 || scrH <= 0) return;

	// [rc4l] Rebuilt once per engine frame, gated on the generation counter -- same reason as the
	// sprite stream: DrawSceneOnce runs many times between frame boundaries and Vulkan's dynamic heap
	// is per frame, not per draw.
	static TArray<Vertex2D> vb;
	static unsigned int built2D = 0;
	static int builtQuads2D = 0;
	// [rc4l] The fixed colormap this frame's weapon was recorded under, one for the whole frame as GL's render state holds one.
	static int fixed2D = 0;
	// [Doruk-Aksoy] Each quad's GLDEFS shader, -1 for none, as Zandronum 3.3 runs a HUD image's shader too.
	static std::vector<int> quadShader;
	const unsigned int gen = zx::draw2d::Generation2D();
	if (zx::draw2d::ComputeRebuild2DVertices(gen, built2D, nq, builtQuads2D))
	{
		built2D = gen;
		builtQuads2D = nq;
		vb.Clear();
		fixed2D = 0;
		quadShader.assign(nq, -1);
		const void *describedMat = (const void *)(size_t)-1;
		zx::materials::MaterialInfo info;
		bool described = false;
		for (int i = 0; i < nq; i++)
		{
			const zx::draw2d::Quad2D &q = quads[i];
			if (q.material != describedMat) { describedMat = q.material; described = zx::materials::DescribeMaterial(q.material, info); }
			const bool shaded = described && q.kind != zx::draw2d::kQuadLine && info.userShader >= 0;
			quadShader[i] = shaded ? info.userShader : -1;
			Vertex2D v[4];
			if (q.kind == zx::draw2d::kQuadLine)
			{
				// [rc4l] A line, widened into a quad along its own perpendicular. Doing it here rather
				// than with a line topology keeps every 2D record in one buffer and one draw order,
				// which is what a painter's-algorithm layer needs.
				const float dx = q.lx2 - q.x, dy = q.ly2 - q.y;
				const float len = sqrtf(dx * dx + dy * dy);
				const float nx = (len > 0.0001f) ? (-dy / len) * 0.5f : 0.5f;
				const float ny = (len > 0.0001f) ? ( dx / len) * 0.5f : 0.0f;
				v[0].x = q.x   + nx; v[0].y = q.y   + ny;
				v[1].x = q.x   - nx; v[1].y = q.y   - ny;
				v[2].x = q.lx2 + nx; v[2].y = q.ly2 + ny;
				v[3].x = q.lx2 - nx; v[3].y = q.ly2 - ny;
				for (int k = 0; k < 4; k++) { v[k].u = 0.f; v[k].v = 0.f; }
			}
			else if (q.kind == zx::draw2d::kQuadTri)
			{
				// [rc4l] One triangle of a polygon's fan; the record's second triangle folds onto its third corner and draws nothing.
				v[0].x = q.x;   v[0].y = q.y;   v[0].u = q.u1; v[0].v = q.v1;
				v[1].x = q.lx2; v[1].y = q.ly2; v[1].u = q.u2; v[1].v = q.v2;
				v[2].x = q.x3;  v[2].y = q.y3;  v[2].u = q.u3; v[2].v = q.v3;
				v[3] = v[2];
			}
			else if (q.kind == zx::draw2d::kQuadFree)
			{
				// [Doruk-Aksoy] A rectangle's texture on four free corners, in the rectangle's order.
				v[0].x = q.x;   v[0].y = q.y;   v[0].u = q.u1; v[0].v = q.v1;
				v[1].x = q.lx2; v[1].y = q.ly2; v[1].u = q.u1; v[1].v = q.v2;
				v[2].x = q.x3;  v[2].y = q.y3;  v[2].u = q.u2; v[2].v = q.v1;
				v[3].x = q.x4;  v[3].y = q.y4;  v[3].u = q.u2; v[3].v = q.v2;
			}
			else
			{
			v[0].x = q.x;       v[0].y = q.y;       v[0].u = q.u1; v[0].v = q.v1;
			v[1].x = q.x;       v[1].y = q.y + q.h; v[1].u = q.u1; v[1].v = q.v2;
			v[2].x = q.x + q.w; v[2].y = q.y;       v[2].u = q.u2; v[2].v = q.v1;
			v[3].x = q.x + q.w; v[3].y = q.y + q.h; v[3].u = q.u2; v[3].v = q.v2;
			}
			if (q.fixedColormap != 0) fixed2D = q.fixedColormap;
			for (int k = 0; k < 4; k++)
			{
				v[k].r = q.r; v[k].g = q.g; v[k].b = q.b; v[k].a = q.a; v[k].texMode = (float)q.texMode; v[k].fixedCm = q.fixedColormap != 0 ? 1.f : 0.f; v[k].fuzz = (float)q.fuzz;
				v[k].tint[0] = q.tint.r; v[k].tint[1] = q.tint.g; v[k].tint[2] = q.tint.b; v[k].tint[3] = q.tint.strength;
				v[k].tintRange[0] = q.tint.top; v[k].tintRange[1] = q.tint.bottom; v[k].tintRange[2] = q.tint.glow ? 1.f : 0.f;
				v[k].speed = shaded ? info.shaderSpeed : 1.f;
			}
			vb.Push(v[0]); vb.Push(v[1]); vb.Push(v[2]);
			vb.Push(v[2]); vb.Push(v[1]); vb.Push(v[3]);
		}
	if (vb.Size() == 0) return;

		// [rc4l] A HUD and menu that did not change send nothing.
		static zx::hwrender::UploadShadow shadow2D;
		if (!UploadGrowingVB(ctx, g_vb2D, g_vb2DCapacity, &vb[0], vb.Size(), sizeof(Vertex2D), 1024, "fua 2D VB", &shadow2D)) return;
	}
	if (vb.Size() == 0 || !g_vb2D) return;

	// [rc4l] The frame's colour alone, whichever pass this follows, since the 2D pipelines declare no depth and WebGPU holds a pipeline to its pass's attachments.
	Diligent::ITextureView *rtv2D = target != NULL ? target : FrameRTV();
	ctx->SetRenderTargets(1, &rtv2D, NULL, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
	// [Doruk-Aksoy] Another target is drawn at its top left viewW x viewH, the share of it the scene covers.
	const int rtW = target != NULL ? (int)target->GetTexture()->GetDesc().Width : FrameWidth();
	const int rtH = target != NULL ? (int)target->GetTexture()->GetDesc().Height : FrameHeight();
	// [Doruk-Aksoy] A 16-bit target (the frame or the scene) takes the pipelines of its format.
	Diligent::ITexture *rtTex = target != NULL ? target->GetTexture() : FrameTexture();
	const int slot = rtTex != NULL && rtTex->GetDesc().Format == Diligent::TEX_FORMAT_RGBA16_FLOAT ? 1 : 0;
	if (!g_pso2D[slot][0]) return;
	const int fw = target != NULL ? viewW : rtW, fh = target != NULL ? viewH : rtH;
	if (target != NULL)
	{
		Diligent::Viewport vp;
		vp.Width = (float)fw;
		vp.Height = (float)fh;
		SetViewport(ctx, vp, (Diligent::Uint32)rtW, (Diligent::Uint32)rtH);
	}

	{
		Diligent::MapHelper<float> cb(ctx, g_cb2D, Diligent::MAP_WRITE, Diligent::MAP_FLAG_DISCARD);
		cb[0] = 1.0f / scrW; cb[1] = 1.0f / scrH; cb[2] = ComputeWarpTimer((unsigned int)gl_frameMS, 1.f); cb[3] = 0.f;
		ComputeFixedColormapConstants(zx::viewsetup::FixedColormapShadeFor(fixed2D), &cb[4]);
		if (zx::postprocess::TextureUniformsDeclared()) zx::postprocess::TextureUniformBlock((unsigned char *)&cb[kScreen2DFloats]);
	}

	Diligent::IBuffer *vbs[] = { g_vb2D };
	const Diligent::Uint64 offsets[] = { 0 };
	ctx->SetVertexBuffers(0, 1, vbs, offsets, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION,
		Diligent::SET_VERTEX_BUFFERS_FLAG_RESET);
	// The pipeline is chosen per quad now, so this only primes it.
	Diligent::IPipelineState *curRun = NULL;

	// The backend window is its own size, so the engine's scissor rects scale with the viewport.
	const float sx = (float)fw / scrW, sy = (float)fh / scrH;

	const void *curMat = (const void *)(size_t)-1;
	int curTrans = -99999;
	int cl = -1, ctp = -1, cr = -1, cb2 = -1;
	const int last = end < 0 || end > nq ? nq : end;
	// [Doruk-Aksoy] The quads waiting to be drawn at once, each change of state drawing them first, since a draw's primitives keep their order and so does a run of draws.
	DrawRun pending = { 0, 0 };
	auto drawRun = [&](const DrawRun &r)
	{
		Diligent::DrawAttribs draw;
		draw.NumVertices = r.count;
		draw.StartVertexLocation = r.first;
		draw.Flags = Diligent::DRAW_FLAG_VERIFY_ALL;
		ctx->Draw(draw);
		g_draws2D++;
	};
	auto flush = [&]() { DrawRun out; if (ComputeDrawRunFlush(pending, out)) drawRun(out); };
	for (unsigned i = (unsigned)first; i < (unsigned)last; i++)
	{
		const zx::draw2d::Quad2D &q = quads[i];
		// [rc4l] A polygon's triangles take the repeating pipeline, numbered past the three blends.
		const int blendMode = q.kind == zx::draw2d::kQuadTri ? 3 : (q.blend >= 0 && q.blend < 3) ? q.blend : 0;
		Diligent::IPipelineState *pso = Plain2D(blendMode, slot);
		// [Doruk-Aksoy] Its GLDEFS shader's program, committed with the plain pipeline's binding.
		Diligent::IPipelineState *run = Pso2D(blendMode, i < quadShader.size() ? quadShader[i] : -1, slot);
		if (run != curRun)
		{
			flush();
			curRun = run;
			ctx->SetPipelineState(run);
			// A pipeline change drops what was committed, so the next quad has to commit again even
			// if it wants the same material.
			curMat = (const void *)(size_t)-1;
		}
		// [rc4l] Only ask for the binding when the material actually changed.
		//
		// This is a lookup keyed on (material, translation) and it ran once per QUAD -- for a status
		// bar that is the same handful of textures over and over, and for a line of text it is the
		// same font page for every glyph.
		// [Doruk-Aksoy] A red-to-alpha image without its own palette takes its colour index as alpha, as GL's SetMaterial binds it.
		const int quadTrans = q.texMode == zx::draw2d::kTexRedToAlpha ? DecalPassTranslation(q.material, q.translation, true) : q.translation;
		if (q.material != curMat || quadTrans != curTrans)
		{
			auto *found = GetMaterialSRB(pso, q.material, quadTrans);
			if (!found) continue;
			flush();
			ctx->CommitShaderResources(found, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
			curMat = q.material;
			curTrans = quadTrans;
		}

		if (q.clipL != cl || q.clipT != ctp || q.clipR != cr || q.clipB != cb2)
		{
			flush();
			cl = q.clipL; ctp = q.clipT; cr = q.clipR; cb2 = q.clipB;
			Diligent::Rect sc;
			sc.left   = (Diligent::Int32)(cl * sx);
			sc.top    = (Diligent::Int32)(ctp * sy);
			sc.right  = (Diligent::Int32)(cr * sx);
			sc.bottom = (Diligent::Int32)(cb2 * sy);
			if (sc.right <= sc.left || sc.bottom <= sc.top)
			{ sc.left = 0; sc.top = 0; sc.right = (Diligent::Int32)fw; sc.bottom = (Diligent::Int32)fh; }
			SetScissor(ctx, sc, rtW, rtH);
		}

		// [rc4l] One draw per quad, and that is fine.
		//
		// Merging runs of quads in the same state went in alongside the binding cache above and was
		// measured afterwards: a frame's HUD is SIXTEEN quads, and the merge took it to thirteen
		// draws. The pass costing 1.2 ms was the binding lookup, not the submissions -- so the merge
		// came out again rather than stay as untested cleverness in a painter's-order path where
		// getting the run condition wrong puts the status bar behind the world.
		// [Doruk-Aksoy] ...except that on OpenGL a draw costs the driver far more, so quads in one state whose vertices follow on go in one (fua_dg_merge2d).
		DrawRun out;
		if (!fua_dg_merge2d) drawRun({ i * 6, 6 });
		else if (ComputeDrawRunAppend(pending, i * 6, 6, out)) drawRun(out);
	}
	flush();
	g_quads2D = nq;
}

void Get2DStats(int &quads, int &draws) { quads = g_quads2D; draws = g_draws2D; }

}} // namespace zx::hwrender
