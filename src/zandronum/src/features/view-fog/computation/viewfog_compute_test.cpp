// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <math.h>

#include "features/view-fog/computation/viewfog_compute.h"

using namespace zx::viewfog;

namespace {

const int F = kFixedOne;

FogCall Call(int function, std::initializer_list<int> args)
{
	std::vector<int> a(args);
	return ComputeFogCall(function, a.data(), (int)a.size());
}

FogCall SetCall(unsigned rgb, int start, int end, int fade = 0) { return Call(kSetViewFog, { (int)rgb, start * F, end * F, fade }); }

// [Doruk-Aksoy] Halfway between two distances as a fade eases them, in log space.
double LogHalf(double a, double b) { return sqrt((a + 1.0) * (b + 1.0)) - 1.0; }

} // namespace

// [Doruk-Aksoy] The block is 24150 to 24153, and nothing beside it is ours.
TEST(ViewFog, TheFunctionNumbersAreTheReservedBlock)
{
	EXPECT_EQ(24150, kSetViewFog);
	EXPECT_EQ(24151, kSetViewFogChurn);
	EXPECT_EQ(24152, kSetViewFogMode);
	EXPECT_EQ(24153, kClearViewFog);
	EXPECT_TRUE(ComputeIsViewFogFunction(24150));
	EXPECT_TRUE(ComputeIsViewFogFunction(24153));
	EXPECT_FALSE(ComputeIsViewFogFunction(24149));
	EXPECT_FALSE(ComputeIsViewFogFunction(24154));
}

// [Doruk-Aksoy] -1 is everyone's, 0 up a player's, anything past the table none.
TEST(ViewFog, SlotsByPlayer)
{
	FogTable t;
	EXPECT_EQ(&t.everyone, ComputeFogSlot(t, -1));
	EXPECT_EQ(&t.players[3], ComputeFogSlot(t, 3));
	EXPECT_EQ(nullptr, ComputeFogSlot(t, kMaxFogPlayers));
	EXPECT_EQ(nullptr, ComputeFogSlot(t, -2));
	const FogTable &c = t;
	EXPECT_EQ(&c.players[0], ComputeFogSlot(c, 0));
}

// [Doruk-Aksoy] Each function's arguments, its optional ones, and what is refused.
TEST(ViewFog, CallsAreReadAndChecked)
{
	FogCall c = Call(kSetViewFog, { 0x11223344, 128 * F, 256 * F });
	EXPECT_TRUE(c.ok);
	EXPECT_EQ(0x223344u, c.rgb);
	EXPECT_EQ(128 * F, c.start);
	EXPECT_EQ(256 * F, c.end);
	EXPECT_EQ(0, c.fadeTics);
	EXPECT_FALSE(c.activatorOnly);
	c = Call(kSetViewFog, { 0, 0, 0, 20, 1 });
	EXPECT_TRUE(c.ok);
	EXPECT_EQ(20, c.fadeTics);
	EXPECT_TRUE(c.activatorOnly);
	EXPECT_EQ(kFadeRoll, c.fade);
	EXPECT_EQ(kFadeThin, Call(kSetViewFog, { 0, 0, 0, 20, 0, kFadeThin }).fade);
	EXPECT_FALSE(Call(kSetViewFog, { 0, 0, 0, 20, 0, kFadeStyles }).ok);
	EXPECT_FALSE(Call(kSetViewFog, { 0, 0, 0, 20, 0, -1 }).ok);
	EXPECT_FALSE(Call(kSetViewFog, { 0, 0 }).ok);
	EXPECT_FALSE(Call(kSetViewFog, { 0, 2 * F, F }).ok);   // [Doruk-Aksoy] end below start
	EXPECT_FALSE(Call(kSetViewFog, { 0, 0, F, -1 }).ok);

	c = Call(kSetViewFogChurn, { 8 * F, 32 * F, F / 2, 1 });
	EXPECT_TRUE(c.ok);
	EXPECT_EQ(8 * F, c.amplitude);
	EXPECT_EQ(32 * F, c.scale);
	EXPECT_EQ(F / 2, c.speed);
	EXPECT_TRUE(c.activatorOnly);
	EXPECT_FALSE(Call(kSetViewFogChurn, { 8 * F, 32 * F }).ok);
	EXPECT_FALSE(Call(kSetViewFogChurn, { -1, 32 * F, 0 }).ok);
	EXPECT_FALSE(Call(kSetViewFogChurn, { 0, 0, 0 }).ok);
	EXPECT_FALSE(Call(kSetViewFogChurn, { 0, 0, 0, 0 }).activatorOnly);

	c = Call(kSetViewFogMode, { F / 2, kCentreActor, 7, kCurveExp, 1 });
	EXPECT_TRUE(c.ok);
	EXPECT_EQ(F / 2, c.vscale);
	EXPECT_EQ(kCentreActor, c.centre);
	EXPECT_EQ(7, c.tid);
	EXPECT_EQ(kCurveExp, c.curve);
	EXPECT_TRUE(c.activatorOnly);
	// [Doruk-Aksoy] The tid is read only for an actor centre.
	EXPECT_EQ(0, Call(kSetViewFogMode, { F, kCentrePlayer, 7, 0 }).tid);
	EXPECT_FALSE(Call(kSetViewFogMode, { F, 0, 0 }).ok);
	EXPECT_FALSE(Call(kSetViewFogMode, { -1, 0, 0, 0 }).ok);
	EXPECT_FALSE(Call(kSetViewFogMode, { F, -1, 0, 0 }).ok);
	EXPECT_FALSE(Call(kSetViewFogMode, { F, kCentres, 0, 0 }).ok);
	EXPECT_FALSE(Call(kSetViewFogMode, { F, 0, 0, -1 }).ok);
	EXPECT_FALSE(Call(kSetViewFogMode, { F, 0, 0, kCurves }).ok);
	EXPECT_FALSE(Call(kSetViewFogMode, { F, 0, 0, 0 }).activatorOnly);

	c = ComputeFogCall(kClearViewFog, nullptr, 0);
	EXPECT_TRUE(c.ok);
	EXPECT_EQ(0, c.fadeTics);
	EXPECT_FALSE(c.activatorOnly);
	c = Call(kClearViewFog, { 30, 1 });
	EXPECT_EQ(30, c.fadeTics);
	EXPECT_TRUE(c.activatorOnly);
	EXPECT_EQ(kFadeRoll, c.fade);
	EXPECT_EQ(kFadeThin, Call(kClearViewFog, { 30, 0, kFadeThin }).fade);
	EXPECT_FALSE(Call(kClearViewFog, { 30, 0, kFadeStyles }).ok);
	EXPECT_FALSE(Call(kClearViewFog, { 30, 0, -1 }).ok);
	EXPECT_FALSE(Call(kClearViewFog, { -5 }).ok);

	EXPECT_FALSE(Call(24000, { 0, 0, 0 }).ok);
}

// [Doruk-Aksoy] A fog set without a fade stands at once; the same values again change nothing.
// [Doruk-Aksoy] A reference names an actor on one machine only, so a server refuses one as the centre; offline, on a client and with a TID it stands.
TEST(ViewFog, AServerRefusesAReferenceAsTheCentre)
{
	const FogCall ref = Call(kSetViewFogMode, { F, kCentreActor, -1073741827, kCurveExp });
	const FogCall tid = Call(kSetViewFogMode, { F, kCentreActor, 3, kCurveExp });
	EXPECT_TRUE(ComputeFogRefRefused(ref, true));
	EXPECT_FALSE(ComputeFogRefRefused(ref, false));
	EXPECT_FALSE(ComputeFogRefRefused(tid, true));
	// [Doruk-Aksoy] A negative TID above the reference range is a TID, which every machine can look up.
	EXPECT_FALSE(ComputeFogRefRefused(Call(kSetViewFogMode, { F, kCentreActor, -3, kCurveExp }), true));
	EXPECT_FALSE(ComputeFogRefRefused(Call(kSetViewFogMode, { F, kCentrePlayer, -1073741827, kCurveExp }), true));
}

TEST(ViewFog, SetStandsAtOnceAndAgainChangesNothing)
{
	FogSlot s;
	EXPECT_FALSE(ComputeFogDrawn(s, 0));
	EXPECT_TRUE(ComputeApplyFogCall(s, SetCall(0xff0000, 128, 256), 10));
	EXPECT_TRUE(ComputeFogDrawn(s, 10));
	const FogLook l = ComputeFogLookAt(s, 10);
	EXPECT_EQ(1.0, l.r);
	EXPECT_EQ(0.0, l.g);
	EXPECT_EQ(128.0, l.start);
	EXPECT_EQ(256.0, l.end);
	EXPECT_EQ(1.0, l.vscale);
	EXPECT_FALSE(ComputeApplyFogCall(s, SetCall(0xff0000, 128, 256, 40), 12));
	EXPECT_TRUE(ComputeApplyFogCall(s, SetCall(0xff0000, 128, 300), 12));
	EXPECT_FALSE(ComputeApplyFogCall(s, FogCall(), 12));
}

// [Doruk-Aksoy] A fade from no fog rolls in from far away and lands on its values at its last tic.
TEST(ViewFog, FadeRollsInFromFarAndLandsOnTime)
{
	FogSlot s;
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0x000000, 100, 200, 20), 100));
	EXPECT_EQ(kFarDistance, ComputeFogLookAt(s, 100).start);
	EXPECT_EQ(kFarDistance, ComputeFogLookAt(s, 99).end);
	const FogLook half = ComputeFogLookAt(s, 110);
	EXPECT_NEAR(LogHalf(kFarDistance, 100.0), half.start, 1e-6);
	EXPECT_NEAR(LogHalf(kFarDistance, 200.0), half.end, 1e-6);
	// [Doruk-Aksoy] Eased in log space, so halfway through it is already within a few thousand units, not 30000.
	EXPECT_LT(half.end, 4000.0);
	EXPECT_EQ(100.0, ComputeFogLookAt(s, 120).start);
	EXPECT_EQ(200.0, ComputeFogLookAt(s, 130).end);
	// [Doruk-Aksoy] A new fade starts from what is drawn now, colour included.
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0xffffff, 300, 400, 10), 110));
	EXPECT_DOUBLE_EQ(half.start, ComputeFogLookAt(s, 110).start);
	EXPECT_DOUBLE_EQ(0.5, ComputeFogLookAt(s, 115).r);
	EXPECT_EQ(1.0, ComputeFogLookAt(s, 120).g);
	// [Doruk-Aksoy] A negative distance at either end eases linearly, as no logarithm takes it.
	FogSlot n;
	ASSERT_TRUE(ComputeApplyFogCall(n, SetCall(0, -64, 64, 10), 0));
	EXPECT_DOUBLE_EQ((kFarDistance - 64.0) / 2, ComputeFogLookAt(n, 5).start);
	EXPECT_NEAR(LogHalf(kFarDistance, 64.0), ComputeFogLookAt(n, 5).end, 1e-6);
}

// [Doruk-Aksoy] A thin fade thickens the fog evenly where it stands, and a thin clear thins it there; distances between two fogs move evenly.
TEST(ViewFog, ThinFadesThickenAndThinInPlace)
{
	FogSlot s;
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kSetViewFog, { 0x102030, 100 * F, 200 * F, 10, 0, kFadeThin }), 0));
	EXPECT_EQ(kFadeThin, s.fade);
	FogLook l = ComputeFogLookAt(s, 0);
	EXPECT_EQ(100.0, l.start);
	EXPECT_EQ(200.0, l.end);
	EXPECT_EQ(0.0, l.density);
	EXPECT_DOUBLE_EQ(0.25, ComputeFogLookAt(s, 2.5).density);
	EXPECT_EQ(1.0, ComputeFogLookAt(s, 10).density);
	// [Doruk-Aksoy] To another fog: distances and colour linearly, the density staying whole.
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kSetViewFog, { 0x102030, 300 * F, 400 * F, 10, 0, kFadeThin }), 20));
	l = ComputeFogLookAt(s, 25);
	EXPECT_DOUBLE_EQ(200.0, l.start);
	EXPECT_DOUBLE_EQ(300.0, l.end);
	EXPECT_EQ(1.0, l.density);
	// [Doruk-Aksoy] A thin clear: the distances stay, the density drains to none, then the fog is off.
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kClearViewFog, { 20, 0, kFadeThin }), 40));
	l = ComputeFogLookAt(s, 50);
	EXPECT_EQ(300.0, l.start);
	EXPECT_EQ(400.0, l.end);
	EXPECT_DOUBLE_EQ(0.5, l.density);
	EXPECT_TRUE(ComputeSettleFog(s, 60));
	EXPECT_FALSE(s.on);
	EXPECT_EQ(kFadeRoll, s.fade);
	// [Doruk-Aksoy] A roll clear halfway through a thin fade keeps the density it reached.
	FogSlot m;
	ASSERT_TRUE(ComputeApplyFogCall(m, Call(kSetViewFog, { 0, 100 * F, 200 * F, 10, 0, kFadeThin }), 0));
	ASSERT_TRUE(ComputeApplyFogCall(m, Call(kClearViewFog, { 10 }), 5));
	EXPECT_EQ(kFadeRoll, m.fade);
	EXPECT_DOUBLE_EQ(0.5, ComputeFogLookAt(m, 10).density);
	EXPECT_EQ(kFarDistance, ComputeFogLookAt(m, 15).end);
}

// [Doruk-Aksoy] A frame draws the fog where it draws actors: the tic before at frac 0, the tic itself at frac 1.
TEST(ViewFog, FrameTimeFollowsInterpolation)
{
	EXPECT_DOUBLE_EQ(19.0, ComputeFogTime(20, 0.0));
	EXPECT_DOUBLE_EQ(19.5, ComputeFogTime(20, 0.5));
	EXPECT_DOUBLE_EQ(20.0, ComputeFogTime(20, 1.0));
}

// [Doruk-Aksoy] A clear with a fade eases out to far away and only then is off, forgetting its mode and churn; without one it is off at once.
TEST(ViewFog, ClearFadesOutThenForgets)
{
	FogSlot s;
	EXPECT_FALSE(ComputeApplyFogCall(s, Call(kClearViewFog, { 10 }), 0));
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kSetViewFogMode, { F / 2, kCentrePlayer, 0, kCurveLinear }), 0));
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0x102030, 100, 200), 0));
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kClearViewFog, { 30 }), 10));
	EXPECT_FALSE(ComputeApplyFogCall(s, Call(kClearViewFog, { 5 }), 11));
	EXPECT_TRUE(ComputeFogDrawn(s, 39.5));
	EXPECT_NEAR(LogHalf(100.0, kFarDistance), ComputeFogLookAt(s, 25).start, 1e-6);
	EXPECT_EQ(0.5, ComputeFogLookAt(s, 25).vscale);
	EXPECT_FALSE(ComputeFogDrawn(s, 40));
	EXPECT_FALSE(ComputeSettleFog(s, 39));
	EXPECT_TRUE(ComputeSettleFog(s, 40));
	EXPECT_EQ(kCentreView, s.shape.centre);
	EXPECT_FALSE(ComputeSettleFog(s, 50));

	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0, 1, 2), 60));
	EXPECT_TRUE(ComputeApplyFogCall(s, Call(kClearViewFog, {}), 61));
	EXPECT_FALSE(s.on);
	// [Doruk-Aksoy] A shape set ahead of any fog is cleared too.
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kSetViewFogChurn, { F, F, F }), 62));
	EXPECT_TRUE(ComputeApplyFogCall(s, Call(kClearViewFog, { 20 }), 62));
	EXPECT_EQ(FogShape(), s.shape);
}

// [Doruk-Aksoy] A set during a clear's fade takes the fog back from where it stands.
TEST(ViewFog, SetDuringAClearTakesItBack)
{
	FogSlot s;
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0, 100, 200), 0));
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kClearViewFog, { 10 }), 0));
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0, 100, 200, 10), 5));
	EXPECT_FALSE(s.clearing);
	EXPECT_NEAR(LogHalf(100.0, kFarDistance), ComputeFogLookAt(s, 5).start, 1e-6);
	EXPECT_TRUE(ComputeFogDrawn(s, 1000));
}

// [Doruk-Aksoy] Mode and churn switch on their own; vscale waits for the next set and eases with its fade.
TEST(ViewFog, ModeAndChurn)
{
	FogSlot s;
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0, 100, 200), 0));
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kSetViewFogMode, { 0, kCentreActor, 9, kCurveExp }), 1));
	EXPECT_FALSE(ComputeApplyFogCall(s, Call(kSetViewFogMode, { 0, kCentreActor, 9, kCurveExp }), 2));
	EXPECT_EQ(kCurveExp, s.shape.curve);
	EXPECT_EQ(9, s.shape.tid);
	EXPECT_EQ(1.0, ComputeFogLookAt(s, 2).vscale);
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0, 100, 200, 10), 2));
	EXPECT_DOUBLE_EQ(0.5, ComputeFogLookAt(s, 7).vscale);
	EXPECT_EQ(0.0, ComputeFogLookAt(s, 12).vscale);
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kSetViewFogChurn, { 4 * F, 16 * F, F }), 3));
	EXPECT_FALSE(ComputeApplyFogCall(s, Call(kSetViewFogChurn, { 4 * F, 16 * F, F }), 3));
	EXPECT_EQ(4 * F, s.shape.amplitude);
	// [Doruk-Aksoy] A later set keeps them.
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0, 50, 60), 4));
	EXPECT_EQ(4 * F, s.shape.amplitude);
	EXPECT_EQ(kCentreActor, s.shape.centre);
	EXPECT_TRUE(FogShape() != s.shape);
}

// [Doruk-Aksoy] A player's own fog comes first, then everyone's.
TEST(ViewFog, OwnFogBeforeEveryones)
{
	FogTable t;
	EXPECT_EQ(nullptr, ComputeDrawnSlot(t, 0, 0));
	ASSERT_TRUE(ComputeApplyFogCall(t.everyone, SetCall(0, 1, 2), 0));
	EXPECT_EQ(&t.everyone, ComputeDrawnSlot(t, 0, 0));
	EXPECT_EQ(&t.everyone, ComputeDrawnSlot(t, -1, 0));
	EXPECT_EQ(&t.everyone, ComputeDrawnSlot(t, kMaxFogPlayers, 0));
	ASSERT_TRUE(ComputeApplyFogCall(t.players[0], SetCall(0, 3, 4), 0));
	EXPECT_EQ(&t.players[0], ComputeDrawnSlot(t, 0, 0));
	EXPECT_EQ(&t.everyone, ComputeDrawnSlot(t, 1, 0));
}

// [Doruk-Aksoy] Each blend mode's style.
TEST(ViewFog, BlendStyles)
{
	EXPECT_EQ(kStyleMix, ComputeFogBlendStyle(0));
	EXPECT_EQ(kStyleMix, ComputeFogBlendStyle(1));
	EXPECT_EQ(kStyleFade, ComputeFogBlendStyle(2));
	EXPECT_EQ(kStyleFuzz, ComputeFogBlendStyle(3));
	EXPECT_EQ(kStyleFade, ComputeFogBlendStyle(4));
	EXPECT_EQ(kStyleFade, ComputeFogBlendStyle(5));
	EXPECT_EQ(kStyleWhite, ComputeFogBlendStyle(6));
	EXPECT_EQ(kStyleMix, ComputeFogBlendStyle(7));
	EXPECT_EQ(kStyleFade, ComputeFogBlendStyle(8));
	EXPECT_EQ(kStyleMix, ComputeFogBlendStyle(9));
	EXPECT_EQ(kStyleFade, ComputeFogBlendStyle(10));
	EXPECT_EQ(kStyleMix, ComputeFogBlendStyle(11));
	EXPECT_EQ(kStyleMix, ComputeFogBlendStyle(-1));
}

// [Doruk-Aksoy] Each curve: none inside start, all past end, its own shape between, exp reaching 0.99 at end.
TEST(ViewFog, Curves)
{
	for (int curve = 0; curve < kCurves; curve++)
	{
		EXPECT_EQ(0.0, ComputeFogAmount(curve, 100, 200, 50));
		EXPECT_EQ(0.0, ComputeFogAmount(curve, 100, 200, 100));
		EXPECT_EQ(1.0, ComputeFogAmount(curve, 100, 200, 200));
		EXPECT_EQ(1.0, ComputeFogAmount(curve, 100, 100, 100));
	}
	EXPECT_DOUBLE_EQ(0.25, ComputeFogAmount(kCurveLinear, 100, 200, 125));
	EXPECT_DOUBLE_EQ(0.15625, ComputeFogAmount(kCurveSmooth, 100, 200, 125));
	// [Doruk-Aksoy] Exp lands on 1 at end, so there is no step there.
	EXPECT_NEAR(1.0, ComputeFogAmount(kCurveExp, 100, 200, 199.9999), 1e-5);
	EXPECT_DOUBLE_EQ(0.9 / 0.99, ComputeFogAmount(kCurveExp, 100, 200, 150));
	EXPECT_DOUBLE_EQ(log2(100.0) / 100.0, ComputeExpK(100, 200));
	EXPECT_EQ(0.0, ComputeExpK(100, 100));
}

// [Doruk-Aksoy] The constants: none for no fog, the look and centre in the mesh's order, and the churn's clock wrapped either way.
TEST(ViewFog, Constants)
{
	float out[kFogConstantFloats];
	const double centre[3] = { 10.0, 20.0, 30.0 };
	ComputeFogConstants(nullptr, FogLook(), centre, 0.0, out);
	for (float v : out) EXPECT_EQ(0.f, v);

	FogSlot s;
	s.shape.curve = kCurveExp;
	s.shape.amplitude = 8 * F;
	s.shape.scale = 32 * F;
	s.shape.speed = 2 * F;
	FogLook l;
	l.r = 0.25; l.g = 0.5; l.b = 1.0; l.start = 100; l.end = 200; l.vscale = 0.5;
	ComputeFogConstants(&s, l, centre, 300.0, out);
	EXPECT_EQ(0.25f, out[0]); EXPECT_EQ(0.5f, out[1]); EXPECT_EQ(1.f, out[2]);
	EXPECT_EQ(3.f, out[3]);
	EXPECT_EQ(100.f, out[4]); EXPECT_EQ(200.f, out[5]); EXPECT_EQ(0.5f, out[6]);
	EXPECT_EQ((float)ComputeExpK(100, 200), out[7]);
	EXPECT_EQ(10.f, out[8]); EXPECT_EQ(30.f, out[9]); EXPECT_EQ(20.f, out[10]);
	EXPECT_EQ(8.f, out[11]);
	EXPECT_EQ(1.f / 32.f, out[12]);
	EXPECT_EQ(88.f, out[13]);   // [Doruk-Aksoy] 600 cells wrapped at 512
	EXPECT_EQ(1.f, out[14]); EXPECT_EQ(1.f, out[15]);
	l.density = 0.25;
	ComputeFogConstants(&s, l, centre, 300.0, out);
	EXPECT_EQ(0.25f, out[14]); EXPECT_EQ(0.25f, out[15]);

	s.shape.speed = -2 * F;
	ComputeFogConstants(&s, l, centre, 1.0, out, true);
	EXPECT_EQ(510.f, out[13]);
	EXPECT_EQ(-1.f, out[15]);   // [Doruk-Aksoy] a skybox's pass, everything as far as the sky

	// [Doruk-Aksoy] A density past either end is held to it.
	l.density = 1.5;
	ComputeFogConstants(&s, l, centre, 1.0, out);
	EXPECT_EQ(1.f, out[15]);
	l.density = -0.5;
	ComputeFogConstants(&s, l, centre, 1.0, out);
	EXPECT_EQ(0.f, out[15]);
	// [Doruk-Aksoy] A churn scale of 0 or a centre that is no number draws no fog rather than an infinity or NaN.
	l.density = 1.0;
	s.shape.scale = 0;
	ComputeFogConstants(&s, l, centre, 1.0, out);
	for (float v : out) EXPECT_EQ(0.f, v);
	s.shape.scale = 32 * F;
	const double lost[3] = { NAN, 0.0, 0.0 };
	ComputeFogConstants(&s, l, lost, 1.0, out);
	for (float v : out) EXPECT_EQ(0.f, v);
}

// [Doruk-Aksoy] Each value a shape, a received slot or a loaded slot could hold out of range is refused.
TEST(ViewFog, BrokenInputIsRefused)
{
	EXPECT_TRUE(ComputeFogShapeValid(FogShape()));
	FogShape sh;
	sh.vscale = -1; EXPECT_FALSE(ComputeFogShapeValid(sh)); sh = FogShape();
	sh.centre = -1; EXPECT_FALSE(ComputeFogShapeValid(sh)); sh = FogShape();
	sh.centre = kCentres; EXPECT_FALSE(ComputeFogShapeValid(sh)); sh = FogShape();
	sh.curve = -1; EXPECT_FALSE(ComputeFogShapeValid(sh)); sh = FogShape();
	sh.curve = kCurves; EXPECT_FALSE(ComputeFogShapeValid(sh)); sh = FogShape();
	sh.amplitude = -1; EXPECT_FALSE(ComputeFogShapeValid(sh)); sh = FogShape();
	sh.scale = 0; EXPECT_FALSE(ComputeFogShapeValid(sh));

	EXPECT_TRUE(ComputeFogWireValid(FogWire()));
	FogWire w;
	w.state = -1; EXPECT_FALSE(ComputeFogWireValid(w)); w = FogWire();
	w.state = kWireClearing + 1; EXPECT_FALSE(ComputeFogWireValid(w)); w = FogWire();
	w.start = 2; w.end = 1; EXPECT_FALSE(ComputeFogWireValid(w)); w = FogWire();
	w.toVscale = -1; EXPECT_FALSE(ComputeFogWireValid(w)); w = FogWire();
	w.fadeLeft = -1; EXPECT_FALSE(ComputeFogWireValid(w)); w = FogWire();
	w.fade = -1; EXPECT_FALSE(ComputeFogWireValid(w)); w = FogWire();
	w.fade = kFadeStyles; EXPECT_FALSE(ComputeFogWireValid(w)); w = FogWire();
	w.shape.scale = 0; EXPECT_FALSE(ComputeFogWireValid(w));
	// [Doruk-Aksoy] A broken packet changes nothing a client draws.
	FogSlot client;
	ASSERT_TRUE(ComputeApplyFogCall(client, SetCall(0x123456, 1, 2), 0));
	w = ComputeFogWire(client, 0);
	w.shape.curve = 99;
	EXPECT_FALSE(ComputeApplyFogWire(client, w, 1));
	EXPECT_EQ(kCurveSmooth, client.shape.curve);
	EXPECT_TRUE(client.on);

	EXPECT_TRUE(ComputeFogSlotValid(client));
	FogSlot b = client;
	b.from.r = NAN; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.from.g = INFINITY; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.from.b = NAN; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.to.start = NAN; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.to.end = -INFINITY; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.to.vscale = NAN; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.to.density = NAN; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.start = 3 * F; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.vscale = -1; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.fadeTics = -1; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.fade = -1; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.fade = kFadeStyles; EXPECT_FALSE(ComputeFogSlotValid(b)); b = client;
	b.shape.centre = 9; EXPECT_FALSE(ComputeFogSlotValid(b));
}

// [Doruk-Aksoy] The sky takes all the fog, except while a fade rolls in from far away or out to it, where it eases with the end.
TEST(ViewFog, SkyShareEasesOnlyWithAFadeFromOrToFar)
{
	FogSlot s;
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0, 100, 1000, 10), 0));
	EXPECT_DOUBLE_EQ(0.0, ComputeSkyFogShare(s, ComputeFogLookAt(s, 0)));
	EXPECT_NEAR(0.5, ComputeSkyFogShare(s, ComputeFogLookAt(s, 5)), 1e-9);
	EXPECT_DOUBLE_EQ(1.0, ComputeSkyFogShare(s, ComputeFogLookAt(s, 10)));
	// [Doruk-Aksoy] Between two fogs the sky stays fogged.
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0, 100, 2000, 10), 20));
	EXPECT_DOUBLE_EQ(1.0, ComputeSkyFogShare(s, ComputeFogLookAt(s, 25)));
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kClearViewFog, { 10 }), 40));
	EXPECT_DOUBLE_EQ(1.0, ComputeSkyFogShare(s, ComputeFogLookAt(s, 40)));
	EXPECT_NEAR(0.5, ComputeSkyFogShare(s, ComputeFogLookAt(s, 45)), 1e-9);
	// [Doruk-Aksoy] A look past the fade's ends is held to them.
	FogLook past;
	past.end = kFarDistance * 2;
	EXPECT_DOUBLE_EQ(0.0, ComputeSkyFogShare(s, past));
	past.end = 0;
	EXPECT_DOUBLE_EQ(1.0, ComputeSkyFogShare(s, past));
	// [Doruk-Aksoy] A negative end eases the sky linearly, as its fade does.
	FogSlot n;
	ASSERT_TRUE(ComputeApplyFogCall(n, SetCall(0, -200, -100, 10), 0));
	EXPECT_DOUBLE_EQ(0.5, ComputeSkyFogShare(n, ComputeFogLookAt(n, 5)));
	// [Doruk-Aksoy] A thin fade's sky follows its density, and a roll fade's share is scaled by the density it started from.
	FogSlot t;
	ASSERT_TRUE(ComputeApplyFogCall(t, Call(kSetViewFog, { 0, 100 * F, 1000 * F, 10, 0, kFadeThin }), 0));
	EXPECT_DOUBLE_EQ(0.3, ComputeSkyFogShare(t, ComputeFogLookAt(t, 3)));
	ASSERT_TRUE(ComputeApplyFogCall(t, Call(kClearViewFog, { 10 }), 5));
	EXPECT_DOUBLE_EQ(0.5, ComputeSkyFogShare(t, ComputeFogLookAt(t, 5)));
	EXPECT_NEAR(0.25, ComputeSkyFogShare(t, ComputeFogLookAt(t, 10)), 1e-9);
}

// [Doruk-Aksoy] A point reflected across a line mirror lands where ComputeMirrorEye puts an eye, from either side, its height kept.
TEST(ViewFog, MirrorPointReflectsLikeTheEye)
{
	const double in[3] = { 30.0, 5.0, 41.0 };
	double out[3];
	ComputeMirrorPoint(1.0, 0.0, 10.0, in, out);
	EXPECT_DOUBLE_EQ(-10.0, out[0]);
	EXPECT_DOUBLE_EQ(5.0, out[1]);
	EXPECT_DOUBLE_EQ(41.0, out[2]);
	const double behind[3] = { 0.0, 0.0, 0.0 };
	ComputeMirrorPoint(0.0, 1.0, 10.0, behind, out);
	EXPECT_DOUBLE_EQ(20.0, out[1]);
}

// [Doruk-Aksoy] The centre: each pass's eye in view mode, through the player's own eyes or with no body; else the body at eye height, or the actor at half its height, interpolated.
TEST(ViewFog, CentreByMode)
{
	CentreInputs in;
	double out[3] = { -1, -1, -1 };
	EXPECT_TRUE(ComputeFogCentre(in, out));
	in.centre = kCentrePlayer;
	EXPECT_TRUE(ComputeFogCentre(in, out));   // [Doruk-Aksoy] no body
	in.hasBody = true;
	in.bodyPrev[0] = 0; in.bodyCur[0] = 100;
	in.bodyPrev[1] = 10; in.bodyCur[1] = 10;
	in.bodyPrev[2] = 0; in.bodyCur[2] = 0;
	in.eyeHeight = 41;
	in.frac = 0.25;
	EXPECT_TRUE(ComputeFogCentre(in, out));   // [Doruk-Aksoy] its own eyes
	in.ownEyes = false;
	EXPECT_FALSE(ComputeFogCentre(in, out));
	EXPECT_DOUBLE_EQ(25.0, out[0]);
	EXPECT_DOUBLE_EQ(10.0, out[1]);
	EXPECT_DOUBLE_EQ(41.0, out[2]);
	in.centre = kCentreView;
	EXPECT_TRUE(ComputeFogCentre(in, out));

	in.centre = kCentreActor;
	EXPECT_FALSE(ComputeFogCentre(in, out));   // [Doruk-Aksoy] gone: the player's
	EXPECT_DOUBLE_EQ(41.0, out[2]);
	in.ownEyes = true;
	EXPECT_TRUE(ComputeFogCentre(in, out));
	in.hasActor = true;
	in.actorPrev[0] = 200; in.actorCur[0] = 300;
	in.actorPrev[2] = 8; in.actorCur[2] = 16;
	in.actorHeight = 56;
	EXPECT_FALSE(ComputeFogCentre(in, out));
	EXPECT_DOUBLE_EQ(225.0, out[0]);
	EXPECT_DOUBLE_EQ(0.0, out[1]);
	EXPECT_DOUBLE_EQ(38.0, out[2]);
}

// [Doruk-Aksoy] A deferred decal's style follows its pass, packed beside its red-as-alpha flag.
TEST(ViewFog, DecalStyles)
{
	EXPECT_EQ(kStyleFuzz, ComputeDecalFogStyle(true, false));
	EXPECT_EQ(kStyleFade, ComputeDecalFogStyle(false, true));
	EXPECT_EQ(kStyleMix, ComputeDecalFogStyle(false, false));
	EXPECT_EQ(0.f, ComputeDecalFogParam(false, kStyleMix));
	EXPECT_EQ(1.f, ComputeDecalFogParam(true, kStyleMix));
	EXPECT_EQ(3.f, ComputeDecalFogParam(true, kStyleFade));
	EXPECT_EQ(6.f, ComputeDecalFogParam(false, kStyleFuzz));
}

// [Doruk-Aksoy] fua_viewfog_set's words: decimal or hex colour, map units, an optional fade, and nothing that is not a number.
TEST(ViewFog, ConsoleSetArgs)
{
	int args[6] = { -1, -1, -1, -1, -1, -1 };
	const char *hex[] = { "0x804020", "128", "256.5" };
	ASSERT_TRUE(ComputeConsoleSetArgs(hex, 3, args));
	EXPECT_EQ(0x804020, args[0]);
	EXPECT_EQ(128 * F, args[1]);
	EXPECT_EQ(256 * F + F / 2, args[2]);
	EXPECT_EQ(0, args[3]);
	EXPECT_EQ(0, args[4]);
	EXPECT_EQ(kFadeRoll, args[5]);
	const char *faded[] = { "255", "0", "64", "20" };
	ASSERT_TRUE(ComputeConsoleSetArgs(faded, 4, args));
	EXPECT_EQ(255, args[0]);
	EXPECT_EQ(20, args[3]);
	const char *thin[] = { "1", "2", "3", "4", "1" };
	ASSERT_TRUE(ComputeConsoleSetArgs(thin, 5, args));
	EXPECT_EQ(4, args[3]);
	EXPECT_EQ(kFadeThin, args[5]);
	// [Doruk-Aksoy] Words past the fifth are not read.
	const char *extra[] = { "1", "2", "3", "4", "0", "six" };
	ASSERT_TRUE(ComputeConsoleSetArgs(extra, 6, args));
	EXPECT_EQ(kFadeRoll, args[5]);
	const char *upper[] = { "0XFF", "1", "2" };
	ASSERT_TRUE(ComputeConsoleSetArgs(upper, 3, args));
	EXPECT_EQ(255, args[0]);
	EXPECT_FALSE(ComputeConsoleSetArgs(hex, 2, args));
	const char *word[] = { "red", "1", "2" };
	EXPECT_FALSE(ComputeConsoleSetArgs(word, 3, args));
	const char *empty[] = { "1", "", "2" };
	EXPECT_FALSE(ComputeConsoleSetArgs(empty, 3, args));
	const char *none[] = { "1", nullptr, "2" };
	EXPECT_FALSE(ComputeConsoleSetArgs(none, 3, args));
}

// [Doruk-Aksoy] fua_viewfog_clear's words: an optional fade and style, and nothing that is not a number.
TEST(ViewFog, ConsoleClearArgs)
{
	int args[3] = { -1, -1, -1 };
	ASSERT_TRUE(ComputeConsoleClearArgs(nullptr, 0, args));
	EXPECT_EQ(0, args[0]);
	EXPECT_EQ(0, args[1]);
	EXPECT_EQ(kFadeRoll, args[2]);
	const char *thin[] = { "35", "1", "extra" };
	ASSERT_TRUE(ComputeConsoleClearArgs(thin, 3, args));
	EXPECT_EQ(35, args[0]);
	EXPECT_EQ(kFadeThin, args[2]);
	const char *word[] = { "soon" };
	EXPECT_FALSE(ComputeConsoleClearArgs(word, 1, args));
}

// [Doruk-Aksoy] fua_viewfog's lines: off with the shape, on with what is drawn, and a fade or clear in progress.
TEST(ViewFog, StateLines)
{
	FogSlot s;
	EXPECT_EQ("everyone's: off, centre view curve smooth vscale 1.00 churn 0.0/64.0/0.0", ComputeFogStateLine("everyone's", s, 0));
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kSetViewFogMode, { F / 2, kCentreActor, 12, kCurveExp }), 0));
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0x102030, 100, 200, 10), 0));
	EXPECT_EQ("own: on 0x102030 100.0 to 200.0, drawn 100.0 to 200.0, centre actor tid 12 curve exp vscale 0.50 churn 0.0/64.0/0.0",
		ComputeFogStateLine("own", s, 20));
	const std::string fading = ComputeFogStateLine("own", s, 5);
	EXPECT_NE(std::string::npos, fading.find(", fading 5 of 10 tics,")) << fading;
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kClearViewFog, { 10 }), 20));
	const std::string clearing = ComputeFogStateLine("own", s, 22);
	EXPECT_EQ(0u, clearing.find("own: clearing 0x102030")) << clearing;
	EXPECT_NE(std::string::npos, clearing.find(", clearing 2 of 10 tics,")) << clearing;
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kSetViewFog, { 0x102030, 100 * F, 200 * F, 10, 0, kFadeThin }), 22));
	const std::string thin = ComputeFogStateLine("own", s, 24);
	EXPECT_NE(std::string::npos, thin.find(", fading thin 2 of 10 tics,")) << thin;
	FogSlot still;
	ASSERT_TRUE(ComputeApplyFogCall(still, SetCall(0xffffff, 1, 2), 0));
	EXPECT_EQ("x: on 0xffffff 1.0 to 2.0, drawn 1.0 to 2.0, centre view curve smooth vscale 1.00 churn 0.0/64.0/0.0", ComputeFogStateLine("x", still, 0));
	// [Doruk-Aksoy] A centre or curve out of range prints as ? on either side of its table.
	FogSlot odd;
	odd.shape.centre = kCentres;
	odd.shape.curve = -1;
	EXPECT_EQ("x: off, centre ? curve ? vscale 1.00 churn 0.0/64.0/0.0", ComputeFogStateLine("x", odd, 0));
	odd.shape.centre = -1;
	odd.shape.curve = kCurves;
	EXPECT_EQ("x: off, centre ? curve ? vscale 1.00 churn 0.0/64.0/0.0", ComputeFogStateLine("x", odd, 0));
}

// [Doruk-Aksoy] What a slot sends: off, on with the fade it has left, or clearing.
TEST(ViewFog, Wire)
{
	FogSlot s;
	s.shape.centre = kCentrePlayer;
	FogWire w = ComputeFogWire(s, 0);
	EXPECT_EQ(kWireOff, w.state);
	EXPECT_EQ(kCentrePlayer, w.shape.centre);
	ASSERT_TRUE(ComputeApplyFogCall(s, SetCall(0xabcdef, 10, 20, 20), 100));
	w = ComputeFogWire(s, 105);
	EXPECT_EQ(kWireOn, w.state);
	EXPECT_EQ(0xabcdefu, w.rgb);
	EXPECT_EQ(10 * F, w.start);
	EXPECT_EQ(20 * F, w.end);
	EXPECT_EQ(F, w.toVscale);
	EXPECT_EQ(15, w.fadeLeft);
	EXPECT_EQ(0, ComputeFogWire(s, 200).fadeLeft);
	EXPECT_EQ(kFadeRoll, w.fade);
	ASSERT_TRUE(ComputeApplyFogCall(s, Call(kClearViewFog, { 8, 0, kFadeThin }), 200));
	w = ComputeFogWire(s, 202);
	EXPECT_EQ(kWireClearing, w.state);
	EXPECT_EQ(6, w.fadeLeft);
	EXPECT_EQ(kFadeThin, w.fade);
}

// [Doruk-Aksoy] A client takes each state from what it draws itself, and the same state again changes nothing.
TEST(ViewFog, WireApplied)
{
	FogSlot server, client;
	ASSERT_TRUE(ComputeApplyFogCall(server, Call(kSetViewFogMode, { F / 4, kCentrePlayer, 0, kCurveLinear }), 0));
	EXPECT_TRUE(ComputeApplyFogWire(client, ComputeFogWire(server, 0), 0));
	EXPECT_FALSE(client.on);
	EXPECT_EQ(server.shape, client.shape);
	EXPECT_FALSE(ComputeApplyFogWire(client, ComputeFogWire(server, 0), 0));

	ASSERT_TRUE(ComputeApplyFogCall(server, SetCall(0x00ff00, 64, 128, 20), 10));
	EXPECT_TRUE(ComputeApplyFogWire(client, ComputeFogWire(server, 10), 12));
	EXPECT_EQ(kFarDistance, ComputeFogLookAt(client, 12).start);
	EXPECT_EQ(64.0, ComputeFogLookAt(client, 32).start);
	EXPECT_EQ(0.25, ComputeFogLookAt(client, 32).vscale);
	EXPECT_FALSE(ComputeApplyFogWire(client, ComputeFogWire(server, 10), 13));

	ASSERT_TRUE(ComputeApplyFogCall(server, Call(kClearViewFog, { 10 }), 40));
	EXPECT_TRUE(ComputeApplyFogWire(client, ComputeFogWire(server, 40), 41));
	EXPECT_TRUE(client.clearing);
	EXPECT_FALSE(ComputeApplyFogWire(client, ComputeFogWire(server, 40), 42));
	EXPECT_FALSE(ComputeFogDrawn(client, 51));

	// [Doruk-Aksoy] A thin fade arrives thin.
	ASSERT_TRUE(ComputeApplyFogCall(server, Call(kSetViewFog, { 0, 64 * F, 128 * F, 10, 0, kFadeThin }), 60));
	EXPECT_TRUE(ComputeApplyFogWire(client, ComputeFogWire(server, 60), 60));
	EXPECT_DOUBLE_EQ(0.5, ComputeFogLookAt(client, 65).density);
	EXPECT_EQ(64.0, ComputeFogLookAt(client, 65).start);

	// [Doruk-Aksoy] Off: a drawn fog goes at once.
	FogSlot on;
	ASSERT_TRUE(ComputeApplyFogCall(on, SetCall(0, 1, 2), 0));
	EXPECT_TRUE(ComputeApplyFogWire(on, FogWire(), 1));
	EXPECT_FALSE(on.on);
	// [Doruk-Aksoy] A clearing fog a joiner never saw draws nothing.
	FogSlot joiner;
	FogWire clearing;
	clearing.state = kWireClearing;
	clearing.fadeLeft = 5;
	EXPECT_FALSE(ComputeApplyFogWire(joiner, clearing, 0));
	EXPECT_FALSE(joiner.on);
}

// [Doruk-Aksoy] A joiner gets everyone's fog and their own, never another player's, and nothing fading out.
TEST(ViewFog, JoinSlots)
{
	FogTable t;
	EXPECT_TRUE(ComputeJoinSlots(t, 0).empty());
	ASSERT_TRUE(ComputeApplyFogCall(t.everyone, SetCall(0, 1, 2), 0));
	ASSERT_TRUE(ComputeApplyFogCall(t.players[1], SetCall(0, 1, 2), 0));
	ASSERT_TRUE(ComputeApplyFogCall(t.players[2], Call(kSetViewFogChurn, { F, F, 0 }), 0));
	EXPECT_EQ(std::vector<int>({ -1 }), ComputeJoinSlots(t, 0));
	EXPECT_EQ(std::vector<int>({ -1, 1 }), ComputeJoinSlots(t, 1));
	EXPECT_EQ(std::vector<int>({ -1, 2 }), ComputeJoinSlots(t, 2));
	EXPECT_EQ(std::vector<int>({ -1 }), ComputeJoinSlots(t, -1));
	EXPECT_EQ(std::vector<int>({ -1 }), ComputeJoinSlots(t, kMaxFogPlayers));
	ASSERT_TRUE(ComputeApplyFogCall(t.everyone, Call(kClearViewFog, { 10 }), 0));
	EXPECT_FALSE(ComputeFogWorthSending(t.everyone));
}

// [Doruk-Aksoy] A leaving player's fog goes, and a round reset takes every fog; each moves the generation only when it changed something.
TEST(ViewFog, DropAndReset)
{
	FogTable t;
	EXPECT_FALSE(ComputeDropFogPlayer(t, 1));
	EXPECT_FALSE(ComputeDropFogPlayer(t, -1));
	EXPECT_FALSE(ComputeDropFogPlayer(t, kMaxFogPlayers));
	ASSERT_TRUE(ComputeApplyFogCall(t.players[1], SetCall(0, 1, 2), 0));
	ASSERT_TRUE(ComputeApplyFogCall(t.players[2], Call(kSetViewFogChurn, { F, F, 0 }), 0));
	const unsigned g = t.generation;
	EXPECT_TRUE(ComputeDropFogPlayer(t, 1));
	EXPECT_TRUE(ComputeDropFogPlayer(t, 2));
	EXPECT_FALSE(t.players[1].on);
	EXPECT_EQ(g + 2, t.generation);

	EXPECT_FALSE(ComputeClearFogTable(t));
	EXPECT_EQ(g + 2, t.generation);
	ASSERT_TRUE(ComputeApplyFogCall(t.everyone, Call(kSetViewFogChurn, { F, F, 0 }), 0));
	EXPECT_TRUE(ComputeClearFogTable(t));
	ASSERT_TRUE(ComputeApplyFogCall(t.everyone, SetCall(0, 1, 2), 0));
	EXPECT_TRUE(ComputeClearFogTable(t));
	ASSERT_TRUE(ComputeApplyFogCall(t.players[5], SetCall(0, 1, 2), 0));
	EXPECT_TRUE(ComputeClearFogTable(t));
	ASSERT_TRUE(ComputeApplyFogCall(t.players[5], Call(kSetViewFogChurn, { F, F, 0 }), 0));
	EXPECT_TRUE(ComputeClearFogTable(t));
	EXPECT_FALSE(t.everyone.on);
	EXPECT_FALSE(t.players[5].on);
}
