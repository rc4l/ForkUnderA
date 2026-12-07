// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/hwrender/computation/backendchoice_compute.h"

using namespace zx::hwrender;

namespace {

// [Doruk-Aksoy] A build's APIs, in BackendApi's order.
BuiltApis Built(bool vulkan, bool webgpu, bool opengl, bool d3d12 = false, bool d3d11 = false)
{
	BuiltApis b;
	b.has[kBackendApiVulkan] = vulkan;
	b.has[kBackendApiWebGPU] = webgpu;
	b.has[kBackendApiOpenGL] = opengl;
	b.has[kBackendApiD3D12] = d3d12;
	b.has[kBackendApiD3D11] = d3d11;
	return b;
}

// [Doruk-Aksoy] The APIs a command line names, in BackendApi's order.
AskedApis Asked(bool vulkan, bool webgpu, bool opengl, bool d3d12 = false, bool d3d11 = false)
{
	const BuiltApis b = Built(vulkan, webgpu, opengl, d3d12, d3d11);
	AskedApis a;
	for (int i = 0; i < kBackendApiCount; i++) a.named[i] = b.has[i];
	return a;
}

const BuiltApis kDesktop = Built(true, false, true);
const BuiltApis kAll = Built(true, true, true);
const BuiltApis kWindows = Built(true, false, true, true, true);
const BuiltApis kBrowser = Built(false, true, false);
const BuiltApis kNone = Built(false, false, false);

} // namespace

// [rc4l] An unknown value from a hand-edited config is Vulkan.
TEST(BackendChoice, AnUnknownSettingIsVulkan)
{
	EXPECT_EQ(kBackendApiVulkan, ComputeApiForVidBackend(7));
	EXPECT_EQ(kBackendApiVulkan, ComputeApiForVidBackend(kVidBackendVulkan));
}

// [Doruk-Aksoy] -vulkan wins over -opengl, which wins over -webgpu, and no argument asks for none.
TEST(BackendChoice, TheCommandLineNamesOneApi)
{
	EXPECT_EQ(kBackendApiVulkan, ComputeArgBackendApi(Asked(true, true, true, true, true), true));
	EXPECT_EQ(kBackendApiOpenGL, ComputeArgBackendApi(Asked(false, true, true), false));
	EXPECT_EQ(kBackendApiWebGPU, ComputeArgBackendApi(Asked(false, true, false), false));
	EXPECT_EQ(-1, ComputeArgBackendApi(Asked(false, false, false), false));
}

// [Doruk-Aksoy] -d3d12 and -d3d11 rank below -vulkan and -opengl, Direct3D 12 first, and above -webgpu.
TEST(BackendChoice, TheCommandLineRanksDirect3DBelowOpenGL)
{
	EXPECT_EQ(kBackendApiD3D12, ComputeArgBackendApi(Asked(false, true, false, true, true), false));
	EXPECT_EQ(kBackendApiD3D11, ComputeArgBackendApi(Asked(false, true, false, false, true), false));
	EXPECT_EQ(kBackendApiOpenGL, ComputeArgBackendApi(Asked(false, false, true, true, true), false));
	EXPECT_EQ(kBackendApiOpenGL, ComputeArgBackendApi(Asked(false, false, false, true), true));
}

// [Doruk-Aksoy] The retired -gl asks for the OpenGL renderer that replaced GL (Legacy), below -vulkan as -opengl is.
TEST(BackendChoice, TheRetiredGLArgumentAsksForOpenGL)
{
	EXPECT_EQ(kBackendApiOpenGL, ComputeArgBackendApi(Asked(false, false, false), true));
	EXPECT_EQ(kBackendApiOpenGL, ComputeArgBackendApi(Asked(false, true, false), true));
	EXPECT_EQ(kBackendApiVulkan, ComputeArgBackendApi(Asked(true, false, false), true));
}

// [Doruk-Aksoy] Each API's vid_backend value names it back, so the setting round-trips every API.
TEST(BackendChoice, EachApiHasItsOwnSetting)
{
	for (int i = 0; i < kBackendApiCount; i++)
		EXPECT_EQ(i, ComputeApiForVidBackend(ComputeVidBackendForApi((BackendApi)i)));
	EXPECT_EQ(kVidBackendD3D12, ComputeVidBackendForApi(kBackendApiD3D12));
	EXPECT_EQ(kVidBackendD3D11, ComputeVidBackendForApi(kBackendApiD3D11));
	EXPECT_EQ(kBackendApiVulkan, ComputeApiForVidBackend(kVidBackendRetiredGL));
}

// [rc4l] A desktop build with all three draws on Vulkan unless the setting or an argument asks for another, and an argument wins over the setting.
TEST(BackendChoice, AnotherApiIsChosenOnlyWhenAskedFor)
{
	EXPECT_EQ(kBackendApiVulkan, ComputeBackendApi(kVidBackendVulkan, -1, kAll));
	EXPECT_EQ(kBackendApiWebGPU, ComputeBackendApi(kVidBackendWebGPU, -1, kAll));
	EXPECT_EQ(kBackendApiOpenGL, ComputeBackendApi(kVidBackendOpenGL, -1, kAll));
	EXPECT_EQ(kBackendApiWebGPU, ComputeBackendApi(kVidBackendVulkan, kBackendApiWebGPU, kAll));
	EXPECT_EQ(kBackendApiOpenGL, ComputeBackendApi(kVidBackendVulkan, kBackendApiOpenGL, kAll));
	EXPECT_EQ(kBackendApiVulkan, ComputeBackendApi(kVidBackendOpenGL, kBackendApiVulkan, kAll));
}

// [Doruk-Aksoy] An argument or setting for an API the build lacks falls to the setting, then to the first built.
TEST(BackendChoice, AnApiNotBuiltFallsBack)
{
	EXPECT_EQ(kBackendApiOpenGL, ComputeBackendApi(kVidBackendOpenGL, kBackendApiWebGPU, kDesktop));
	EXPECT_EQ(kBackendApiVulkan, ComputeBackendApi(kVidBackendWebGPU, -1, kDesktop));
	EXPECT_EQ(kBackendApiOpenGL, ComputeBackendApi(kVidBackendVulkan, -1, Built(false, true, true)));
	// [Doruk-Aksoy] An argument out of range is no argument.
	EXPECT_EQ(kBackendApiVulkan, ComputeBackendApi(kVidBackendVulkan, kBackendApiCount, kAll));
	EXPECT_EQ(kBackendApiVulkan, ComputeBackendApi(kVidBackendOpenGL, -1, kNone));
}

// [rc4l] A build with one API draws on it whatever was asked: the browser's has only WebGPU, a desktop one without Dawn and GL only Vulkan.
TEST(BackendChoice, ABuildWithOneApiUsesIt)
{
	EXPECT_EQ(kBackendApiWebGPU, ComputeBackendApi(kVidBackendVulkan, kBackendApiVulkan, kBrowser));
	EXPECT_EQ(kBackendApiVulkan, ComputeBackendApi(kVidBackendWebGPU, kBackendApiWebGPU, Built(true, false, false)));
}

// [rc4l] A browser's build draws only with WebGPU, so it starts there and a config from before reads WebGPU too.
TEST(BackendChoice, ABuildWithOnlyWebGPUAlwaysReadsWebGPU)
{
	EXPECT_EQ(kVidBackendWebGPU, ComputeVidBackendFor(kVidBackendVulkan, kBrowser));
	EXPECT_EQ(kVidBackendWebGPU, ComputeVidBackendFor(kVidBackendRetiredGL, kBrowser));
	EXPECT_EQ(kVidBackendWebGPU, ComputeVidBackendFor(kVidBackendOpenGL, kBrowser));
	EXPECT_FALSE(ComputeVidBackendChoosable(kBrowser));
}

TEST(BackendChoice, ADesktopBuildKeepsTheChoiceItCanHonour)
{
	EXPECT_EQ(kVidBackendVulkan, ComputeVidBackendFor(kVidBackendVulkan, kDesktop));
	EXPECT_EQ(kVidBackendOpenGL, ComputeVidBackendFor(kVidBackendOpenGL, kDesktop));
	EXPECT_EQ(kVidBackendWebGPU, ComputeVidBackendFor(kVidBackendWebGPU, kAll));
	EXPECT_TRUE(ComputeVidBackendChoosable(kDesktop));
	EXPECT_TRUE(ComputeVidBackendChoosable(kAll));
	EXPECT_TRUE(ComputeVidBackendChoosable(Built(false, true, true)));
}

// [rc4l] An API asked for where it is not built is Vulkan, as a Mac's config naming OpenGL reads.
TEST(BackendChoice, AnApiWithoutItIsVulkan)
{
	EXPECT_EQ(kVidBackendVulkan, ComputeVidBackendFor(kVidBackendWebGPU, kDesktop));
	EXPECT_EQ(kVidBackendVulkan, ComputeVidBackendFor(kVidBackendOpenGL, Built(true, false, false)));
}

// [Doruk-Aksoy] A config that chose GL (Legacy) reads the OpenGL renderer that replaced it, or Vulkan where OpenGL is not built.
TEST(BackendChoice, TheRetiredGLSettingReadsOpenGL)
{
	EXPECT_EQ(kVidBackendOpenGL, ComputeVidBackendFor(kVidBackendRetiredGL, kDesktop));
	EXPECT_EQ(kVidBackendVulkan, ComputeVidBackendFor(kVidBackendRetiredGL, Built(true, false, false)));
	EXPECT_EQ(kVidBackendVulkan, ComputeVidBackendFor(kVidBackendRetiredGL, kNone));
	EXPECT_TRUE(ComputeVidBackendChoosable(kNone));
}

// [Doruk-Aksoy] Linux's GL device attaches to a context the engine makes on its window, which SDL makes only on a window made for GL.
TEST(BackendChoice, OnlyOpenGLWhereTheAppMakesTheContextNeedsAGLWindow)
{
	EXPECT_TRUE(ComputeBackendWindowNeedsGL(kBackendApiOpenGL, true));
	EXPECT_FALSE(ComputeBackendWindowNeedsGL(kBackendApiOpenGL, false));
	EXPECT_FALSE(ComputeBackendWindowNeedsGL(kBackendApiVulkan, true));
	EXPECT_FALSE(ComputeBackendWindowNeedsGL(kBackendApiWebGPU, true));
}

// [Doruk-Aksoy] With GL (Legacy) gone, a device that cannot start falls to the other desktop API, and nothing stands behind the last.
TEST(BackendChoice, AFailedDeviceFallsToTheOtherDesktopApi)
{
	BackendApi order[kBackendApiCount];
	ASSERT_EQ(2, ComputeFallbackApis(kBackendApiVulkan, kDesktop, order));
	EXPECT_EQ(kBackendApiVulkan, order[0]);
	EXPECT_EQ(kBackendApiOpenGL, order[1]);
	ASSERT_EQ(2, ComputeFallbackApis(kBackendApiOpenGL, kAll, order));
	EXPECT_EQ(kBackendApiOpenGL, order[0]);
	EXPECT_EQ(kBackendApiVulkan, order[1]);
	// [Doruk-Aksoy] WebGPU is tried only when chosen, then the desktop APIs the build has.
	ASSERT_EQ(3, ComputeFallbackApis(kBackendApiWebGPU, kAll, order));
	EXPECT_EQ(kBackendApiWebGPU, order[0]);
	EXPECT_EQ(1, ComputeFallbackApis(kBackendApiWebGPU, kBrowser, order));
	EXPECT_EQ(1, ComputeFallbackApis(kBackendApiVulkan, Built(true, true, false), order));
}

// [Doruk-Aksoy] On Windows a failed device falls through Vulkan, OpenGL, Direct3D 12 then Direct3D 11, skipping the one that failed.
TEST(BackendChoice, AFailedDeviceOnWindowsFallsThroughDirect3D)
{
	BackendApi order[kBackendApiCount];
	ASSERT_EQ(4, ComputeFallbackApis(kBackendApiD3D11, kWindows, order));
	EXPECT_EQ(kBackendApiD3D11, order[0]);
	EXPECT_EQ(kBackendApiVulkan, order[1]);
	EXPECT_EQ(kBackendApiOpenGL, order[2]);
	EXPECT_EQ(kBackendApiD3D12, order[3]);
	ASSERT_EQ(4, ComputeFallbackApis(kBackendApiVulkan, kWindows, order));
	EXPECT_EQ(kBackendApiD3D12, order[2]);
	EXPECT_EQ(kBackendApiD3D11, order[3]);
}

// [Doruk-Aksoy] Direct3D is chosen when asked and built, a config naming it elsewhere reads Vulkan, and a build with only Direct3D 11 starts there.
TEST(BackendChoice, Direct3DIsChosenWhereBuilt)
{
	EXPECT_EQ(kBackendApiD3D12, ComputeBackendApi(kVidBackendD3D12, -1, kWindows));
	EXPECT_EQ(kBackendApiD3D11, ComputeBackendApi(kVidBackendVulkan, kBackendApiD3D11, kWindows));
	EXPECT_EQ(kBackendApiVulkan, ComputeBackendApi(kVidBackendD3D12, -1, kDesktop));
	EXPECT_EQ(kBackendApiD3D11, ComputeBackendApi(kVidBackendVulkan, -1, Built(false, true, false, false, true)));
	EXPECT_EQ(kVidBackendD3D11, ComputeVidBackendFor(kVidBackendD3D11, kWindows));
	EXPECT_EQ(kVidBackendVulkan, ComputeVidBackendFor(kVidBackendD3D12, kDesktop));
	EXPECT_TRUE(ComputeVidBackendChoosable(Built(false, true, false, true, false)));
	EXPECT_FALSE(ComputeBackendWindowNeedsGL(kBackendApiD3D12, true));
}

// [Doruk-Aksoy] Each API answers to the name its command-line switch has.
TEST(BackendChoice, EachApiHasItsSwitchName)
{
	EXPECT_STREQ("vulkan", ComputeBackendApiArgName(kBackendApiVulkan));
	EXPECT_STREQ("webgpu", ComputeBackendApiArgName(kBackendApiWebGPU));
	EXPECT_STREQ("opengl", ComputeBackendApiArgName(kBackendApiOpenGL));
	EXPECT_STREQ("d3d12", ComputeBackendApiArgName(kBackendApiD3D12));
	EXPECT_STREQ("d3d11", ComputeBackendApiArgName(kBackendApiD3D11));
	EXPECT_STREQ("vulkan", ComputeBackendApiArgName(kBackendApiCount));
}

// [Doruk-Aksoy] A build's APIs by switch name in the order a player is best served by, as dumprenderer tells a test which fallbacks it can walk.
TEST(BackendChoice, TheBuiltApisAreListedByName)
{
	EXPECT_EQ("vulkan,opengl,d3d12,d3d11", ComputeBuiltApiList(kWindows));
	EXPECT_EQ("vulkan,opengl,webgpu", ComputeBuiltApiList(kAll));
	EXPECT_EQ("webgpu", ComputeBuiltApiList(kBrowser));
	EXPECT_EQ("", ComputeBuiltApiList(kNone));
}

// [Doruk-Aksoy] fua_dev_fail_apis fails each API its list names, by whole name in any case, so the fallback can be walked on a machine where every device works.
TEST(BackendChoice, TheDevListFailsTheApisItNames)
{
	EXPECT_TRUE(ComputeDevApiFails("vulkan", kBackendApiVulkan));
	EXPECT_TRUE(ComputeDevApiFails("vulkan,d3d12", kBackendApiD3D12));
	EXPECT_TRUE(ComputeDevApiFails(" OpenGL , d3d11 ", kBackendApiOpenGL));
	EXPECT_TRUE(ComputeDevApiFails("vulkan d3d11", kBackendApiD3D11));
	EXPECT_FALSE(ComputeDevApiFails("vulkan,d3d12", kBackendApiD3D11));
	EXPECT_FALSE(ComputeDevApiFails("d3d1", kBackendApiD3D11));
	EXPECT_FALSE(ComputeDevApiFails("d3d111", kBackendApiD3D11));
	EXPECT_FALSE(ComputeDevApiFails("", kBackendApiVulkan));
	EXPECT_FALSE(ComputeDevApiFails(nullptr, kBackendApiVulkan));
}

// [Doruk-Aksoy] A device that failed to start is let go of, so the next API tried never finds it and draws on another renderer's device.
TEST(BackendChoice, AFailedDeviceLeavesNothingBehind)
{
	int released = 0;
	EXPECT_TRUE(ComputeDeviceOrNothing([]() { return true; }, [&]() { released++; }));
	EXPECT_EQ(0, released);
	EXPECT_FALSE(ComputeDeviceOrNothing([]() { return false; }, [&]() { released++; }));
	EXPECT_EQ(1, released);
}
