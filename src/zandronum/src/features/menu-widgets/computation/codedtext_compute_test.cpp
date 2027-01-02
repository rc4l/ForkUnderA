// [rc4l] Tests for codedtext_compute: where a text's colour codes start and end, unfinished ones too, and the part of each that a scrolled box shows.

#include "gtest/gtest.h"
#include "features/menu-widgets/computation/codedtext_compute.h"

using namespace zx;

namespace
{

// [rc4l] Each run in turn, its code in round brackets.
std::string Split(const std::string &text)
{
	std::string out;
	for (const TextRun &run : ComputeCodedRuns(text))
	{
		const std::string part = text.substr(run.first, run.count);
		out += run.code ? "(" + part + ")" : part + "|";
	}
	return out;
}

} // namespace

TEST(CodedText, SplitsCodesFromLetters)
{
	EXPECT_EQ("", Split(""));
	EXPECT_EQ("Name|", Split("Name"));
	EXPECT_EQ("(\\cv)Name|", Split("\\cvName"));
	EXPECT_EQ("A|(\\cg)(\\c-)B|", Split("A\\cg\\c-B"));
	EXPECT_EQ("(\\c[Red])Hi|", Split("\\c[Red]Hi"));
	EXPECT_EQ("a\\b|", Split("a\\b"));
}

TEST(CodedText, TakesACodeStillBeingTyped)
{
	EXPECT_EQ("Hi|(\\c)", Split("Hi\\c"));
	EXPECT_EQ("(\\c[Re)", Split("\\c[Re"));
}

TEST(CodedText, ShowsThePartInView)
{
	const TextRun run = { 3, 5, true };
	EXPECT_EQ(3u, ComputeShownRun(run, 0, 20).first);
	EXPECT_EQ(5u, ComputeShownRun(run, 0, 20).count);
	EXPECT_EQ(4u, ComputeShownRun(run, 4, 2).first);
	EXPECT_EQ(2u, ComputeShownRun(run, 4, 2).count);
	EXPECT_EQ(0u, ComputeShownRun(run, 9, 4).count);
	EXPECT_EQ(0u, ComputeShownRun(run, 0, 3).count);
	EXPECT_TRUE(ComputeShownRun(run, 0, 20).code);
}
