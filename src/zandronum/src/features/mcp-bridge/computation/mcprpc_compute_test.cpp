// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/mcp-bridge/computation/mcprpc_compute.h"

using namespace zx::mcp;

// ---- ParseRequest ----------------------------------------------------------

TEST(McpRpc, ParsesFullRequest)
{
	RpcRequest r = ParseRequest("{\"id\":7,\"cmd\":\"sim.step\",\"args\":{\"tics\":35}}");
	EXPECT_TRUE(r.valid);
	EXPECT_EQ(r.id, 7);
	EXPECT_EQ(r.cmd, "sim.step");
	long tics = 0;
	EXPECT_TRUE(GetInt(r.args, "tics", tics));
	EXPECT_EQ(tics, 35);
}

TEST(McpRpc, ParsesRequestWithNoArgs)
{
	RpcRequest r = ParseRequest("{\"id\":1,\"cmd\":\"ping\"}");
	EXPECT_TRUE(r.valid);
	EXPECT_EQ(r.id, 1);
	EXPECT_EQ(r.cmd, "ping");
	EXPECT_EQ(r.args, "{}"); // defaulted
}

TEST(McpRpc, NonRequestLineIsInvalid)
{
	EXPECT_FALSE(ParseRequest("{\"t\":\"event\",\"event\":\"tic\"}").valid);
	EXPECT_FALSE(ParseRequest("not json at all").valid);
	EXPECT_FALSE(ParseRequest("{\"cmd\":\"\"}").valid); // empty cmd
}

TEST(McpRpc, MissingIdDefaultsToMinusOne)
{
	RpcRequest r = ParseRequest("{\"cmd\":\"ping\"}");
	EXPECT_TRUE(r.valid);
	EXPECT_EQ(r.id, -1);
}

TEST(McpRpc, NestedArgsObjectSurvivesBraceMatching)
{
	RpcRequest r = ParseRequest("{\"id\":2,\"cmd\":\"x\",\"args\":{\"a\":{\"b\":1},\"c\":2}}");
	ASSERT_TRUE(r.valid);
	EXPECT_EQ(r.args, "{\"a\":{\"b\":1},\"c\":2}");
	long c = 0;
	EXPECT_TRUE(GetInt(r.args, "c", c));
	EXPECT_EQ(c, 2);
}

TEST(McpRpc, BraceInsideArgsStringDoesNotEndTheObject)
{
	RpcRequest r = ParseRequest("{\"id\":3,\"cmd\":\"console.exec\",\"args\":{\"text\":\"summon }evil{\"}}");
	ASSERT_TRUE(r.valid);
	std::string text;
	EXPECT_TRUE(GetStr(r.args, "text", text));
	EXPECT_EQ(text, "summon }evil{");
}

// ---- GetInt / GetStr -------------------------------------------------------

TEST(McpRpc, GetIntHandlesNegativeAndMissing)
{
	long v = 999;
	EXPECT_TRUE(GetInt("{\"n\":-42}", "n", v));
	EXPECT_EQ(v, -42);
	EXPECT_FALSE(GetInt("{\"n\":-42}", "missing", v));
}

TEST(McpRpc, GetFloatParsesSignFractionAndInteger)
{
	double v = -1.0;
	EXPECT_TRUE(GetFloat("{\"x\":0.75}", "x", v));
	EXPECT_NEAR(v, 0.75, 1e-9);
	EXPECT_TRUE(GetFloat("{\"x\":-0.5}", "x", v));
	EXPECT_NEAR(v, -0.5, 1e-9);
	EXPECT_TRUE(GetFloat("{\"x\":3}", "x", v));       // bare integer parses as float
	EXPECT_NEAR(v, 3.0, 1e-9);
	EXPECT_TRUE(GetFloat("{\"x\":+1.25}", "x", v));   // leading + sign
	EXPECT_NEAR(v, 1.25, 1e-9);
}

TEST(McpRpc, GetFloatRoundsOnceToTheNearestDouble)
{
	double v = 0.0;
	EXPECT_TRUE(GetFloat("{\"x\":10.546875}", "x", v));
	EXPECT_EQ(v, 10.546875);
	EXPECT_TRUE(GetFloat("{\"x\":-10.546875}", "x", v));
	EXPECT_EQ(v, -10.546875);
	EXPECT_TRUE(GetFloat("{\"x\":0.3}", "x", v));
	EXPECT_EQ(v, 0.3);
	EXPECT_TRUE(GetFloat("{\"x\":0.007}", "x", v));  // [MGOOOOOO] leading fraction zeros still count as places
	EXPECT_EQ(v, 0.007);
	EXPECT_TRUE(GetFloat("{\"x\":1.5.3}", "x", v));  // [MGOOOOOO] a second point ends the number
	EXPECT_EQ(v, 1.5);
	EXPECT_TRUE(GetFloat("{\"x\":12345678901234567890}", "x", v));  // [MGOOOOOO] digits past 18 scale the integer
	EXPECT_NEAR(v, 12345678901234567890.0, 1e5);
	EXPECT_TRUE(GetFloat("{\"x\":0.12345678901234567890}", "x", v));  // [MGOOOOOO] and are dropped from a fraction
	EXPECT_NEAR(v, 0.1234567890123456789, 1e-16);
	EXPECT_TRUE(GetFloat("{\"x\":-2.5", "x", v));  // [MGOOOOOO] a number may end the text
	EXPECT_EQ(v, -2.5);
	EXPECT_FALSE(GetFloat("{\"x\":", "x", v));  // [MGOOOOOO] and text ending before one holds none
	EXPECT_EQ(v, -2.5);
}

TEST(McpRpc, GetFloatRejectsMissingAndNonNumeric)
{
	double v = 42.0;
	EXPECT_FALSE(GetFloat("{\"x\":0.75}", "missing", v));
	EXPECT_FALSE(GetFloat("{\"x\":\"str\"}", "x", v)); // a string value is not a number
	EXPECT_FALSE(GetFloat("{\"x\":.}", "x", v));       // no digits at all
	EXPECT_NEAR(v, 42.0, 1e-9);                        // out untouched on failure
}

TEST(McpRpc, DegreesToViewUnitsIsExactForDivisorsAndSigned)
{
	EXPECT_EQ(DegreesToViewUnits(135.0), 24576); // the scenario angle -- exact
	EXPECT_EQ(DegreesToViewUnits(90.0), 16384);
	EXPECT_EQ(DegreesToViewUnits(180.0), 32768);
	EXPECT_EQ(DegreesToViewUnits(360.0), 65536);
	EXPECT_EQ(DegreesToViewUnits(0.0), 0);
	EXPECT_EQ(DegreesToViewUnits(-45.0), -8192); // sign preserved
	// arbitrary angle rounds to nearest BAM step (10 deg = 1820.44 -> 1820)
	EXPECT_EQ(DegreesToViewUnits(10.0), 1820);
}

TEST(McpRpc, GetStrDecodesEscapes)
{
	std::string out;
	EXPECT_TRUE(GetStr("{\"s\":\"a\\nb\\t\\\"c\\\\d\"}", "s", out));
	EXPECT_EQ(out, "a\nb\t\"c\\d");
}

TEST(McpRpc, GetStrDecodesCarriageReturnSlashAndUnknownEscapes)
{
	// \r and \/ decode to their characters; an unknown escape (\q) keeps the escaped char verbatim.
	std::string out;
	EXPECT_TRUE(GetStr("{\"s\":\"a\\rb\\/c\\qd\"}", "s", out));
	EXPECT_EQ(out, "a\rb/cqd");
}

TEST(McpRpc, GetStrRejectsUnterminated)
{
	std::string out;
	EXPECT_FALSE(GetStr("{\"s\":\"oops", "s", out));
}

// ---- Framing ---------------------------------------------------------------

TEST(McpRpc, BuildOkResponseWrapsBody)
{
	EXPECT_EQ(BuildOkResponse(5, "{\"pong\":true}"),
		"{\"id\":5,\"ok\":true,\"result\":{\"pong\":true}}");
}

TEST(McpRpc, BuildErrResponseEscapesMessage)
{
	EXPECT_EQ(BuildErrResponse(9, "bad \"cmd\""),
		"{\"id\":9,\"ok\":false,\"error\":\"bad \\\"cmd\\\"\"}");
}

TEST(McpRpc, BuildEventWrapsData)
{
	EXPECT_EQ(BuildEvent("stepped", "{\"leveltime\":70}"),
		"{\"t\":\"event\",\"event\":\"stepped\",\"data\":{\"leveltime\":70}}");
	// empty data becomes {}
	EXPECT_EQ(BuildEvent("mapload", ""),
		"{\"t\":\"event\",\"event\":\"mapload\",\"data\":{}}");
}

TEST(McpRpc, RoundTripRequestThenResponse)
{
	RpcRequest r = ParseRequest("{\"id\":11,\"cmd\":\"sim.seed\",\"args\":{\"value\":123}}");
	ASSERT_TRUE(r.valid);
	long seed = 0;
	ASSERT_TRUE(GetInt(r.args, "value", seed));
	std::string body = "{\"rngseed\":" + std::to_string(seed) + "}";
	EXPECT_EQ(BuildOkResponse(r.id, body), "{\"id\":11,\"ok\":true,\"result\":{\"rngseed\":123}}");
}

// ---- State hash ------------------------------------------------------------

TEST(McpRpc, HashIsDeterministicAndOrderSensitive)
{
	uint64_t a = FnvMixU64(FnvMixU64(FnvInit(), 100), 200);
	uint64_t b = FnvMixU64(FnvMixU64(FnvInit(), 100), 200);
	uint64_t c = FnvMixU64(FnvMixU64(FnvInit(), 200), 100); // swapped
	EXPECT_EQ(a, b);            // same inputs, same order -> equal (the desync-detect invariant)
	EXPECT_NE(a, c);            // order matters
}

TEST(McpRpc, HashDetectsASingleFieldDifference)
{
	// Two "actors" identical but for one health value -> different fingerprints.
	uint64_t h1 = FnvMixU64(FnvMixU64(FnvMixU64(FnvInit(), 10), 20), 100);
	uint64_t h2 = FnvMixU64(FnvMixU64(FnvMixU64(FnvInit(), 10), 20), 99);
	EXPECT_NE(h1, h2);
}

TEST(McpRpc, ABridgePauseReadsNoDemoCommands)
{
	EXPECT_EQ(ComputeTiccmdSource(false, 0, false), TiccmdSource::Local);
	EXPECT_EQ(ComputeTiccmdSource(true, -1, true), TiccmdSource::Local);   // alt-tab pause, as stock
	EXPECT_EQ(ComputeTiccmdSource(true, 0, false), TiccmdSource::Demo);
	EXPECT_EQ(ComputeTiccmdSource(true, 1, false), TiccmdSource::Demo);    // a pause the demo recorded keeps reading
	EXPECT_EQ(ComputeTiccmdSource(true, 1, true), TiccmdSource::Held);
	EXPECT_EQ(ComputeTiccmdSource(true, 0, true), TiccmdSource::Demo);     // the hold ended with the pause
}

TEST(McpRpc, FrameRandomStreamsAreTheProjectileDecalsAndTheFace)
{
	const std::vector<std::string> &s = ComputeFrameRandomStreams();
	EXPECT_EQ(s, (std::vector<std::string>{ "ProjDecal", "MugShot" }));
}

TEST(McpRpc, HashMixStrDistinguishesStrings)
{
	EXPECT_NE(FnvMixStr(FnvInit(), "MAP01"), FnvMixStr(FnvInit(), "MAP02"));
	EXPECT_EQ(FnvMixStr(FnvInit(), "MAP01"), FnvMixStr(FnvInit(), "MAP01"));
}

// ---- Step planning ---------------------------------------------------------

TEST(McpRpc, StepTargetAddsTicsAndClampsToOne)
{
	EXPECT_EQ(StepTarget(70, 35), 105);
	EXPECT_EQ(StepTarget(70, 0), 71);   // clamped to at least one tic
	EXPECT_EQ(StepTarget(70, -5), 71);
}

TEST(McpRpc, StepCompleteWhenClockReachesTarget)
{
	EXPECT_FALSE(StepComplete(104, 105));
	EXPECT_TRUE(StepComplete(105, 105));
	EXPECT_TRUE(StepComplete(106, 105)); // overshoot still complete
}

// [Doruk-Aksoy] A frame that runs several tics stops at the step's target, not at the frame's end.
TEST(McpRpc, StepHoldsTheTicThatWouldPassItsTarget)
{
	EXPECT_TRUE(ComputeStepHoldsTic(true, true, 105, 105));
	EXPECT_FALSE(ComputeStepHoldsTic(true, true, 104, 105));
	EXPECT_FALSE(ComputeStepHoldsTic(false, true, 105, 105));
	EXPECT_FALSE(ComputeStepHoldsTic(true, false, 105, 105));
}

// ---- Perf summary ----------------------------------------------------------

TEST(McpRpc, PerfSummaryJsonRoundsToThreeDecimals)
{
	std::vector<double> f(4, 8.0);
	std::string j = PerfSummaryJson(zx::perfstats::ComputeFrameTimeSummary(f));
	EXPECT_NE(j.find("\"mean_ms\":8.000"), std::string::npos);
	EXPECT_NE(j.find("\"fps_avg\":125.000"), std::string::npos);
	EXPECT_NE(j.find("\"n\":4"), std::string::npos);
}

// [rc4l] The three ways a caller writes a flag, and the one that used to be misread.
TEST(McpRpc, GetBoolReadsJsonBooleans)
{
	bool on = true;
	EXPECT_TRUE(zx::mcp::GetBool("{\"on\":false}", "on", on));
	EXPECT_FALSE(on);
	on = false;
	EXPECT_TRUE(zx::mcp::GetBool("{\"on\":true}", "on", on));
	EXPECT_TRUE(on);
}

TEST(McpRpc, GetBoolReadsOneAndZero)
{
	bool on = true;
	EXPECT_TRUE(zx::mcp::GetBool("{\"on\":0}", "on", on));
	EXPECT_FALSE(on);
	on = false;
	EXPECT_TRUE(zx::mcp::GetBool("{\"on\":1}", "on", on));
	EXPECT_TRUE(on);
}

TEST(McpRpc, GetBoolLeavesTheDefaultWhenTheKeyIsAbsent)
{
	bool on = true;
	EXPECT_FALSE(zx::mcp::GetBool("{\"tics\":4}", "on", on));
	EXPECT_TRUE(on);
}

// The bug itself: GetInt cannot read `false`, so a caller defaulting to true kept its default and
// did the opposite of what was asked. Pinned so nobody wires a flag through GetInt again.
TEST(McpRpc, GetIntCannotReadAJsonBoolean)
{
	long v = 1;
	EXPECT_FALSE(zx::mcp::GetInt("{\"on\":false}", "on", v));
	EXPECT_EQ(1, v);
}

// ---- Held console commands -------------------------------------------------

// [Doruk-Aksoy] A command arriving while the engine starts (a wad_reload restart) is held, not run, so the console cannot store it as a thinker the title throws away.
TEST(McpHeldCommands, ACommandDuringStartupIsHeldAndRunsOnceUp)
{
	HeldCommands held;
	EXPECT_TRUE(ComputeHoldCommand(held, "wad_reload a.wad", true));
	EXPECT_TRUE(ComputeReleaseCommands(held, true).empty());
	EXPECT_EQ(std::vector<std::string>{ "wad_reload a.wad" }, ComputeReleaseCommands(held, false));
	EXPECT_TRUE(ComputeReleaseCommands(held, false).empty());
}

// [Doruk-Aksoy] Once up, a command runs at once; one arriving behind held ones waits its turn, so they run in the order sent.
TEST(McpHeldCommands, CommandsRunInTheOrderSent)
{
	HeldCommands held;
	EXPECT_FALSE(ComputeHoldCommand(held, "god", false));
	EXPECT_TRUE(ComputeHoldCommand(held, "first", true));
	EXPECT_TRUE(ComputeHoldCommand(held, "second", false));
	EXPECT_EQ((std::vector<std::string>{ "first", "second" }), ComputeReleaseCommands(held, false));
	EXPECT_FALSE(ComputeHoldCommand(held, "third", false));
}

// [Doruk-Aksoy] Every parity shot of ours carried the PAUSE sign the bridge's own pause drew, where UZDoom's had none.
TEST(PauseSign, DrawnForAPlayersPauseNotTheBridgesOrUnderAMenu)
{
	EXPECT_TRUE(zx::mcp::ComputeDrawPauseSign(true, false, false));
	EXPECT_FALSE(zx::mcp::ComputeDrawPauseSign(true, false, true));
	EXPECT_FALSE(zx::mcp::ComputeDrawPauseSign(true, true, false));
	EXPECT_FALSE(zx::mcp::ComputeDrawPauseSign(false, false, false));
}
