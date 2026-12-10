// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The interpreter's pair counts for fua_zs_pairs, and the pairs it runs fused.
#include "gtest/gtest.h"
#include "features/zscript/vm/vmpairs.h"
#include "features/zscript/vm/vmintern.h"
#include "features/zscript/headless/harness.h"
#include "dobject.h"
#include "headless.h"
#include <string>
#include <utility>

TEST(Pairs, OnlyNeighboursRunBackToBackCount)
{
	zs::VMOP code[4] = {};
	code[0].op = zs::OP_LI;
	code[1].op = zs::OP_ADD_RR;
	code[2].op = zs::OP_JMP;
	code[3].op = zs::OP_RET;
	zs::ClearPairs();
	zs::CountPair(&code[0]);
	zs::CountPair(&code[1]);
	zs::CountPair(&code[2]);
	zs::CountPair(&code[0]);
	zs::CountPair(&code[1]);
	zs::CountPair(&code[3]);
	const uint64_t *counts = zs::PairCounts();
	EXPECT_EQ(counts[zs::OP_LI * 256 + zs::OP_ADD_RR], 2u);
	EXPECT_EQ(counts[zs::OP_ADD_RR * 256 + zs::OP_JMP], 1u);
	EXPECT_EQ(counts[zs::OP_JMP * 256 + zs::OP_LI], 0u);
	EXPECT_EQ(counts[zs::OP_ADD_RR * 256 + zs::OP_RET], 0u);
	zs::ClearPairs();
	zs::CountPair(&code[1]);
	EXPECT_EQ(zs::PairCounts()[zs::OP_LI * 256 + zs::OP_ADD_RR], 0u);
}

TEST(Pairs, AnOpcodeIsNamedAsTheTableSpellsIt)
{
	EXPECT_EQ(std::string(zs::OpcodeName(zs::OP_ADD_RR)), "ADD_RR");
	EXPECT_EQ(std::string(zs::OpcodeName(zs::OP_ADDI_SW)), "ADDI_SW");
	EXPECT_EQ(std::string(zs::OpcodeName(zs::NUM_OPS)), "");
	EXPECT_EQ(std::string(zs::OpcodeName(-1)), "");
}

namespace {

// [rc4l] Each fused pair as script writes it: arguments into a call, an int field's increment and a double field's compound assignment.
std::string FusedScript(const std::string &cls)
{
	return "version \"4.15.1\"\n"
		"class " + cls + "Box { int steps; double drift; }\n"
		"class " + cls + "\n"
		"{\n"
		"	static int Sum3(int a, int b, int c) { return a * 100 + b * 10 + c; }\n"
		"	static void Step(" + cls + "Box b) { b.steps++; b.drift += b.steps * 0.5; }\n"
		"	static void Run()\n"
		"	{\n"
		"		let b = new(\"" + cls + "Box\");\n"
		"		for (int i = 0; i < 4; i++) Step(b);\n"
		"		Console.Printf(\"sum %d steps %d drift %.1f\", Sum3(1, 2, 3), b.steps, b.drift);\n"
		"	}\n"
		"}\n";
}

// [rc4l] Whether a compiled function holds the opcode.
bool Holds(const std::string &cls, const char *func, int op)
{
	auto *fn = static_cast<zs::VMScriptFunction *>(PClass::FindFunction(FName(cls.c_str()), FName(func)));
	if (fn == nullptr) return false;
	for (int i = 0; i < fn->CodeSize; i++) if (fn->Code[i].op == op) return true;
	return false;
}

} // namespace

TEST(Pairs, FusedPairsCompileIntoTheirFusedOpcodesAndRunAsTheirTwoInstructionsDo)
{
	const std::pair<std::string, zs::EVMEngine> engines[] = { { "FusedChecked", zs::VMEngine_Checked }, { "FusedUnchecked", zs::VMEngine_Unchecked } };
	for (const auto &run : engines)
	{
		const std::string &cls = run.first;
		ASSERT_TRUE(zs_harness::Start());
		zs::VMSelectEngine(run.second);
		zs_headless::TakeOutput();
		ASSERT_EQ(zs_harness::Compile({ { "zscript.zs", FusedScript(cls) } }, { "zscript.zs" }), 0) << zs_headless::TakeOutput();
		zs_headless::TakeOutput();
		EXPECT_TRUE(Holds(cls, "Run", zs::OP_PARAM_PARAM));
		EXPECT_TRUE(Holds(cls, "Run", zs::OP_PARAM_CALL_K));
		EXPECT_TRUE(Holds(cls, "Step", zs::OP_ADDA_RK_LW));
		EXPECT_TRUE(Holds(cls, "Step", zs::OP_ADDA_RK_LDP));
		EXPECT_TRUE(Holds(cls, "Step", zs::OP_ADDI_SW));
		EXPECT_TRUE(zs_harness::CallStatic(cls.c_str(), "Run"));
		EXPECT_EQ(zs_headless::TakeOutput(), "sum 123 steps 4 drift 5.0\n");
	}
	zs::VMSelectEngine(zs::VMEngine_Default);
}

TEST(Pairs, AFusedOpcodeStartsWithItsFirstAndAnyOtherIsItself)
{
	EXPECT_EQ(zs::UnfusedOp(zs::OP_PARAM_CALL_K), zs::OP_PARAM);
	EXPECT_EQ(zs::UnfusedOp(zs::OP_ADDI_SW), zs::OP_ADDI);
	EXPECT_EQ(zs::UnfusedOp(zs::OP_LW), zs::OP_LW);
	zs::VMOP code[3] = {};
	code[0].op = zs::OP_ADDI;
	code[1].op = zs::OP_SW;
	code[2].op = zs::OP_ADDI;
	zs::FuseCode(code, 3);
	EXPECT_EQ(code[0].op, zs::OP_ADDI_SW);
	EXPECT_EQ(code[1].op, zs::OP_SW);
	EXPECT_EQ(code[2].op, zs::OP_ADDI);
}
