// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/effects/computation/acsscan_compute.h"

#include <gtest/gtest.h>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

using namespace zx::effects;

namespace {

// [Doruk-Aksoy] A module built word by word, as ACSE lays out p-codes and their operands, with a byte form for ACSe's one-byte operands.
struct Code
{
	std::vector<uint8_t> bytes;
	bool compressed = false;

	Code &Op(int op)
	{
		if (!compressed) return Word(op);
		if (op >= 240) { bytes.push_back(uint8_t(240 + ((op - 240) >> 8))); bytes.push_back(uint8_t((op - 240) & 0xff)); }
		else bytes.push_back(uint8_t(op));
		return *this;
	}
	Code &Word(int32_t w)
	{
		for (int i = 0; i < 4; i++) bytes.push_back(uint8_t(uint32_t(w) >> (8 * i)));
		return *this;
	}
	Code &Byte(int b) { bytes.push_back(uint8_t(b)); return *this; }
	Code &Arg(int a) { return compressed ? Byte(a) : Word(a); }
	int32_t At() const { return int32_t(bytes.size()); }
};

ScriptScan Scan(const Code &c, uint32_t start = 0)
{
	return ComputeScriptScan(c.bytes.data(), c.bytes.size(), start, c.compressed);
}

Code Make(bool compressed)
{
	Code c;
	c.compressed = compressed;
	return c;
}

// [Doruk-Aksoy] SetActorState(0, "Standard") as ACC compiles it, its result dropped.
Code &SetOwnState(Code &c)
{
	return c.Op(kAcsPushByte).Byte(0).Op(kAcsPushByte).Byte(3).Op(kAcsTagString).Op(kAcsPushByte).Byte(0).Op(kAcsSetActorState).Op(kAcsDrop);
}

} // namespace

TEST(AcsScan, AThrottleScriptIsCosmeticInBothFormats)
{
	for (bool compressed : { false, true })
	{
		// [Doruk-Aksoy] if (GetCVar("cd_effectsthrottle") == 1) SetActorState(0, "Reduced");
		Code c = Make(compressed);
		c.Op(kAcsPushNumber).Word(7).Op(kAcsTagString).Op(kAcsGetCVar).Op(kAcsPushByte).Byte(1).Op(kAcsEq);
		const size_t jump = c.bytes.size();
		c.Op(kAcsIfNotGoto).Word(0);
		SetOwnState(c);
		const int32_t end = c.At();
		std::memcpy(&c.bytes[jump + (compressed ? 1 : 4)], &end, 4);
		c.Op(kAcsTerminate);
		const ScriptScan s = Scan(c);
		EXPECT_EQ(s.fault, ScriptFault::None) << compressed;
	}
}

TEST(AcsScan, PureOpsAndScriptVariablesPass)
{
	for (bool compressed : { false, true })
	{
		Code c = Make(compressed);
		c.Op(kAcsPush2Bytes).Byte(1).Byte(2).Op(kAcsAdd).Op(kAcsPush3Bytes).Byte(1).Byte(2).Byte(3).Op(kAcsPush4Bytes).Byte(1).Byte(2).Byte(3).Byte(4)
			.Op(kAcsPush5Bytes).Byte(1).Byte(2).Byte(3).Byte(4).Byte(5).Op(kAcsPushBytes).Byte(2).Byte(9).Byte(9)
			.Op(kAcsNegateLogical).Op(kAcsNegateBinary).Op(kAcsFixedMul).Op(kAcsAssignScriptVar).Arg(0).Op(kAcsPushScriptVar).Arg(0)
			.Op(kAcsAddScriptVar).Arg(1).Op(kAcsIncScriptVar).Arg(0).Op(kAcsDecScriptVar).Arg(0).Op(kAcsDup).Op(kAcsSwap)
			.Op(kAcsDrop).Op(kAcsDrop).Op(kAcsDrop).Op(kAcsNop).Op(kAcsTerminate);
		EXPECT_EQ(Scan(c).fault, ScriptFault::None) << compressed;
	}
}

TEST(AcsScan, EveryArithmeticOpPasses)
{
	const int binary[] = { kAcsAdd, kAcsSubtract, kAcsMultiply, kAcsDivide, kAcsModulus, kAcsEq, kAcsNe, kAcsLt, kAcsGt, kAcsLe, kAcsGe,
		kAcsAndLogical, kAcsOrLogical, kAcsAndBitwise, kAcsOrBitwise, kAcsEorBitwise, kAcsLShift, kAcsRShift, kAcsFixedMul, kAcsFixedDiv };
	for (int op : binary)
	{
		Code c = Make(false);
		c.Op(kAcsPushByte).Byte(1).Op(kAcsPushByte).Byte(2).Op(op).Op(kAcsTerminate);
		EXPECT_EQ(Scan(c).fault, ScriptFault::None) << op;
	}
	for (int op : { kAcsNegateLogical, kAcsUnaryMinus, kAcsNegateBinary, kAcsTagString, kAcsGetCVar })
	{
		Code c = Make(false);
		c.Op(kAcsPushByte).Byte(1).Op(op).Op(kAcsTerminate);
		EXPECT_EQ(Scan(c).fault, ScriptFault::None) << op;
	}
	for (int op : { kAcsAssignScriptVar, kAcsAddScriptVar, kAcsSubScriptVar, kAcsMulScriptVar, kAcsDivScriptVar, kAcsModScriptVar })
	{
		Code c = Make(true);
		c.Op(kAcsPushByte).Byte(1).Op(op).Arg(0).Op(kAcsTerminate);
		EXPECT_EQ(Scan(c).fault, ScriptFault::None) << op;
	}
	Code branch = Make(false);
	branch.Op(kAcsPushByte).Byte(1).Op(kAcsIfGoto).Word(13).Op(kAcsTerminate);
	EXPECT_EQ(Scan(branch).fault, ScriptFault::None);
}

TEST(AcsScan, EveryBranchOfASwitchIsFollowed)
{
	// [Doruk-Aksoy] A CASEGOTO to a Delay, then a sorted table whose second case waits too.
	Code c = Make(false);
	c.Op(kAcsPushByte).Byte(1).Op(kAcsCaseGoto).Word(1).Word(0);
	const size_t caseTarget = c.bytes.size() - 4;
	c.Op(kAcsCaseGotoSorted);
	while (c.bytes.size() % 4) c.Byte(0);
	c.Word(2).Word(1);
	const size_t first = c.bytes.size();
	c.Word(0).Word(2);
	const size_t second = c.bytes.size();
	c.Word(0).Op(kAcsDrop).Op(kAcsTerminate);
	const int32_t ok = c.At();
	c.Op(kAcsTerminate);
	const int32_t waits = c.At();
	c.Op(kAcsPushByte).Byte(5).Op(kAcsDelay);
	std::memcpy(&c.bytes[caseTarget], &ok, 4);
	std::memcpy(&c.bytes[first], &ok, 4);
	std::memcpy(&c.bytes[second], &waits, 4);
	const ScriptScan s = Scan(c);
	EXPECT_EQ(s.fault, ScriptFault::Waits);
	EXPECT_EQ(s.op, kAcsDelay);
	std::memcpy(&c.bytes[second], &ok, 4);
	EXPECT_EQ(Scan(c).fault, ScriptFault::None);
}

TEST(AcsScan, EachStackReachingACodeIsFollowed)
{
	// [Doruk-Aksoy] One branch gives SetActorState the tid 0 and the other 5, through the same code.
	Code c = Make(false);
	c.Op(kAcsPushScriptVar).Arg(0).Op(kAcsIfGoto).Word(0);
	const size_t toA = c.bytes.size() - 4;
	c.Op(kAcsPushByte).Byte(0).Op(kAcsGoto).Word(0);
	const size_t toB = c.bytes.size() - 4;
	const int32_t a = c.At();
	c.Op(kAcsPushByte).Byte(5);
	const int32_t b = c.At();
	c.Op(kAcsPushByte).Byte(3).Op(kAcsTagString).Op(kAcsPushByte).Byte(0).Op(kAcsSetActorState).Op(kAcsDrop).Op(kAcsTerminate);
	std::memcpy(&c.bytes[toA], &a, 4);
	std::memcpy(&c.bytes[toB], &b, 4);
	EXPECT_EQ(Scan(c).fault, ScriptFault::OtherActor);
}

TEST(AcsScan, AGrowingStackIsComplex)
{
	Code loop = Make(false);
	loop.Op(kAcsPushByte).Byte(1).Op(kAcsGoto).Word(0);
	EXPECT_EQ(Scan(loop).fault, ScriptFault::Complex);
	Code deep = Make(true);
	deep.Op(kAcsPushBytes).Byte(int(kAcsScanDepth) + 1);
	for (size_t i = 0; i <= kAcsScanDepth; i++) deep.Byte(0);
	deep.Op(kAcsTerminate);
	EXPECT_EQ(Scan(deep).fault, ScriptFault::Complex);
}

TEST(AcsScan, AGotoLoopEndsAtCodeAlreadySeen)
{
	Code c = Make(false);
	c.Op(kAcsNop).Op(kAcsGoto).Word(0);
	EXPECT_EQ(Scan(c).fault, ScriptFault::None);
}

TEST(AcsScan, WaitsAnOtherOpOrAnotherActorRefuse)
{
	for (int op : { kAcsSuspend, kAcsDelay, kAcsDelayDirect, kAcsRestart })
	{
		Code waits = Make(true);
		waits.Op(op);
		EXPECT_EQ(Scan(waits).fault, ScriptFault::Waits) << op;
	}
	Code other = Make(true);
	other.Op(500);
	const ScriptScan s = Scan(other);
	EXPECT_EQ(s.fault, ScriptFault::Op);
	EXPECT_EQ(s.op, 500);
	Code tid = Make(false);
	tid.Op(kAcsPushByte).Byte(5).Op(kAcsPushByte).Byte(3).Op(kAcsPushByte).Byte(0).Op(kAcsSetActorState);
	EXPECT_EQ(Scan(tid).fault, ScriptFault::OtherActor);
	Code unknownTid = Make(false);
	unknownTid.Op(kAcsPushScriptVar).Arg(0).Op(kAcsPushByte).Byte(3).Op(kAcsPushByte).Byte(0).Op(kAcsSetActorState);
	EXPECT_EQ(Scan(unknownTid).fault, ScriptFault::OtherActor);
	Code shallow = Make(false);
	shallow.Op(kAcsPushByte).Byte(0).Op(kAcsSetActorState);
	EXPECT_EQ(Scan(shallow).fault, ScriptFault::OtherActor);
	Code popped = Make(false);
	popped.Op(kAcsDrop).Op(kAcsSwap).Op(kAcsDup).Op(kAcsTerminate);
	EXPECT_EQ(Scan(popped).fault, ScriptFault::None);
}

TEST(AcsScan, ATruncatedOperandOrAnEndWithoutTerminateIsOutOfBounds)
{
	const int reads[] = { kAcsPushNumber, kAcsPushByte, kAcsPushBytes, kAcsPush2Bytes, kAcsPushScriptVar, kAcsIncScriptVar,
		kAcsAssignScriptVar, kAcsGoto, kAcsIfGoto, kAcsCaseGoto, kAcsCaseGotoSorted };
	for (int op : reads)
	{
		Code c = Make(false);
		c.Op(op);
		EXPECT_EQ(Scan(c).fault, ScriptFault::Bounds) << op;
	}
	Code unaligned = Make(true);
	unaligned.Op(kAcsCaseGotoSorted);
	EXPECT_EQ(Scan(unaligned).fault, ScriptFault::Bounds);
	Code bytes = Make(false);
	bytes.Op(kAcsPushBytes).Byte(3).Byte(1);
	EXPECT_EQ(Scan(bytes).fault, ScriptFault::Bounds);
	Code table = Make(false);
	table.Op(kAcsCaseGotoSorted).Word(1).Word(4);
	EXPECT_EQ(Scan(table).fault, ScriptFault::Bounds);
	Code negative = Make(false);
	negative.Op(kAcsCaseGotoSorted).Word(-1);
	EXPECT_EQ(Scan(negative).fault, ScriptFault::Bounds);
	Code word = Make(false);
	word.Byte(1).Byte(0);
	EXPECT_EQ(Scan(word).fault, ScriptFault::Bounds);
	Code wide = Make(true);
	wide.Byte(241);
	EXPECT_EQ(Scan(wide).fault, ScriptFault::Bounds);
	Code empty = Make(true);
	EXPECT_EQ(Scan(empty).fault, ScriptFault::Bounds);
	Code runsOff = Make(false);
	runsOff.Op(kAcsNop);
	EXPECT_EQ(Scan(runsOff).fault, ScriptFault::Bounds);
	Code far = Make(false);
	far.Op(kAcsGoto).Word(4096);
	EXPECT_EQ(Scan(far).fault, ScriptFault::Bounds);
}

TEST(AcsScan, FaultTexts)
{
	const ScriptFault all[] = { ScriptFault::Waits, ScriptFault::Op, ScriptFault::OtherActor, ScriptFault::Bounds, ScriptFault::Complex };
	for (ScriptFault f : all) EXPECT_GT(std::strlen(ComputeScriptFaultText(f)), 0u);
	EXPECT_STREQ(ComputeScriptFaultText(ScriptFault::None), "");
}
