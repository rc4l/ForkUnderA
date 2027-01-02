// [rc4l] Tests for menuslider_compute: a slider's bar and number on a wide and a narrow screen, the knob under the pointer, and numbers that come back as they were typed.

#include "gtest/gtest.h"
#include "features/menu-widgets/computation/menuslider_compute.h"

using namespace zx;

namespace
{

double Typed(const std::string &text)
{
	double value = -12345;
	return ComputeSliderTyped(text, value) ? value : -12345;
}

} // namespace

TEST(MenuSliderPlace, LongShortAndNoNumber)
{
	const SliderPlace wide = ComputeSliderPlace(500, 1000, 3, 20);
	EXPECT_EQ(kSliderBar, wide.length);
	EXPECT_EQ(800, wide.number);
	EXPECT_TRUE(wide.numberFits);

	const SliderPlace narrow = ComputeSliderPlace(200, 320, 1, 24);
	EXPECT_EQ(kSliderShortBar, narrow.length);
	EXPECT_EQ(260, narrow.number);
	EXPECT_TRUE(narrow.numberFits);

	EXPECT_FALSE(ComputeSliderPlace(240, 320, 1, 24).numberFits);
}

TEST(MenuSliderBar, AColorBarShowsTheColorUnderItsKnob)
{
	const unsigned color = 0x4090f0;
	for (int shift = 0; shift < 24; shift += 8)
	{
		const int part = (color >> shift) & 255;
		const int middle = ComputeSliderKnob(part / 255.0, kSliderBar, kColorKnob) + kColorKnob / 2;
		const unsigned shown = ComputeColorTrack(color, shift, middle, kSliderBar);
		EXPECT_NEAR(part, static_cast<int>((shown >> shift) & 255), 2);
		EXPECT_EQ(color & ~(255u << shift), shown & ~(255u << shift));
	}
	EXPECT_EQ(0x0090f0u, ComputeColorTrack(color, 16, 1, kSliderBar));
	EXPECT_EQ(0xff90f0u, ComputeColorTrack(color, 16, kSliderBar - 2, kSliderBar));
	EXPECT_EQ(0xff90f0u, ComputeColorTrack(color, 16, kSliderShortBar - 2, kSliderShortBar));
	EXPECT_EQ(0x306cb4u, ComputeColorShade(color));
}

TEST(MenuSliderBar, TheKnobAndThePointerAgree)
{
	EXPECT_EQ(0, ComputeSliderKnob(0, kSliderBar));
	EXPECT_EQ(43, ComputeSliderKnob(0.5, kSliderBar));
	EXPECT_EQ(86, ComputeSliderKnob(1, kSliderBar));
	EXPECT_EQ(46, ComputeSliderKnob(1, kSliderShortBar));

	for (int knob = 0; knob <= 86; ++knob)
		EXPECT_EQ(knob, ComputeSliderKnob(ComputeSliderFractionAt((knob + 3) * 4, kSliderBar, 4), kSliderBar));
	EXPECT_EQ(0, ComputeSliderFractionAt(-50, kSliderBar, 4));
	EXPECT_EQ(1, ComputeSliderFractionAt(900, kSliderBar, 4));
}

TEST(MenuSliderBar, FractionOfTheRange)
{
	EXPECT_DOUBLE_EQ(0.25, ComputeSliderFraction(1, 0, 4));
	EXPECT_DOUBLE_EQ(0, ComputeSliderFraction(-9, 0, 4));
	EXPECT_DOUBLE_EQ(1, ComputeSliderFraction(9, 0, 4));
	EXPECT_DOUBLE_EQ(0, ComputeSliderFraction(3, 3, 3));
}

TEST(MenuSliderText, ShowsAnExactValueWhole)
{
	EXPECT_EQ("0.5", ComputeSliderText(0.5, 1));
	EXPECT_EQ("0.525", ComputeSliderText(0.525f, 1));
	EXPECT_EQ("0.55", ComputeSliderText(0.55f, 1));
	EXPECT_EQ("1.00", ComputeSliderText(1, 2));
	EXPECT_EQ("90", ComputeSliderText(90, 0));
	EXPECT_EQ("-0.25", ComputeSliderText(-0.25, 1));
	// [rc4l] A value dragged to anywhere is not a few digits long, and keeps to the slider's own.
	EXPECT_EQ("0.3", ComputeSliderText(1 / 3.0, 1));
	EXPECT_EQ("0.33333", ComputeSliderText(1 / 3.0, 5));
}

TEST(MenuSliderText, OpensAsTheSameValue)
{
	EXPECT_EQ("0.5", ComputeSliderEditText(0.5, 1));
	EXPECT_EQ("0.525", ComputeSliderEditText(0.525f, 1));
	EXPECT_EQ("40", ComputeSliderEditText(40, 0));

	const float third = 1 / 3.0f;
	EXPECT_EQ(third, static_cast<float>(Typed(ComputeSliderEditText(third, 1))));
}

TEST(MenuSliderText, ReadsPlainNumbers)
{
	EXPECT_DOUBLE_EQ(0.525, Typed("0.525"));
	EXPECT_DOUBLE_EQ(0.5, Typed(".5"));
	EXPECT_DOUBLE_EQ(5, Typed("5."));
	EXPECT_DOUBLE_EQ(-1.5, Typed(" -1.5 "));
	EXPECT_DOUBLE_EQ(7, Typed("+7"));
}

TEST(MenuSliderText, AnythingElseIsNotANumber)
{
	double kept = 3;
	const char *const wrong[] = { "", "   ", "-", "+", ".", "-.", "abc", "1a", "1.2.3", "1 2", "1e3", "0x10", "--1", "nan", "0,5" };
	for (const char *text : wrong)
		EXPECT_FALSE(ComputeSliderTyped(text, kept)) << text;
	EXPECT_EQ(3, kept);
}
