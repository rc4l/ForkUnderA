// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Engine fields in fixed point and BAM read and write as doubles through their own instructions, on a probe shaped like an actor's fields.

#include <gtest/gtest.h>
#include <set>
#include <string>
#include "basictypes.h"
#include "cmdlib.h"
#include "tables.h"
#include "features/zscript/headless/harness.h"
#include "features/zscript/core/types.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/vm/vmintern.h"
#include "dobject.h"
#include "headless.h"

namespace
{
	// [rc4l] The engine's own types, as an actor holds them.
	struct FFixedProbe
	{
		angle_t angle;
		fixed_t pos;
		fixed_t list[4];
		angle_t turns[3];
		angle_t pitch;
		fixed_t x, y, z;
		fixed_t scaleX, scaleY;
	};

	// [rc4l] Two fixed_t fields, which a Vector3 is too long for.
	struct FBadVectorProbe
	{
		fixed_t x, y;
	};

	// [rc4l] A field the script declares as an int though the engine keeps it in fixed point.
	struct FBadProbe
	{
		fixed_t pos;
	};
}

FFixedProbe fixedProbeInstance;

// [rc4l] A native struct global is a reference, as UZDoom's Level is a pointer to the level.
FFixedProbe *fixedProbePointer = &fixedProbeInstance;

namespace zs
{
	DEFINE_FIELD_FIXED(FFixedProbe, pos, pos)
	DEFINE_FIELD_BAM(FFixedProbe, angle, angle)
	DEFINE_FIELD_FIXED(FFixedProbe, list, list)
	DEFINE_FIELD_BAM(FFixedProbe, turns, turns)
	DEFINE_FIELD_BAM(FFixedProbe, pitch, pitch)
	DEFINE_FIELD_FIXED_VECTOR(FFixedProbe, x, z, vec)
	DEFINE_FIELD_FIXED_VECTOR(FFixedProbe, scaleX, scaleY, scale)
	DEFINE_FIELD_FIXED_VECTOR(FBadVectorProbe, x, y, badvec)
	DEFINE_GLOBAL_NAMED(fixedProbePointer, probeFields)
	DEFINE_FIELD_FIXED(FBadProbe, pos, pos)
}

namespace
{
	const char *const ProbeDeclarations =
		"version \"4.15.1\"\n"
		"struct FixedProbe native\n"
		"{\n"
		"	native double pos;\n"
		"	native double angle;\n"
		"	native double list[4];\n"
		"	native double turns[3];\n"
		"	native double pitch;\n"
		"	native Vector3 vec;\n"
		"	native Vector2 scale;\n"
		"}\n"
		"struct _ native\n"
		"{\n"
		"	native FixedProbe probeFields;\n"
		"}\n";

	const char *const ProbeScript =
		"version \"4.15.1\"\n"
		"class FixedFieldsTest\n"
		"{\n"
		"	static void Read()\n"
		"	{\n"
		"		Console.Printf(\"pos %.4f angle %.1f\", probeFields.pos, probeFields.angle);\n"
		"		for (int i = 0; i < 4; i++) Console.Printf(\"list %d %.1f\", i, probeFields.list[i]);\n"
		"		for (int i = 0; i < 3; i++) Console.Printf(\"turn %d %.1f\", i, probeFields.turns[i]);\n"
		"		Console.Printf(\"fixed index %.1f %.1f\", probeFields.list[3], probeFields.turns[2]);\n"
		"	}\n"
		"	static void Write()\n"
		"	{\n"
		"		probeFields.pos = 2.25;\n"
		"		probeFields.pos += 0.5;\n"
		"		probeFields.angle = -90;\n"
		"		probeFields.angle += 450;\n"
		"		for (int i = 0; i < 4; i++) probeFields.list[i] = i * 0.5;\n"
		"		for (int i = 0; i < 3; i++) probeFields.turns[i] = i * 120;\n"
		"		probeFields.list[0] = 1 / 3.;\n"
		"		probeFields.turns[0] = 45;\n"
		"		let a = probeFields.pos;\n"
		"		double b = probeFields.angle;\n"
		"		Console.Printf(\"local %.2f %.1f\", a, b);\n"
		"	}\n"
		"	static void Vectors()\n"
		"	{\n"
		"		Vector3 v = probeFields.vec;\n"
		"		Console.Printf(\"vec %.2f %.2f %.2f xy %.2f %.2f z %.2f scale %.2f %.2f\", v.x, v.y, v.z, probeFields.vec.xy.x, probeFields.vec.xy.y, probeFields.vec.z, probeFields.scale.x, probeFields.scale.y);\n"
		"		probeFields.vec = (1.5, -2, 0.25);\n"
		"		probeFields.vec += (1, 1, 1);\n"
		"		probeFields.vec.z = 7;\n"
		"		probeFields.scale = probeFields.vec.xy * 2;\n"
		"		Console.Printf(\"length %.3f\", probeFields.scale.Length());\n"
		"	}\n"
		"}\n";

	// [rc4l] Declares the probe in the library and compiles the script that reads and writes it, once per process.
	::testing::AssertionResult StartProbe()
	{
		static int started = -1;
		static std::string output;
		if (started < 0)
		{
			started = zs_harness::Start() && zs_harness::CompileInLibrary({ { "fixedprobe.zs", ProbeDeclarations } }, { "fixedprobe.zs" }) == 0 &&
				zs_harness::Compile({ { "zscript.zs", ProbeScript } }, { "zscript.zs" }) == 0;
			output = zs_headless::TakeOutput();
		}
		if (started == 1) return ::testing::AssertionSuccess();
		return ::testing::AssertionFailure() << output;
	}
}

namespace
{
	// [rc4l] The instructions a compiled script function holds.
	std::set<int> OpsOf(const char *cls, const char *func)
	{
		std::set<int> found;
		auto fn = static_cast<zs::VMScriptFunction *>(PClass::FindFunction(FName(cls), FName(func)));
		for (int i = 0; fn != nullptr && i < fn->CodeSize; i++) found.insert(fn->Code[i].op);
		return found;
	}
}

TEST(FixedFields, ReadAsDoubles)
{
	ASSERT_TRUE(StartProbe());
	fixedProbeInstance.pos = fixed_t::FromRaw(98304);
	fixedProbeInstance.angle = ANGLE_90;
	const int64_t list[4] = { 0, 65536, 131072, -65536 };
	for (int i = 0; i < 4; i++) fixedProbeInstance.list[i] = fixed_t::FromRaw(list[i]);
	fixedProbeInstance.turns[0] = 0;
	fixedProbeInstance.turns[1] = ANGLE_180;
	fixedProbeInstance.turns[2] = ANGLE_270;

	ASSERT_TRUE(zs_harness::CallStatic("FixedFieldsTest", "Read"));
	EXPECT_EQ(zs_headless::TakeOutput(),
		"pos 1.5000 angle 90.0\n"
		"list 0 0.0\nlist 1 1.0\nlist 2 2.0\nlist 3 -1.0\n"
		"turn 0 0.0\nturn 1 180.0\nturn 2 270.0\n"
		"fixed index -1.0 270.0\n");
}

TEST(FixedFields, WrittenDoublesRoundAndWrap)
{
	ASSERT_TRUE(StartProbe());
	ASSERT_TRUE(zs_harness::CallStatic("FixedFieldsTest", "Write"));
	EXPECT_EQ(zs_headless::TakeOutput(), "local 2.75 0.0\n");
	EXPECT_EQ(fixedProbeInstance.pos.Raw(), 180224);
	EXPECT_EQ(fixedProbeInstance.angle, 0u);
	EXPECT_EQ(fixedProbeInstance.list[0].Raw(), 21845);
	EXPECT_EQ(fixedProbeInstance.list[1].Raw(), 32768);
	EXPECT_EQ(fixedProbeInstance.list[2].Raw(), 65536);
	EXPECT_EQ(fixedProbeInstance.list[3].Raw(), 98304);
	EXPECT_EQ(fixedProbeInstance.turns[0], ANGLE_45);
	EXPECT_EQ(fixedProbeInstance.turns[1], 0x55555555u);
	EXPECT_EQ(fixedProbeInstance.turns[2], 0xAAAAAAABu);
}

TEST(FixedFields, VectorsOfFixedReadAndWriteAsVectors)
{
	ASSERT_TRUE(StartProbe());
	fixedProbeInstance.x = fixed_t::FromRaw(65536);
	fixedProbeInstance.y = fixed_t::FromRaw(-32768);
	fixedProbeInstance.z = fixed_t::FromRaw(16384);
	fixedProbeInstance.scaleX = fixed_t::FromRaw(98304);
	fixedProbeInstance.scaleY = fixed_t::FromRaw(131072);
	ASSERT_TRUE(zs_harness::CallStatic("FixedFieldsTest", "Vectors"));
	EXPECT_EQ(zs_headless::TakeOutput(), "vec 1.00 -0.50 0.25 xy 1.00 -0.50 z 0.25 scale 1.50 2.00\nlength 5.385\n");
	EXPECT_EQ(fixedProbeInstance.x.Raw(), 2 * 65536 + 32768);
	EXPECT_EQ(fixedProbeInstance.y.Raw(), -65536);
	EXPECT_EQ(fixedProbeInstance.z.Raw(), 7 * 65536);
	EXPECT_EQ(fixedProbeInstance.scaleX.Raw(), 5 * 65536);
	EXPECT_EQ(fixedProbeInstance.scaleY.Raw(), -2 * 65536);
	// [rc4l] The VM has no fixed vector opcode, so each component is one converting instruction.
	const std::set<int> ops = OpsOf("FixedFieldsTest", "Vectors");
	EXPECT_EQ(ops.count(zs::OP_LFX), 1u);
	EXPECT_EQ(ops.count(zs::OP_SFX), 1u);
	for (int op : { zs::OP_LV2, zs::OP_LV3, zs::OP_SV2, zs::OP_SV3, zs::OP_LDP, zs::OP_SDP }) EXPECT_EQ(ops.count(op), 0u) << op;
}

TEST(FixedFields, AVectorOverFieldsOfTheWrongSpanIsAnError)
{
	ASSERT_TRUE(zs_harness::Start());
	zs_headless::TakeOutput();
	EXPECT_GT(zs_harness::CompileInLibrary({ { "badvec.zs", "version \"4.15.1\"\nstruct BadVectorProbe native { native Vector3 badvec; }\n" } }, { "badvec.zs" }), 0);
	const std::string out = zs_headless::TakeOutput();
	EXPECT_NE(out.find("mismatching sizes"), std::string::npos) << out;
}

TEST(FixedFields, AFixedFieldDeclaredAsIntIsAnError)
{
	ASSERT_TRUE(zs_harness::Start());
	zs_headless::TakeOutput();
	EXPECT_GT(zs_harness::CompileInLibrary({ { "badprobe.zs", "version \"4.15.1\"\nstruct BadProbe native { native int pos; }\n" } }, { "badprobe.zs" }), 0);
	const std::string out = zs_headless::TakeOutput();
	EXPECT_NE(out.find("BadProbe.pos' is fixed-point in the executable, so it must be declared double"), std::string::npos) << out;
}

TEST(FixedFields, ConvertedTypesKeepTheirValuesThroughTheTypeInterface)
{
	ASSERT_TRUE(zs_harness::Start());
	int64_t fixedRaw = 0;
	uint32_t bam = 0;
	zs::TypeFixed->SetValue(&fixedRaw, 1.25);
	EXPECT_EQ(fixedRaw, 81920);
	EXPECT_EQ(zs::TypeFixed->GetValueFloat(&fixedRaw), 1.25);
	zs::TypeFixed->SetValue(&fixedRaw, 3);
	EXPECT_EQ(zs::TypeFixed->GetValueInt(&fixedRaw), 3);
	zs::TypeBAM->SetValue(&bam, 180.0);
	EXPECT_EQ(bam, ANGLE_180);
	EXPECT_EQ(zs::TypeBAM->GetValueFloat(&bam), 180.0);
	EXPECT_STREQ(zs::TypeFixed->DescriptiveName(), "Fixed");
	EXPECT_STREQ(zs::TypeBAM->DescriptiveName(), "BAM");
}

TEST(FixedFields, EachAccessIsOneConvertingInstruction)
{
	ASSERT_TRUE(StartProbe());
	const std::set<int> read = OpsOf("FixedFieldsTest", "Read");
	for (int op : { zs::OP_LFX, zs::OP_LFX_R, zs::OP_LBAM, zs::OP_LBAM_R }) EXPECT_EQ(read.count(op), 1u) << op;
	const std::set<int> write = OpsOf("FixedFieldsTest", "Write");
	for (int op : { zs::OP_SFX, zs::OP_SBAM, zs::OP_LFX, zs::OP_LBAM }) EXPECT_EQ(write.count(op), 1u) << op;
	for (int op : { zs::OP_LDP, zs::OP_LDP_R, zs::OP_SDP, zs::OP_SDP_R }) EXPECT_EQ(read.count(op) + write.count(op), 0u) << op;
}

TEST(FixedFields, StoresPastTheConstantLimitTakeTheirOffsetFromARegister)
{
	ASSERT_TRUE(StartProbe());
	// [rc4l] A store's offset is the zero constant, so when 300 others come first the builder moves it into a register and the store takes its register form.
	std::string script = "version \"4.15.1\"\nclass FixedFieldsFar\n{\n\tstatic void Run()\n\t{\n\t\tint s = 7;\n";
	for (int i = 0; i < 300; i++) script += "\t\ts += " + std::to_string(100000 + i) + ";\n";
	script += "\t\tprobeFields.pos = 7.5;\n\t\tprobeFields.pitch = 30;\n\t}\n}\n";
	ASSERT_EQ(zs_harness::Compile({ { "zscript.zs", script } }, { "zscript.zs" }), 0) << zs_headless::TakeOutput();
	zs_headless::TakeOutput();
	const std::set<int> ops = OpsOf("FixedFieldsFar", "Run");
	EXPECT_EQ(ops.count(zs::OP_SFX_R), 1u);
	EXPECT_EQ(ops.count(zs::OP_SBAM_R), 1u);
	ASSERT_TRUE(zs_harness::CallStatic("FixedFieldsFar", "Run"));
	EXPECT_EQ(fixedProbeInstance.pos.Raw(), 7 * 65536 + 32768);
	EXPECT_EQ(fixedProbeInstance.pitch, 0x15555555u);
}
