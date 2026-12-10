// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] An object's script fields of each kind round-trip through a save's archive, transient fields stay out, and a save of other scripts' fields is refused.

#include <gtest/gtest.h>
#include <string>
#include <vector>
#include "features/zscript/headless/harness.h"
#include "features/zscript/interface/savefields.h"
#include "features/zscript/zscript.h"
#include "features/zscript/vm/vm.h"
#include "dobject.h"
#include "doomerrors.h"
#include "headless.h"

namespace
{
	const char *const Script =
		"version \"4.15.1\"\n"
		"struct SaveInner\n{\n\tint a;\n\tString s;\n}\n"
		"class SaveOther : Object\n{\n}\n"
		"class SaveProbe : Thinker\n{\n"
		"\tint i; bool b; double d; float f; String str; Name nm; Vector3 v; int fixed[3]; uint8 small;\n"
		"\tArray<int> ints; Array<String> strs; Array<Object> objs; Array<double> dbls;\n"
		"\tMap<int, int> mii; Map<String, String> mss; Map<Name, Object> mno;\n"
		"\tSaveInner inner; Object other; Class<Object> cls; State st;\n"
		"\ttransient int skipped;\n"
		"\tvoid Fill()\n\t{\n"
		"\t\ti = 7; b = true; d = 2.5; f = 0.25; str = \"text\"; nm = 'SaveFieldsTag'; v = (1, 2, 3); fixed[1] = 9; small = 200;\n"
		"\t\tints.Push(4); ints.Push(5); strs.Push(\"x\"); strs.Push(\"y\"); dbls.Push(1.5);\n"
		"\t\tother = new(\"SaveOther\"); objs.Push(other);\n"
		"\t\tmii.Insert(1, 10); mss.Insert(\"k\", \"v\"); mno.Insert('n', other);\n"
		"\t\tinner.a = 3; inner.s = \"in\"; cls = \"SaveChild\"; skipped = 5;\n\t}\n"
		"\tvoid Show()\n\t{\n"
		"\t\tConsole.Printf(\"%d %d %.2f %.2f %s %s %.0f %.0f %.0f %d %d\", i, b, d, f, str, nm, v.x, v.y, v.z, fixed[1], small);\n"
		"\t\tConsole.Printf(\"%d %d %d %s %s %.1f %d\", ints.Size(), ints[0], ints[1], strs[0], strs[1], dbls[0], objs.Size() == 1 && objs[0] == other);\n"
		"\t\tConsole.Printf(\"%d %s %d %d %s %d %d %d\", mii.Get(1), mss.Get(\"k\"), mno.Get('n') == other, inner.a, inner.s, cls != null, st == null, skipped);\n\t}\n}\n"
		"class SaveChild : SaveProbe\n{\n\tint extra;\n}\n"
		"class SaveTransient : Thinker\n{\n\ttransient int t;\n}\n";

	// [rc4l] A save in memory, each kind of value in its own list, read back in the order it was written.
	struct MemoryArchive : zs::FieldArchive
	{
		bool Writing = true;
		std::vector<int> Ints;
		std::vector<double> Floats;
		std::vector<std::string> Strings;
		std::vector<void *> Pointers;
		size_t ReadInt = 0, ReadFloat = 0, ReadString = 0, ReadPointer = 0;

		void Rewind(bool writing)
		{
			Writing = writing;
			ReadInt = ReadFloat = ReadString = ReadPointer = 0;
		}
		template<class T> void Pointer(T *&value)
		{
			if (Writing) Pointers.push_back((void *)value);
			else value = (T *)Pointers[ReadPointer++];
		}
		bool Storing() const override { return Writing; }
		void Int(int &value) override
		{
			if (Writing) Ints.push_back(value);
			else value = Ints[ReadInt++];
		}
		void Float(double &value) override
		{
			if (Writing) Floats.push_back(value);
			else value = Floats[ReadFloat++];
		}
		void String(FString &value) override
		{
			if (Writing) Strings.push_back(value.GetChars());
			else value = Strings[ReadString++].c_str();
		}
		void Name(FName &value) override
		{
			FString text = value.GetChars();
			String(text);
			value = FName(text.GetChars());
		}
		void Sound(int &id) override { Int(id); }
		void Texture(int &id) override { Int(id); }
		void Object(DObject *&value) override { Pointer(value); }
		void State(FState *&value) override { Pointer(value); }
		void Class(PClass *&value) override { Pointer(value); }
		void Count(unsigned &count) override
		{
			int value = int(count);
			Int(value);
			count = unsigned(value);
		}
	};

	::testing::AssertionResult Started()
	{
		static int started = -1;
		static std::string output;
		if (started < 0)
		{
			started = zs_harness::Start() && zs_harness::Compile({ { "zscript.zs", Script } }, { "zscript.zs" }) == 0;
			output = zs_headless::TakeOutput();
		}
		if (started == 1) return ::testing::AssertionSuccess();
		return ::testing::AssertionFailure() << output;
	}

	// [rc4l] Calls one of SaveProbe's methods on the object.
	void Call(DObject *obj, const char *method)
	{
		zs::VMValue param(obj);
		zs::VMCall(PClass::FindFunction("SaveProbe", method), &param, 1, nullptr, 0);
	}

	std::string Shown(DObject *obj)
	{
		zs_headless::TakeOutput();
		Call(obj, "Show");
		return zs_headless::TakeOutput();
	}
}

TEST(SaveFields, EachKindRoundTripsAndTransientFieldsStayOut)
{
	ASSERT_TRUE(Started());
	DObject *saved = PClass::FindClass("SaveChild")->CreateNew();
	Call(saved, "Fill");
	*(int *)saved->ScriptVar("extra", nullptr) = 11;
	MemoryArchive arc;
	zs::SerializeScriptFields(saved, arc);
	arc.Rewind(false);
	DObject *loaded = PClass::FindClass("SaveChild")->CreateNew();
	zs::SerializeScriptFields(loaded, arc);
	EXPECT_EQ(arc.ReadInt, arc.Ints.size());
	EXPECT_EQ(arc.ReadString, arc.Strings.size());
	EXPECT_EQ(*(int *)loaded->ScriptVar("extra", nullptr), 11);
	const std::string before = Shown(saved);
	EXPECT_EQ(before, "7 1 2.50 0.25 text SaveFieldsTag 1 2 3 9 200\n2 4 5 x y 1.5 1\n10 v 1 3 in 1 1 5\n");
	std::string after = before;
	after.replace(after.rfind('5'), 1, "0");
	EXPECT_EQ(Shown(loaded), after);
	saved->Destroy();
	loaded->Destroy();
	GC::FullGC();
}

TEST(SaveFields, ReadingAnArchiveTwiceReplacesWhatTheObjectHeld)
{
	ASSERT_TRUE(Started());
	DObject *saved = PClass::FindClass("SaveProbe")->CreateNew();
	Call(saved, "Fill");
	MemoryArchive arc;
	zs::SerializeScriptFields(saved, arc);
	arc.Rewind(false);
	zs::SerializeScriptFields(saved, arc);
	EXPECT_EQ(Shown(saved).substr(0, 47), "7 1 2.50 0.25 text SaveFieldsTag 1 2 3 9 200\n2 ");
	saved->Destroy();
	GC::FullGC();
}

TEST(SaveFields, ASaveOfOtherFieldsIsRefused)
{
	ASSERT_TRUE(Started());
	DObject *child = PClass::FindClass("SaveChild")->CreateNew();
	MemoryArchive arc;
	zs::SerializeScriptFields(child, arc);
	arc.Rewind(false);
	DObject *probe = PClass::FindClass("SaveProbe")->CreateNew();
	try
	{
		zs::SerializeScriptFields(probe, arc);
		ADD_FAILURE() << "the save was read";
	}
	catch (CRecoverableError &err)
	{
		EXPECT_STREQ(err.GetMessage(), "A save's script fields for SaveProbe are not the loaded scripts'");
	}
	child->Destroy();
	probe->Destroy();
	GC::FullGC();
}

TEST(SaveFields, OnlyClassesWithSavedFieldsHaveAny)
{
	ASSERT_TRUE(Started());
	EXPECT_TRUE(zs::HasSavedScriptFields(PClass::FindClass("SaveChild")));
	EXPECT_FALSE(zs::HasSavedScriptFields(PClass::FindClass("SaveTransient")));
	EXPECT_FALSE(zs::HasSavedScriptFields(PClass::FindClass("Thinker")));
	EXPECT_FALSE(zs::HasSavedScriptFields(nullptr));
}

TEST(SaveFields, TheBridgeListsEachSavedFieldByName)
{
	ASSERT_TRUE(Started());
	DObject *obj = PClass::FindClass("SaveChild")->CreateNew();
	Call(obj, "Fill");
	*(int *)obj->ScriptVar("extra", nullptr) = 11;
	// [rc4l] A name keeps the case the name table first saw it in, which other tests set, so the listing is compared folded.
	std::string json = zs::ScriptFieldsJson(obj);
	for (char &ch : json) ch = char(tolower((unsigned char)ch));
	EXPECT_EQ(json.rfind("{\"i\":[7],\"b\":[1],\"d\":[2.5],\"f\":[0.25],\"str\":[\"text\"],\"nm\":[\"savefieldstag\"],\"v\":[1,2,3],\"fixed\":[0,9,0],\"small\":[200],\"ints\":[2,4,5]", 0), 0u) << json;
	EXPECT_NE(json.find("\"inner\":[3,\"in\"],\"other\":[\"saveother\"],\"cls\":[\"savechild\"],\"st\":[null]"), std::string::npos) << json;
	EXPECT_EQ(json.substr(json.size() - 14), ",\"extra\":[11]}");
	EXPECT_EQ(json.find("skipped"), std::string::npos);
	EXPECT_EQ(zs::ScriptFieldsJson(PClass::FindClass("SaveTransient")->CreateNew()), "");
	EXPECT_EQ(zs::ScriptFieldsJson(nullptr), "");
}
