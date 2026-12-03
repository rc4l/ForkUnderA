// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/hwrender/computation/backendchoice_compute.h"

using namespace zx::hwrender;

namespace {

// [Doruk-Aksoy] A build's APIs, in BackendApi's order.
BuiltApis Built(bool vulkan, bool webgpu, bool opengl)
{
	BuiltApis b;
	b.has[kBackendApiVulkan] = vulkan;
	b.has[kBackendApiWebGPU] = webgpu;
	b.has[kBackendApiOpenGL] = opengl;
	return b;
}

const BuiltApis kDesktop = Built(true, false, true);
const BuiltApis kAll = Built(true, true, true);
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
	EXPECT_EQ(kBackendApiVulkan, ComputeArgBackendApi(true, true, true, true));
	EXPECT_EQ(kBackendApiOpenGL, ComputeArgBackendApi(false, true, true, false));
	EXPECT_EQ(kBackendApiWebGPU, ComputeArgBackendApi(false, false, true, false));
	EXPECT_EQ(-1, ComputeArgBackendApi(false, false, false, false));
}

// [Doruk-Aksoy] The retired -gl asks for the OpenGL renderer that replaced GL (Legacy), below -vulkan as -opengl is.
TEST(BackendChoice, TheRetiredGLArgumentAsksForOpenGL)
{
	EXPECT_EQ(kBackendApiOpenGL, ComputeArgBackendApi(false, false, false, true));
	EXPECT_EQ(kBackendApiOpenGL, ComputeArgBackendApi(false, false, true, true));
	EXPECT_EQ(kBackendApiVulkan, ComputeArgBackendApi(true, false, false, true));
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
