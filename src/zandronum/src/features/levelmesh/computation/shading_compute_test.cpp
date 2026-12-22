// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/levelmesh/computation/shading_compute.h"

#include <gtest/gtest.h>
#include <cmath>

using namespace zx::levelmesh;

namespace {

// [Doruk-Aksoy] Zandronum's old stock settings: light mode 3, ambient 20, fog mode 1, distfog 70, no level fog.
ShadingEnv Env()
{
	ShadingEnv e = {};
	e.lightMode = 3; e.ambient = 20; e.fogMode = 1; e.distFog = 70;
	return e;
}

ShadingInput Surface(int light, int rel = 0)
{
	ShadingInput in = {};
	in.lightLevel = light; in.fogLevel = light; in.relLight = rel; in.lightColor = 0xffffff;
	return in;
}

const float kScale = -1.442692f / 64000.f;

} // namespace

TEST(Shading, LightZeroStaysDarkWhateverTheAmbient)
{
	EXPECT_EQ(ComputeLightLevel(0, 16, false, Env()), 0);
	EXPECT_EQ(ComputeLightLevel(-4, 16, false, Env()), 0);
}

// [Doruk-Aksoy] Mode 3 read 9 against UZDoom's 5 near the eye at light 64 and 33 against 36 at light 128, from GZDoom's curve before ad2993950a.
TEST(Shading, TheDarkCurveIsUZDoomsCalcLightLevel)
{
	EXPECT_EQ(ComputeLightLevel(182, 0, false, Env()), 173);   // [Doruk-Aksoy] 192 - 10 * 1.87
	EXPECT_EQ(ComputeLightLevel(128, 0, false, Env()), 72);
	EXPECT_EQ(ComputeLightLevel(101, 0, false, Env()), 22);
	EXPECT_EQ(ComputeLightLevel(101, -5, false, Env()), 20);   // [Doruk-Aksoy] below 20 only a fifth of the rest: 20 + (17 - 20) / 5
	EXPECT_EQ(ComputeLightLevel(101, -10, false, Env()), 19);
	EXPECT_EQ(ComputeLightLevel(100, 0, false, Env()), 20);    // [Doruk-Aksoy] a fifth at 100 and under
	EXPECT_EQ(ComputeLightLevel(64, 0, false, Env()), 12);
	EXPECT_EQ(ComputeLightLevel(64, -16, false, Env()), 9);
	EXPECT_EQ(ComputeLightLevel(3, 0, false, Env()), 1);       // [Doruk-Aksoy] never 0 for a lit sector
	EXPECT_EQ(ComputeLightLevel(200, 0, false, Env()), 200);   // [rc4l] at or above 192 the curve leaves it alone
	EXPECT_EQ(ComputeLightLevel(100, 0, true, Env()), 100);    // [rc4l] and a weapon is never curved
	ShadingEnv doom = Env(); doom.lightMode = 2;
	EXPECT_EQ(ComputeLightLevel(64, 0, false, doom), 12);
	ShadingEnv flat = Env(); flat.lightMode = 0;
	EXPECT_EQ(ComputeLightLevel(100, 0, false, flat), 100);
	// [Doruk-Aksoy] Software lighting takes the curve only under a blend factor, as UZDoom's darklightmode.
	ShadingEnv soft = Env(); soft.lightMode = 8;
	EXPECT_EQ(ComputeLightLevel(64, 0, false, soft), 64);
	EXPECT_EQ(ComputeLightLevel(64, 0, false, soft, 10), 12);
}

// [Doruk-Aksoy] UZDoom has had no ambient floor since GZDoom 36f87b7135, so a dark light stays dark and only clamps at 1.
TEST(Shading, NoAmbientFloorOnlyAClampAtOne)
{
	ShadingEnv e = Env(); e.lightMode = 0; e.ambient = 40;
	EXPECT_EQ(ComputeLightLevel(10, -16, false, e), 1);
	EXPECT_EQ(ComputeLightLevel(10, 16, false, e), 26);
	e.lightMode = 8;
	EXPECT_EQ(ComputeLightLevel(10, -16, false, e), 1);
	EXPECT_EQ(ComputeLightLevel(250, 16, false, e), 255);
}

TEST(Shading, LightColorScalesMixesOrPassesThrough)
{
	int r, g, b;
	ComputeLightColor(128, 0xff8040, 0, 3, r, g, b);
	EXPECT_EQ(r, 255 * 128 / 255); EXPECT_EQ(g, 0x80 * 128 / 255); EXPECT_EQ(b, 0x40 * 128 / 255);
	ComputeLightColor(100, 0x204060, 64, 3, r, g, b);
	EXPECT_EQ(r, (100 * 191 + 0x20 * 64) / 255); EXPECT_EQ(g, (100 * 191 + 0x40 * 64) / 255); EXPECT_EQ(b, (100 * 191 + 0x60 * 64) / 255);
	ComputeLightColor(10, 0x123456, 64, 8, r, g, b);
	EXPECT_EQ(r, 0x12); EXPECT_EQ(g, 0x34); EXPECT_EQ(b, 0x56);
}

TEST(Shading, DistFogTablesFollowGLsFormulas)
{
	EXPECT_EQ(ComputeDistFog(70, false, 0), (float)(35 + 70));
	EXPECT_EQ(ComputeDistFog(70, false, 100), (float)(35 + 70 * 64 / 164));
	EXPECT_EQ(ComputeDistFog(70, false, 200), (float)(35 - 35 * 36 / 66));
	EXPECT_EQ(ComputeDistFog(70, false, 240), 0.f);
	EXPECT_EQ(ComputeDistFog(70, true, 100), 6.f + 35 + 70 * 28 / 48);
	EXPECT_EQ(ComputeDistFog(70, true, 150), (216.f - 150) / 88.f * 70 / 10);
	EXPECT_EQ(ComputeDistFog(70, true, 220), 0.f);
}

TEST(Shading, FogDensityFollowsTheLevelsRules)
{
	ShadingEnv e = Env();
	e.lightMode = 4;
	EXPECT_EQ(ComputeFogDensity(100, 0, 0, e), 18.f);   // [rc4l] Legacy's default when the level sets none
	e.fogDensity = 40;
	EXPECT_EQ(ComputeFogDensity(100, 0, 0, e), 40.f);
	e = Env();
	EXPECT_EQ(ComputeFogDensity(300, 0, 0, e), ComputeDistFog(70, true, 255));   // [rc4l] black fog, light clamped into the table
	e.lightMode = 0;
	EXPECT_EQ(ComputeFogDensity(100, 0, 0, e), ComputeDistFog(70, false, 100));
	e.lightMode = 8;
	EXPECT_EQ(ComputeFogDensity(100, 0, 0, e), 0.f);
	e = Env(); e.outsideFogDensity = 50; e.outsideFogColor = 0x00102030;
	EXPECT_EQ(ComputeFogDensity(100, 0xff102030, 0, e), 50.f);   // [rc4l] the fade's alpha does not count
	e.outsideFogColor = 0xff102030;                           // [rc4l] an outside fog marked unset does not apply
	EXPECT_EQ(ComputeFogDensity(100, 0x102030, 0, e), 155.f);
	e.fogDensity = 24;
	EXPECT_EQ(ComputeFogDensity(100, 0x102030, 0, e), 24.f);
	e.fogDensity = 0;
	EXPECT_EQ(ComputeFogDensity(240, 0x102030, 0, e), 30.f);
	EXPECT_EQ(ComputeFogDensity(250, 0x102030, 0, e), 0.f);
}

TEST(Shading, ASectorsOwnFogDensityBeatsEveryRuleButLegacyLightMode)
{
	ShadingEnv e = Env();
	e.fogDensity = 24; e.outsideFogDensity = 50; e.outsideFogColor = 0x00102030;
	EXPECT_EQ(ComputeFogDensity(100, 0x102030, 64, e), 64.f);   // [Doruk-Aksoy] over the outside fog and the level's density
	EXPECT_EQ(ComputeFogDensity(250, 0x405060, 64, e), 64.f);   // [Doruk-Aksoy] a bright sector's coloured fog is no longer clear
	EXPECT_EQ(ComputeFogDensity(100, 0, 64, e), 64.f);          // [Doruk-Aksoy] black fog too, in place of the distance table
	e.lightMode = 8;
	EXPECT_EQ(ComputeFogDensity(100, 0, 64, e), 64.f);
	e.lightMode = 4;
	EXPECT_EQ(ComputeFogDensity(100, 0x102030, 64, e), 24.f);   // [Doruk-Aksoy] DoomLegacy light mode keeps the level's
	ShadingInput in = Surface(128);
	in.fadeColor = 0x102030; in.fogDensity = 100;
	e = Env();
	EXPECT_FLOAT_EQ(ComputeShading(in, e).fogDensity, 100.f * kScale);
	e.inSkybox = true;
	EXPECT_FLOAT_EQ(ComputeShading(in, e).fogDensity, 150.f * kScale);   // [Doruk-Aksoy] half as dense again in a skybox, as UZDoom's SetFog
}

TEST(Shading, AnOrdinarySurfaceIsLitAndFoggedToBlack)
{
	ShadingInput in = Surface(160, 16);
	in.desaturation = 12;
	const Shading s = ComputeShading(in, Env());
	const int l = ComputeLightLevel(160, 16, false, Env());
	EXPECT_EQ(s.r, l / 255.f); EXPECT_EQ(s.g, l / 255.f); EXPECT_EQ(s.b, l / 255.f);
	EXPECT_EQ(s.desaturation, 12);
	EXPECT_EQ(s.softLight, -1.f);
	EXPECT_EQ(s.fogColor, 0u);
	EXPECT_EQ(s.fogDensity, ComputeDistFog(70, true, 160) * kScale);
	EXPECT_EQ(s.fogMode, 1);
}

// [Doruk-Aksoy] Mode 2 drew exactly as mode 3 against UZDoom's, whose near floor at light 128 read 49 to our 33.
TEST(Shading, DoomModeWithBlackFogCarriesItsNearLightCode)
{
	EXPECT_EQ(ComputeDoomNearLight(0, 128), -1.f);
	EXPECT_EQ(ComputeDoomNearLight(-5, 128), -1.f);
	EXPECT_EQ(ComputeDoomNearLight(33, 128), -(2.f + 128.f + 256.f * 33.f));
	EXPECT_EQ(ComputeDoomNearLight(300, -9), -(2.f + 0.f + 256.f * 255.f));
	ShadingEnv doom = Env(); doom.lightMode = 2;
	const ShadingInput in = Surface(128);
	Shading s = ComputeShading(in, doom);
	EXPECT_EQ(s.softLight, ComputeDoomNearLight(ComputeLightLevel(128, 0, false, doom), 128));
	EXPECT_EQ(s.fogMode, 1);
	// [Doruk-Aksoy] An added-on surface brightens too, as UZDoom decides before turning its fog black.
	ShadingInput added = in; added.additive = true;
	EXPECT_EQ(ComputeShading(added, doom).softLight, s.softLight);
	// [Doruk-Aksoy] Not with coloured fog, without fog, under a fixed colormap, or in mode 3.
	ShadingInput coloured = in; coloured.fadeColor = 0x102030;
	EXPECT_EQ(ComputeShading(coloured, doom).softLight, -1.f);
	ShadingEnv noFog = doom; noFog.fogMode = 0;
	EXPECT_EQ(ComputeShading(in, noFog).softLight, -1.f);
	ShadingEnv fixed = doom; fixed.fixedColormap = true;
	EXPECT_EQ(ComputeShading(in, fixed).softLight, -1.f);
	EXPECT_EQ(ComputeShading(in, Env()).softLight, -1.f);
	EXPECT_EQ(ComputeShading(Surface(0), doom).softLight, -1.f);
}

// [Doruk-Aksoy] The code decodes to gl_SetShaderLight's own factor and distance, which fua_shading_check holds GL's to.
TEST(Shading, ANearLightCodeDecodesToGLsFactorAndDistance)
{
	float f = 0.f, d = 0.f;
	ComputeDoomNearParms(-1.f, f, d);
	EXPECT_EQ(f, 1.f); EXPECT_EQ(d, 0.f);
	// [Doruk-Aksoy] Sector 64 curved to 33: below the 96 threshold, so a shorter reach and the threshold over the level.
	ComputeDoomNearParms(ComputeDoomNearLight(33, 64), f, d);
	EXPECT_EQ(d, 128.f + 64.f * 256.f / 96.f / 2.f);
	EXPECT_EQ(f, 1.f + ((96.f / 33.f) - 1.f) * 0.75f);
	ComputeDoomNearParms(ComputeDoomNearLight(150, 200), f, d);
	EXPECT_EQ(d, 256.f);
	EXPECT_EQ(f, 1.f + ((200.f / 150.f) - 1.f) * 0.75f);
	// [Doruk-Aksoy] A level equal to its sector light brightens nothing, so its distance is 0.
	ComputeDoomNearParms(ComputeDoomNearLight(200, 200), f, d);
	EXPECT_EQ(f, 1.f); EXPECT_EQ(d, 0.f);
}

TEST(Shading, ColouredFogIsNegativeAndAdditiveFogsToBlack)
{
	ShadingInput in = Surface(128);
	in.fadeColor = 0x40102030;
	Shading s = ComputeShading(in, Env());
	EXPECT_EQ(s.fogColor, 0x102030u);
	EXPECT_EQ(s.fogMode, -1);
	EXPECT_EQ(s.fogDensity, 127.f * kScale);
	in.additive = true;
	s = ComputeShading(in, Env());
	EXPECT_EQ(s.fogColor, 0u);
	EXPECT_EQ(s.fogMode, 1);
}

TEST(Shading, NoFogOrFogModeZeroStoresGLsNegativeZero)
{
	ShadingInput in = Surface(128);
	in.noFog = true;
	Shading s = ComputeShading(in, Env());
	EXPECT_EQ(s.fogMode, 0);
	EXPECT_TRUE(std::signbit(s.fogDensity));
	EXPECT_EQ(s.fogDensity, 0.f);
	ShadingEnv e = Env(); e.fogMode = 0;
	s = ComputeShading(Surface(128), e);
	EXPECT_EQ(s.fogMode, 0);
	EXPECT_EQ(s.fogColor, 0u);
}

TEST(Shading, AFadeTableFogsEverythingGrey)
{
	ShadingEnv e = Env(); e.fadeTable = true;
	ShadingInput in = Surface(200);
	in.noFog = true;
	const Shading s = ComputeShading(in, e);
	EXPECT_EQ(s.fogColor, 0x808080u);
	EXPECT_EQ(s.fogDensity, 70.f * kScale);
	EXPECT_EQ(s.fogMode, -1);
}

TEST(Shading, AFixedColormapIsWhiteUnfoggedAndFullBright)
{
	ShadingEnv e = Env(); e.fixedColormap = true; e.lightMode = 8;
	ShadingInput in = Surface(40);
	in.lightColor = 0x102030; in.desaturation = 9; in.fadeColor = 0x203040;
	const Shading s = ComputeShading(in, e);
	EXPECT_EQ(s.r, 1.f); EXPECT_EQ(s.g, 1.f); EXPECT_EQ(s.b, 1.f);
	EXPECT_EQ(s.desaturation, 0);
	EXPECT_EQ(s.softLight, 1.f);
	EXPECT_EQ(s.fogMode, 0);
}

TEST(Shading, ASkyboxThickensTheFogByHalf)
{
	ShadingEnv e = Env(); e.inSkybox = true; e.fogDensity = 40;
	ShadingInput in = Surface(128);
	in.fadeColor = 0x102030;
	EXPECT_EQ(ComputeShading(in, e).fogDensity, 60.f * kScale);
}

TEST(Shading, SoftwareLightingCarriesTheLevelAndBrightFogRaisesIt)
{
	ShadingEnv e = Env(); e.lightMode = 8;
	ShadingInput in = Surface(100, 20);
	in.fadeColor = 0x102030;
	EXPECT_EQ(ComputeShading(in, e).softLight, 120 / 255.f);
	e.brightFog = true;
	EXPECT_EQ(ComputeShading(in, e).softLight, 1.f);
	in.additive = true;   // [rc4l] black fog is not bright fog
	EXPECT_EQ(ComputeShading(in, e).softLight, 120 / 255.f);
}

// [Doruk-Aksoy] GLSprite::Draw fogs at the sector's light, a byte, whatever the sprite's own; under black fog the sprite's own comes back.
TEST(ComputeSpriteFogLevel, TheSectorsLightUnlessTheFogIsBlack)
{
	EXPECT_EQ(64, ComputeSpriteFogLevel(64, 255, 0x00203060));
	EXPECT_EQ(64, ComputeSpriteFogLevel(64, 255, 0xff203060));   // [Doruk-Aksoy] the fade's alpha is not its colour
	EXPECT_EQ(255, ComputeSpriteFogLevel(64, 255, 0xff000000));  // [Doruk-Aksoy] black fog, as gl_isBlack reads it
	EXPECT_EQ(144, ComputeSpriteFogLevel(64, 144, 0));
	EXPECT_EQ(0, ComputeSpriteFogLevel(-12, 255, 0x102030));
	EXPECT_EQ(255, ComputeSpriteFogLevel(300, 96, 0x102030));
}

// [Doruk-Aksoy] A Bright sprite in a dark room's coloured fog is lit at 255 but fogged by the room's 64, where fogging at its own 255 left it unfogged.
TEST(Shading, ABrightSpriteFogsAtItsSectorsLight)
{
	ShadingInput in = Surface(255);
	in.fadeColor = 0x203060;
	EXPECT_EQ(ComputeShading(in, Env()).fogMode, 0);
	in.fogLevel = ComputeSpriteFogLevel(64, 255, in.fadeColor);
	const Shading s = ComputeShading(in, Env());
	EXPECT_EQ(s.r, 1.f); EXPECT_EQ(s.g, 1.f); EXPECT_EQ(s.b, 1.f);
	EXPECT_EQ(s.fogMode, -1);
	EXPECT_EQ(s.fogColor, 0x203060u);
	EXPECT_EQ(s.fogDensity, 191.f * kScale);
}

// [rc4l] Changing the light mode mid-level left every baked surface in the old one, a 3D floor's bands included.
TEST(ComputeSameLevelShading, EverySettingButTheFixedColormapAndSkybox)
{
	ShadingEnv a;
	a.lightMode = 3; a.ambient = 0; a.fogMode = 1; a.distFog = 70; a.fixedColormap = false; a.fadeTable = false;
	a.inSkybox = false; a.brightFog = true; a.fogDensity = 0; a.outsideFogDensity = 0; a.outsideFogColor = 0xff000000;
	ShadingEnv b = a;
	EXPECT_TRUE(ComputeSameLevelShading(a, b));
	b.fixedColormap = true; b.inSkybox = true;
	EXPECT_TRUE(ComputeSameLevelShading(a, b));
	const auto differs = [&](void (*edit)(ShadingEnv &)) { ShadingEnv c = a; edit(c); return !ComputeSameLevelShading(a, c); };
	EXPECT_TRUE(differs([](ShadingEnv &e) { e.lightMode = 8; }));
	EXPECT_TRUE(differs([](ShadingEnv &e) { e.ambient = 16; }));
	EXPECT_TRUE(differs([](ShadingEnv &e) { e.fogMode = 2; }));
	EXPECT_TRUE(differs([](ShadingEnv &e) { e.distFog = 20; }));
	EXPECT_TRUE(differs([](ShadingEnv &e) { e.fadeTable = true; }));
	EXPECT_TRUE(differs([](ShadingEnv &e) { e.brightFog = false; }));
	EXPECT_TRUE(differs([](ShadingEnv &e) { e.fogDensity = 30; }));
	EXPECT_TRUE(differs([](ShadingEnv &e) { e.outsideFogDensity = 30; }));
	EXPECT_TRUE(differs([](ShadingEnv &e) { e.outsideFogColor = 0x00102030; }));
}

TEST(ComputeSameShadingInput, EveryFieldCounts)
{
	ShadingInput a;
	a.lightLevel = 160; a.fogLevel = 160; a.relLight = 16; a.lightColor = 0xffffff; a.fadeColor = 0; a.blendFactor = 0; a.desaturation = 0; a.fogDensity = 0;
	a.noFog = false; a.additive = false;
	EXPECT_TRUE(ComputeSameShadingInput(a, a));
	const auto differs = [&](void (*edit)(ShadingInput &)) { ShadingInput c = a; edit(c); return !ComputeSameShadingInput(a, c); };
	EXPECT_TRUE(differs([](ShadingInput &i) { i.lightLevel = 161; }));
	EXPECT_TRUE(differs([](ShadingInput &i) { i.fogLevel = 64; }));
	EXPECT_TRUE(differs([](ShadingInput &i) { i.relLight = 0; }));
	EXPECT_TRUE(differs([](ShadingInput &i) { i.lightColor = 0xff0000; }));
	EXPECT_TRUE(differs([](ShadingInput &i) { i.fadeColor = 0x202020; }));
	EXPECT_TRUE(differs([](ShadingInput &i) { i.blendFactor = 1; }));
	EXPECT_TRUE(differs([](ShadingInput &i) { i.desaturation = 31; }));
	EXPECT_TRUE(differs([](ShadingInput &i) { i.fogDensity = 40; }));
	EXPECT_TRUE(differs([](ShadingInput &i) { i.noFog = true; }));
	EXPECT_TRUE(differs([](ShadingInput &i) { i.additive = true; }));
}
