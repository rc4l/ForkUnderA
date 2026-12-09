// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script-to-script calls run inside the interpreter loop: every kind of return, recursion, its depth limit, and aborts unwinding the frames.

#include <gtest/gtest.h>
#include <string>
#include "dobject.h"
#include "doomerrors.h"
#include "features/zscript/headless/harness.h"
#include "features/zscript/vm/vm.h"
#include "features/zscript/vm/vmintern.h"
#include "headless.h"

namespace zs
{
	// [rc4l] A native that fails as engine code does, with an exception the interpreter knows nothing of.
	DEFINE_ACTION_FUNCTION(FThrowProbe, Throw)
	{
		throw CRecoverableError("the probe threw");
	}
}

namespace
{
	// [rc4l] The calls under test, in a class named for the engine that runs them so each compiles afresh.
	std::string CallsScript(const std::string &cls)
	{
		return "version \"4.15.1\"\n"
			"class " + cls + "Box { int value; }\n"
			"class " + cls + "\n"
			"{\n"
			"	static int Add(int a, int b) { return a + b; }\n"
			"	static int Seven() { return 7; }\n"
			"	static int Big() { return 100000; }\n"
			"	static double Half(double x) { return x * 0.5; }\n"
			"	static double KonstF() { return 2.25; }\n"
			"	static String Greet(String who) { return \"hi \" .. who; }\n"
			"	static String KonstS() { return \"konst\"; }\n"
			"	static " + cls + "Box Box(int v) { let b = new(\"" + cls + "Box\"); b.value = v; return b; }\n"
			"	static " + cls + "Box NoBox() { return null; }\n"
			"	static vector2 V2(double x) { return (x, x + 1); }\n"
			"	static vector3 V3(double x) { return (x, x + 1, x + 2); }\n"
			"	static int, String, double Three(int n) { return n, \"three\", n * 1.5; }\n"
			"	static void Halves(int n, out int doubled, out String said) { doubled = n * 2; said = \"out\"; }\n"
			"	static void Nothing() {}\n"
			"	static int Fib(int n) { return n < 2 ? n : Fib(n - 1) + Fib(n - 2); }\n"
			"	static int Depth(int n) { return n == 0 ? 0 : 1 + Depth(n - 1); }\n"
			"	static int Forever(int n) { return Forever(n + 1) + 1; }\n"
			"	static int Fail(" + cls + "Box b) { return b.value; }\n"
			"	static int Middle(" + cls + "Box b) { return Fail(b) + 1; }\n"
			"	static int Outer() { return Middle(null) + 1; }\n"
			"	static int Listed(int n) { Array<int> a; for (int i = 0; i < n; i++) a.Push(i); return a.Size(); }\n"
			"	static int Wide(int n) { int cells[1500]; cells[n] = n; return n == 0 ? cells[0] : cells[n] + Wide(n - 1); }\n"
			"	static void Run()\n"
			"	{\n"
			"		Console.Printf(\"add %d seven %d big %d\", Add(2, 3), Seven(), Big());\n"
			"		Console.Printf(\"half %.2f konst %.2f\", Half(5), KonstF());\n"
			"		Console.Printf(\"greet %s konst %s\", Greet(\"you\"), KonstS());\n"
			"		Console.Printf(\"box %d nobox %d\", Box(9).value, NoBox() == null);\n"
			"		vector2 v2 = V2(1);\n"
			"		vector3 v3 = V3(4);\n"
			"		Console.Printf(\"v2 %.0f %.0f v3 %.0f %.0f %.0f\", v2.x, v2.y, v3.x, v3.y, v3.z);\n"
			"		int n; String s; double d;\n"
			"		[n, s, d] = Three(4);\n"
			"		Console.Printf(\"three %d %s %.1f\", n, s, d);\n"
			"		int first = Three(6);\n"
			"		Console.Printf(\"first %d\", first);\n"
			"		int doubled; String said;\n"
			"		Halves(21, doubled, said);\n"
			"		Console.Printf(\"out %d %s\", doubled, said);\n"
			"		Nothing();\n"
			"		Console.Printf(\"fib %d depth %d\", Fib(20), Depth(20000));\n"
			"		Console.Printf(\"listed %d %d\", Listed(3), Listed(10));\n"
			"		Console.Printf(\"wide %d %d\", Wide(5), Wide(2));\n"
			"	}\n"
			"	static void RunForever() { Console.Printf(\"never %d\", Forever(0)); }\n"
			"	static void RunOuter() { Console.Printf(\"never %d\", Outer()); }\n"
			"}\n";
	}

	const char *const Expected =
		"add 5 seven 7 big 100000\n"
		"half 2.50 konst 2.25\n"
		"greet hi you konst konst\n"
		"box 9 nobox 1\n"
		"v2 1 2 v3 4 5 6\n"
		"three 4 three 6.0\n"
		"first 6\n"
		"out 42 out\n"
		"fib 6765 depth 20000\n"
		"listed 3 10\n"
		"wide 15 3\n";

	// [rc4l] Compiles the calls as cls, runs every case on the given engine, and checks the output and the aborts.
	void RunCalls(const std::string &cls, zs::EVMEngine engine)
	{
		ASSERT_TRUE(zs_harness::Start());
		zs::VMSelectEngine(engine);
		zs_headless::TakeOutput();
		ASSERT_EQ(zs_harness::Compile({ { "zscript.zs", CallsScript(cls) } }, { "zscript.zs" }), 0) << zs_headless::TakeOutput();
		zs_headless::TakeOutput();

		EXPECT_TRUE(zs_harness::CallStatic(cls.c_str(), "Run"));
		EXPECT_EQ(zs_headless::TakeOutput(), Expected);

		EXPECT_FALSE(zs_harness::CallStatic(cls.c_str(), "RunForever"));
		const std::string forever = zs_headless::TakeOutput();
		EXPECT_NE(forever.find("script calls nested more than 30000 deep"), std::string::npos) << forever.substr(0, 400);
		EXPECT_NE(forever.find("... 29961 more script calls ..."), std::string::npos) << forever.substr(0, 400);
		EXPECT_NE(forever.find(cls + ".RunForever"), std::string::npos);
		EXPECT_LT(forever.size(), 8000u);

		EXPECT_FALSE(zs_harness::CallStatic(cls.c_str(), "RunOuter"));
		const std::string outer = zs_headless::TakeOutput();
		const size_t fail = outer.find(cls + ".Fail at");
		const size_t middle = outer.find(cls + ".Middle at");
		const size_t outerAt = outer.find(cls + ".Outer at");
		const size_t run = outer.find(cls + ".RunOuter at");
		ASSERT_NE(fail, std::string::npos) << outer;
		EXPECT_LT(fail, middle) << outer;
		EXPECT_LT(middle, outerAt) << outer;
		EXPECT_LT(outerAt, run) << outer;
		EXPECT_EQ(outer.find("Called from", run), std::string::npos) << outer;

		// [rc4l] The aborts left no frames behind, so the calls still run as before.
		EXPECT_TRUE(zs_harness::CallStatic(cls.c_str(), "Run"));
		EXPECT_EQ(zs_headless::TakeOutput(), Expected);
		zs::VMSelectEngine(zs::VMEngine_Default);
	}
}

TEST(Calls, RunInsideTheLoop)
{
	RunCalls("CallsUnchecked", zs::VMEngine_Unchecked);
}

TEST(Calls, RunInsideTheLoopWithEveryAssertOn)
{
	RunCalls("CallsChecked", zs::VMEngine_Checked);
}

TEST(Calls, ANativesOwnExceptionLeavesNoScriptFramesBehind)
{
	ASSERT_TRUE(zs_harness::Start());
	ASSERT_EQ(zs_harness::CompileInLibrary({ { "throwprobe.zs", "version \"4.15.1\"\nstruct ThrowProbe native\n{\n\tnative static void Throw();\n}\n" } },
		{ "throwprobe.zs" }), 0) << zs_headless::TakeOutput();
	ASSERT_EQ(zs_harness::Compile({ { "zscript.zs", "version \"4.15.1\"\nclass ThrowTest\n{\n"
		"\tstatic void Inner() { ThrowProbe.Throw(); }\n\tstatic void Outer() { Inner(); }\n\tstatic void Run() { Outer(); }\n}\n" } },
		{ "zscript.zs" }), 0) << zs_headless::TakeOutput();
	zs_headless::TakeOutput();
	zs::VMFunction *run = PClass::FindFunction(FName("ThrowTest"), FName("Run"));
	ASSERT_NE(run, nullptr);
	// [rc4l] The entry frame is the caller's to pop, so every frame the loop pushed above it must be gone when the exception leaves.
	for (int i = 0; i < 2; i++)
	{
		EXPECT_THROW(zs::VMCall(run, nullptr, 0, nullptr, 0), CRecoverableError);
		EXPECT_FALSE(zs::GlobalVMStack.HasFrames());
	}
}
