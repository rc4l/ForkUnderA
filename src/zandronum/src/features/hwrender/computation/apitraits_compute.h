// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What each graphics API makes the backend do its own way, one row per API, so a call site asks for the trait it means rather than which API it is on.

#ifndef ZX_HWRENDER_APITRAITS_COMPUTE_H
#define ZX_HWRENDER_APITRAITS_COMPUTE_H

#include <string>

#include "features/hwrender/computation/backendchoice_compute.h"   // [Doruk-Aksoy] BackendApi
#include "features/hwrender/computation/spirvoptimize_compute.h"   // [Doruk-Aksoy] SpirvDevice

namespace zx { namespace hwrender {

// [Doruk-Aksoy] What a device's shaders are handed to it as: the backend's GLSL, which Diligent compiles to SPIR-V itself, or that GLSL translated to GL's GLSL or to HLSL first.
enum class ShaderText { Native, TranslatedGLSL, TranslatedHLSL };

struct ApiTraits
{
	// [Doruk-Aksoy] What the device's shaders are handed to it as.
	ShaderText shaders;
	// [Doruk-Aksoy] The device a shader's SPIR-V is made for, which decides whether it is optimized (ComputeOptimizeSpirv).
	SpirvDevice spirv;
	// [Doruk-Aksoy] Whether the device counts viewport and scissor rows from the bottom and its vertex stage flips y (OpenGL's), turning every winding over and the present upside down.
	bool rowsFromBottom;
	// [Doruk-Aksoy] Whether there is no material array, so each material's layers are bound with it, sprites share one large atlas page and tic sprites bind that page as the frame's do.
	bool bindsEachMaterial;
	// [Doruk-Aksoy] Whether the device's elapsed-time queries cannot nest, so the GPU timers share one chain's segments.
	bool chainsTimerQueries;
	// [Doruk-Aksoy] Whether a storage buffer is made raw (Direct3D's), as the translated shaders read each one as a ByteAddressBuffer.
	bool rawStorageBuffers;
	// [Doruk-Aksoy] Whether a level's textures are made on several threads, as Direct3D 12's driver waits on each texture's own allocation, waits that overlap there.
	bool makesTexturesInParallel;
	// [Doruk-Aksoy] Whether a draw's vertex id starts at 0 rather than at its first vertex (Direct3D's SV_VertexID), so the dynamic stream hands its first vertex over as an instance attribute.
	bool vertexIdFromZero;
};

// [Doruk-Aksoy] An API's row of traits, taken as a number so one out of range is read as Vulkan without leaving the enum's values.
ApiTraits ComputeApiTraits(int api);

// [Doruk-Aksoy] Whether the device's own compile of a shader optimizes it: as the SPIR-V is where the device takes the backend's GLSL, always where it takes HLSL, which FXC would otherwise leave unoptimized for every frame.
bool ComputeDeviceCompileOptimized(const ApiTraits &traits, bool spirvOptimized);

// [Doruk-Aksoy] Whether rays are traced: the device has ray tracing and its shaders are the backend's own GLSL, as FXC's HLSL has no ray queries though Diligent keeps the feature on a capable Direct3D 12 adapter.
bool ComputeRayTracingUsable(const ApiTraits &traits, bool deviceHasIt);

// [Doruk-Aksoy] Whether each layer texture gets an immutable sampler named after it: only where GL's combined samplers take their texture's name, as elsewhere every layer reads uTex's and Direct3D 11 would spend one of its sixteen slots on each unused one.
bool ComputeLayerSamplersEach(const ApiTraits &traits);

// [Doruk-Aksoy] The first instance a dynamic-stream draw from vertex `first` asks for: `first` where vertex ids start at 0, so its instance attribute hands the shader that vertex, else 0.
unsigned ComputeDrawFirstInstance(const ApiTraits &traits, unsigned first);

// [Doruk-Aksoy] Whether a launch's GLDEFS programs are left to finish behind the frames, each pipeline queued until its own are in: only where the driver compiles GLSL itself (OpenGL, whose link of a mod's programs held a first launch for a minute), and only where pipelines are queued and the programs started asynchronously.
bool ComputeUserProgramsInBackground(const ApiTraits &traits, bool queuePipelines, bool precompileAsync);

// [Doruk-Aksoy] The defines every shader is given for its device, so one source can keep what only some need: the present flip (FUA_API_GL) where rows count from the bottom, the layers bound one by one (FUA_LAYER_BINDINGS) where there is no material array, and the draw's first vertex added back (FUA_VERTEX_ID_FROM_ZERO) where vertex ids start at 0.
std::string ComputeApiShaderDefines(const ApiTraits &traits);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_APITRAITS_COMPUTE_H
