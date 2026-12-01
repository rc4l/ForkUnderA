// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The rules the backend's OpenGL device follows so its pictures land in memory exactly as Vulkan's do.

#ifndef ZX_GLAPI_COMPUTE_H
#define ZX_GLAPI_COMPUTE_H

#include <string>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] GL 4.3's least GL_MAX_SHADER_STORAGE_BLOCK_SIZE, 128 MB, which every context ComputeOpenGLUsable passes binds and Diligent gives no way to ask for more of.
const unsigned long long kGLMinStorageBlockBytes = 1ull << 27;

// [Doruk-Aksoy] Whether a GL context can run the backend: storage buffers (4.3) and a [0,1] depth range (glClipControl); else false with the reason.
bool ComputeOpenGLUsable(int major, int minor, bool zeroToOneDepth, std::string &reason);

// [Doruk-Aksoy] The GL_VERSION the probe judges: the driver's, unless fua_dev_opengl_version pretends another, so the fallback can be tried on any machine.
std::string ComputeProbeVersion(const std::string &reported, const std::string &pretended);

// [Doruk-Aksoy] The major and minor version a GL_VERSION string starts with ("4.6.0 NVIDIA 560.94"); false when it starts with none.
bool ComputeParseGLVersion(const std::string &version, int &major, int &minor);

// [Doruk-Aksoy] Whether a space-separated GL_EXTENSIONS list names an extension whole, not as part of a longer name.
bool ComputeHasGLExtension(const std::string &list, const std::string &name);

// [Doruk-Aksoy] Whether a context's extensions name glClipControl's, which is all Diligent's GL device looks at before turning [0,1] depth on.
bool ComputeHasClipControl(const std::string &extensions);

// [Doruk-Aksoy] Whether SDL's video driver lets Diligent's Linux GL device present, which it does through GLX on an X11 window; else false with the reason.
bool ComputeGLWindowSystemUsable(const std::string &sdlDriver, std::string &reason);

// [Doruk-Aksoy] The GLSL version the translated shaders declare for a context: 450 from GL 4.5, else the context's own (430, 440).
int ComputeGLSLVersion(int major, int minor);

// [Doruk-Aksoy] A rect's rows as Diligent's GL device must be given them to land on the rows Vulkan's would: it counts rows from the target's bottom, so they are mirrored there.
struct RowSpan
{
	int top, bottom;
};
RowSpan ComputeApiRows(int top, int bottom, int targetHeight, bool rowsFromBottom);

// [Doruk-Aksoy] A viewport's top as Diligent's GL device must be given it, by the same mirror (its height is unchanged).
float ComputeApiViewportTop(float top, float height, float targetHeight, bool rowsFromBottom);

// [Doruk-Aksoy] The name a texture's combined sampler takes in GL's GLSL: the texture's own, as Diligent finds a combined sampler by its texture's name.
std::string ComputeCombinedSamplerName(const std::string &image, const std::string &sampler, bool imageNamedAlready);

// [Doruk-Aksoy] A pipeline's front-face winding as the device must be given it: turned over on GL, whose vertex stage flips y and so every triangle's winding.
bool ComputeApiFrontCounterClockwise(bool asked, bool opengl);

// [Doruk-Aksoy] The defines every shader is given for its API, so one source can keep what only one API needs: the present flip on GL, and its layers bound one by one, as GL has no material array.
std::string ComputeApiShaderDefines(bool opengl);

}} // namespace zx::hwrender

#endif // ZX_GLAPI_COMPUTE_H
