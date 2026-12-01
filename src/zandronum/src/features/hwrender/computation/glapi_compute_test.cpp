// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/glapi_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] 4.3 with clip control runs the backend; below 4.3 or without clip control says why.
TEST(GLApi, AContextNeedsStorageBuffersAndClipControl)
{
	std::string why = "stale";
	EXPECT_TRUE(ComputeOpenGLUsable(4, 6, true, why));
	EXPECT_TRUE(why.empty());
	EXPECT_TRUE(ComputeOpenGLUsable(4, 3, true, why));
	EXPECT_TRUE(ComputeOpenGLUsable(5, 0, true, why));
	EXPECT_FALSE(ComputeOpenGLUsable(4, 2, true, why));
	EXPECT_NE(std::string::npos, why.find("4.2"));
	EXPECT_FALSE(ComputeOpenGLUsable(3, 3, true, why));
	EXPECT_NE(std::string::npos, why.find("3.3"));
	EXPECT_FALSE(ComputeOpenGLUsable(4, 6, false, why));
	EXPECT_NE(std::string::npos, why.find("glClipControl"));
}

TEST(GLApi, AVersionStringGivesItsMajorAndMinor)
{
	int major = -1, minor = -1;
	EXPECT_TRUE(ComputeParseGLVersion("4.6.0 NVIDIA 560.94", major, minor));
	EXPECT_EQ(4, major);
	EXPECT_EQ(6, minor);
	EXPECT_TRUE(ComputeParseGLVersion("4.5", major, minor));
	EXPECT_EQ(5, minor);
	EXPECT_TRUE(ComputeParseGLVersion("10.12 Mesa", major, minor));
	EXPECT_EQ(10, major);
	EXPECT_EQ(12, minor);
	EXPECT_FALSE(ComputeParseGLVersion("", major, minor));
	EXPECT_FALSE(ComputeParseGLVersion("OpenGL ES 3.2", major, minor));
	EXPECT_FALSE(ComputeParseGLVersion("4", major, minor));
	EXPECT_FALSE(ComputeParseGLVersion("4-6", major, minor));
	EXPECT_FALSE(ComputeParseGLVersion("4.x", major, minor));
}

// [Doruk-Aksoy] A pretended version replaces the driver's only when one is given, so a 4.1 can be tried on a 4.6 machine.
TEST(GLApi, APretendedVersionReplacesTheDriversOnlyWhenGiven)
{
	EXPECT_EQ("4.6.0 NVIDIA 560.94", ComputeProbeVersion("4.6.0 NVIDIA 560.94", ""));
	EXPECT_EQ("4.1", ComputeProbeVersion("4.6.0 NVIDIA 560.94", "4.1"));
	EXPECT_EQ("4.1", ComputeProbeVersion("", "4.1"));
}

// [Doruk-Aksoy] An extension counts only when named whole, so GL_ARB_clip_control_extra is not GL_ARB_clip_control.
TEST(GLApi, AnExtensionIsFoundOnlyWhole)
{
	const std::string list = "GL_ARB_multitexture GL_ARB_clip_control_extra GL_KHR_debug";
	EXPECT_TRUE(ComputeHasGLExtension(list, "GL_ARB_multitexture"));
	EXPECT_TRUE(ComputeHasGLExtension(list, "GL_KHR_debug"));
	EXPECT_FALSE(ComputeHasGLExtension(list, "GL_ARB_clip_control"));
	EXPECT_FALSE(ComputeHasGLExtension(list, "ARB_multitexture"));
	EXPECT_FALSE(ComputeHasGLExtension(list, ""));
	EXPECT_FALSE(ComputeHasGLExtension("", "GL_KHR_debug"));
	EXPECT_TRUE(ComputeHasGLExtension("GL_ARB_clip_control_extra GL_ARB_clip_control", "GL_ARB_clip_control"));
}

TEST(GLApi, ClipControlIsEitherExtension)
{
	EXPECT_TRUE(ComputeHasClipControl("GL_KHR_debug GL_ARB_clip_control"));
	EXPECT_TRUE(ComputeHasClipControl("GL_EXT_clip_control"));
	EXPECT_FALSE(ComputeHasClipControl("GL_KHR_debug"));
}

TEST(GLApi, ShadersDeclareTheContextsGLSL)
{
	EXPECT_EQ(450, ComputeGLSLVersion(4, 6));
	EXPECT_EQ(450, ComputeGLSLVersion(4, 5));
	EXPECT_EQ(450, ComputeGLSLVersion(5, 0));
	EXPECT_EQ(440, ComputeGLSLVersion(4, 4));
	EXPECT_EQ(430, ComputeGLSLVersion(4, 3));
}

// [Doruk-Aksoy] Diligent's GL device mirrors a rect's rows in its target, so the rect it is given is mirrored first and lands where Vulkan's does.
TEST(GLApi, RectsAreMirroredOnlyWhereRowsCountFromTheBottom)
{
	const RowSpan vk = ComputeApiRows(10, 50, 200, false);
	EXPECT_EQ(10, vk.top);
	EXPECT_EQ(50, vk.bottom);
	const RowSpan gl = ComputeApiRows(10, 50, 200, true);
	EXPECT_EQ(150, gl.top);
	EXPECT_EQ(190, gl.bottom);
	// [Doruk-Aksoy] Diligent's own mirror (its glBottom = height - bottom) gives back the rows asked for.
	EXPECT_EQ(10, 200 - gl.bottom);
	const RowSpan whole = ComputeApiRows(0, 200, 200, true);
	EXPECT_EQ(0, whole.top);
	EXPECT_EQ(200, whole.bottom);
}

TEST(GLApi, ViewportsAreMirroredTheSameWay)
{
	EXPECT_FLOAT_EQ(10.f, ComputeApiViewportTop(10.f, 40.f, 200.f, false));
	EXPECT_FLOAT_EQ(150.f, ComputeApiViewportTop(10.f, 40.f, 200.f, true));
	// [Doruk-Aksoy] Diligent's BottomLeftY = height - (top + h) is then the top asked for.
	EXPECT_FLOAT_EQ(10.f, 200.f - (ComputeApiViewportTop(10.f, 40.f, 200.f, true) + 40.f));
	EXPECT_FLOAT_EQ(0.f, ComputeApiViewportTop(0.f, 200.f, 200.f, true));
}

TEST(GLApi, ACombinedSamplerTakesItsTexturesName)
{
	EXPECT_EQ("uTex", ComputeCombinedSamplerName("uTex", "uTex_sampler", false));
	EXPECT_EQ("uMaterials", ComputeCombinedSamplerName("uMaterials", "uMaterials_sampler", false));
	EXPECT_EQ("uTex_uOther_sampler", ComputeCombinedSamplerName("uTex", "uOther_sampler", true));
}

// [Doruk-Aksoy] GL's flipped vertex stage turns winding over, so the front face asked for is turned back there and left alone elsewhere.
TEST(GLApi, TheFrontFaceIsTurnedBackOnlyOnGL)
{
	EXPECT_TRUE(ComputeApiFrontCounterClockwise(false, true));
	EXPECT_FALSE(ComputeApiFrontCounterClockwise(true, true));
	EXPECT_FALSE(ComputeApiFrontCounterClockwise(false, false));
	EXPECT_TRUE(ComputeApiFrontCounterClockwise(true, false));
}

TEST(GLApi, OnlyGLShadersAreToldTheirApi)
{
	EXPECT_EQ("#define FUA_API_GL 1\n#define FUA_LAYER_BINDINGS 1\n", ComputeApiShaderDefines(true));
	EXPECT_EQ("", ComputeApiShaderDefines(false));
}

TEST(GLApi, OnlyX11PresentsTheLinuxGLDevice)
{
	std::string why = "stale";
	EXPECT_TRUE(ComputeGLWindowSystemUsable("x11", why));
	EXPECT_EQ("", why);
	EXPECT_FALSE(ComputeGLWindowSystemUsable("wayland", why));
	EXPECT_NE(std::string::npos, why.find("SDL runs on wayland"));
	EXPECT_NE(std::string::npos, why.find("SDL_VIDEODRIVER=x11"));
	EXPECT_FALSE(ComputeGLWindowSystemUsable("", why));
	EXPECT_NE(std::string::npos, why.find("no video driver"));
}
