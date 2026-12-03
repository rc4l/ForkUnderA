// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/glapi_compute.h"
#include <cstddef>

namespace zx { namespace hwrender {

bool ComputeOpenGLUsable(int major, int minor, bool zeroToOneDepth, std::string &reason)
{
	if (major < 4 || (major == 4 && minor < 3))
	{
		reason = "OpenGL " + std::to_string(major) + "." + std::to_string(minor) + " is below the 4.3 the backend's storage buffers need";
		return false;
	}
	if (!zeroToOneDepth)
	{
		reason = "the driver has no glClipControl (GL 4.5 or ARB_clip_control), which the backend's [0,1] depth needs";
		return false;
	}
	reason.clear();
	return true;
}

std::string ComputeProbeVersion(const std::string &reported, const std::string &pretended)
{
	return pretended.empty() ? reported : pretended;
}

bool ComputeParseGLVersion(const std::string &version, int &major, int &minor)
{
	size_t i = 0;
	auto number = [&](int &out) {
		const size_t start = i;
		out = 0;
		while (i < version.size() && version[i] >= '0' && version[i] <= '9') out = out * 10 + (version[i++] - '0');
		return i > start;
	};
	if (!number(major) || i >= version.size() || version[i] != '.') return false;
	i++;
	return number(minor);
}

bool ComputeHasGLExtension(const std::string &list, const std::string &name)
{
	if (name.empty()) return false;
	for (size_t at = list.find(name); at != std::string::npos; at = list.find(name, at + 1))
	{
		const size_t end = at + name.size();
		if ((at == 0 || list[at - 1] == ' ') && (end == list.size() || list[end] == ' ')) return true;
	}
	return false;
}

bool ComputeHasClipControl(const std::string &extensions)
{
	return ComputeHasGLExtension(extensions, "GL_ARB_clip_control") || ComputeHasGLExtension(extensions, "GL_EXT_clip_control");
}

bool ComputeGLWindowSystemUsable(const std::string &sdlDriver, std::string &reason)
{
	if (sdlDriver == "x11")
	{
		reason.clear();
		return true;
	}
	reason = "the backend's OpenGL device presents through X11 and SDL runs on " + (sdlDriver.empty() ? std::string("no video driver") : sdlDriver) + " (SDL_VIDEODRIVER=x11 runs it through XWayland)";
	return false;
}

int ComputeGLSLVersion(int major, int minor)
{
	if (major > 4 || (major == 4 && minor >= 5)) return 450;
	return major * 100 + minor * 10;
}

RowSpan ComputeApiRows(int top, int bottom, int targetHeight, bool rowsFromBottom)
{
	if (!rowsFromBottom) return RowSpan{ top, bottom };
	return RowSpan{ targetHeight - bottom, targetHeight - top };
}

float ComputeApiViewportTop(float top, float height, float targetHeight, bool rowsFromBottom)
{
	return rowsFromBottom ? targetHeight - top - height : top;
}

std::string ComputeCombinedSamplerName(const std::string &image, const std::string &sampler, bool imageNamedAlready)
{
	// [Doruk-Aksoy] A texture read through a second sampler keeps both names, since one GL name cannot stand for two pairings.
	return imageNamedAlready ? image + "_" + sampler : image;
}

bool ComputeApiFrontCounterClockwise(bool asked, bool opengl)
{
	return asked != opengl;
}

std::string ComputeApiShaderDefines(bool opengl)
{
	return opengl ? "#define FUA_API_GL 1\n#define FUA_LAYER_BINDINGS 1\n" : "";
}

}} // namespace zx::hwrender
