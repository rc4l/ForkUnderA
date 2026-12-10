// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The play fields mods' ui code reads become each class's replicated schema, FUANET's rules change it, and a schema's values cross the wire and land in another object.

#include <gtest/gtest.h>
#include <string>
#include <vector>
#include "features/zscript/headless/harness.h"
#include "features/zscript/interface/loadreport.h"
#include "features/zscript/interface/netfields.h"
#include "features/zscript/computation/loadreport_compute.h"
#include "features/net-snapshot/computation/scriptwire_compute.h"
#include "features/zscript/zscript.h"
#include "features/zscript/vm/vm.h"
#include "dobject.h"
#include "features/zscript/core/types.h"
#include "headless.h"

namespace
{
	typedef std::vector<std::string> Lines;

	const char *const Script =
		"version \"4.15.1\"\n"
		"class NetProbe : Thinker\n{\n"
		"\tint seen; int unread; String label; double d; Object buddy; int playOnly; State st; Class<Object> cls; Name nm; Array<int> list;\n"
		"\tui int uiOnly;\n"
		"\tvoid Fill() { seen = 3; unread = 4; label = \"hi\"; d = 1.5; nm = 'NetTag'; list.Push(7); list.Push(-2); cls = \"NetProbe\"; }\n"
		"\tvoid Touch() { playOnly = seen; }\n"
		"\tui void Look() { Console.Printf(\"%d\", uiOnly); }\n}\n"
		"class NetChild : NetProbe\n{\n\tint extra;\n}\n"
		"class NetPlayerProbe : PlayerPawn\n{\n\tint secret; int shared; int ruled; int hud; int other;\n}\n"
		"class NetProbeView ui\n{\n"
		"\tint own;\n"
		"\tstatic void Show(NetProbe p)\n\t{\n"
		"\t\tConsole.Printf(\"%d %s %.1f %s %d %d %d %d %d\", p.seen, p.label, p.d, p.nm, p.list.Size(), p.cls != null, p.buddy != null, p.st != null, p.list.Size() > 1 ? p.list[1] : 0);\n\t}\n"
		"\tstatic void Child(NetChild c) { Console.Printf(\"%d\", c.extra); }\n"
		"\tstatic void Mine() { Console.Printf(\"%d %d\", NetPlayerProbe(players[consoleplayer].mo).secret, players[consoleplayer].mo.health); }\n"
		"\tstatic void Both(NetPlayerProbe q) { let p = NetPlayerProbe(players[consoleplayer].mo); if (p) Console.Printf(\"%d %d\", p.shared, q.shared); }\n"
		"\tstatic void Ruled(NetPlayerProbe q) { Console.Printf(\"%d\", q.ruled); }\n"
		"\tstatic void Self(NetProbeView v) { Console.Printf(\"%d\", v.own); }\n"
		"\tstatic void Other() { Console.Printf(\"%d\", NetPlayerProbe(players[0].mo).other); }\n}\n"
		"class NetBar ui\n{\n\tPlayerInfo CPlayer;\n\tvoid Draw() { Console.Printf(\"%d\", NetPlayerProbe(CPlayer.mo).hud); }\n}\n";

	const char *const Rules =
		"// [rc4l] what a mod's FUANET lump says\n"
		"NetProbe.unread all\n"
		"NetProbe.seen none\n"
		"NetPlayerProbe.ruled owner\n"
		"NetProbe.nosuch all\n"
		"NetPlayerProbe.health all\n"
		"NetProbe.label sideways\n";

	// [rc4l] The load's replicated-field warnings, the others being other tests' business.
	Lines Warnings()
	{
		Lines lines;
		for (const auto &w : zs::LoadWarnings())
		{
			if (w.Kind == zs::WarnKind::NetField) lines.push_back(zs::ComputeWarningLine(zs::ModName(w.Container).GetChars(), w.Kind, w.Subject.GetChars(), w.Where.GetChars()));
		}
		return lines;
	}

	::testing::AssertionResult Loaded(const zs_harness::Files &files)
	{
		const bool loaded = zs_harness::Reload({ { "netmod.pk3", files } });
		const std::string output = zs_headless::TakeOutput();
		if (loaded) return ::testing::AssertionSuccess();
		return ::testing::AssertionFailure() << output;
	}

	std::string Folded(std::string text)
	{
		for (char &c : text) c = char(tolower((unsigned char)c));
		return text;
	}

	// [rc4l] A schema's fields folded, since a name keeps the case the name table first saw it in, which other tests set.
	std::vector<std::string> SchemaNames(const char *cls)
	{
		std::vector<std::string> names;
		const zs::NetSchema *schema = PClass::FindClass(cls)->ScriptNetSchema;
		for (size_t f = 0; schema != nullptr && f < schema->Fields.size(); f++)
		{
			names.push_back(Folded(schema->Fields[f]->SymbolName.GetChars()) + (schema->Audiences[f] == 1 ? " owner" : ""));
		}
		return names;
	}

	std::string Shown(DObject *obj)
	{
		zs_headless::TakeOutput();
		zs::VMValue param(obj);
		zs::VMCall(PClass::FindFunction("NetProbeView", "Show"), &param, 1, nullptr, 0);
		return zs_headless::TakeOutput();
	}

	// [rc4l] Stand-ins for the engine's net ids and states: one buddy object under id 5, and three states owned by NetProbe, which the headless build only names.
	DObject *Buddy = nullptr;
	alignas(16) char StateBytes[3][16];
	FState *States(unsigned index) { return (FState *)StateBytes[index]; }
	unsigned NetIdOf(DObject *obj) { return obj == Buddy ? 5 : 0; }
	DObject *ObjectOf(unsigned id) { return id == 5 ? Buddy : nullptr; }
	bool StateName(FState *state, std::string &owner, unsigned &index)
	{
		for (unsigned i = 0; i < 3; i++)
		{
			if (state != States(i)) continue;
			owner = "NetProbe";
			index = i;
			return true;
		}
		return false;
	}
	FState *StateAt(const char *owner, unsigned index) { return std::string(owner) == "NetProbe" && index < 3 ? States(index) : nullptr; }

	void InstallHooks()
	{
		zs::NetWireHooks hooks;
		hooks.NetIdOf = NetIdOf;
		hooks.StateName = StateName;
		hooks.StateAt = StateAt;
		zs::SetNetWireHooks(hooks);
	}

	// [rc4l] An object's whole schema as one payload, and where its values start.
	std::string Payload(DObject *obj, uint64_t &mask, size_t &at)
	{
		std::vector<std::string> values;
		const std::vector<std::string> *defaults = nullptr;
		const std::vector<uint8_t> *audiences = nullptr;
		EXPECT_TRUE(zs::NetFieldValues(obj, values, defaults, audiences));
		const uint64_t all = values.size() >= 64 ? ~0ull : (1ull << values.size()) - 1;
		std::string payload = zx::netsnapshot::ComputeScriptPayload(false, 0, all, values, 4096, mask);
		uint32_t id = 0;
		EXPECT_TRUE(zx::netsnapshot::ComputeScriptPayloadHead((const uint8_t *)payload.data(), payload.size(), false, id, mask, at));
		return payload;
	}
}

TEST(NetFields, UiReadsMakeTheSchemaAndFuanetChangesIt)
{
	ASSERT_TRUE(Loaded({ { "zscript.zs", Script }, { "fuanet.txt", Rules } }));
	EXPECT_EQ(SchemaNames("NetProbe"), Lines({ "unread", "label", "d", "buddy", "st", "cls", "nm", "list" }));
	EXPECT_EQ(SchemaNames("NetChild"), Lines({ "unread", "label", "d", "buddy", "st", "cls", "nm", "list", "extra" }));
	EXPECT_EQ(SchemaNames("NetPlayerProbe"), Lines({ "secret owner", "shared", "ruled owner", "hud owner", "other" }));
	EXPECT_EQ(PClass::FindClass("NetProbeView")->ScriptNetSchema, nullptr);
	EXPECT_EQ(PClass::FindClass("Thinker")->ScriptNetSchema, nullptr);
	EXPECT_TRUE(zs::HasNetFields());
	EXPECT_NE(zs::NetSchemaHash(), 0u);
	const Lines lines = zs::NetSchemaLines();
	ASSERT_EQ(lines.size(), 14u);
	EXPECT_EQ(Folded(lines.front()).rfind("netchild.extra ", 0), 0u) << lines.front();
	size_t owners = 0;
	for (const std::string &line : lines) owners += line.size() > 6 && line.substr(line.size() - 6) == " owner";
	EXPECT_EQ(owners, 3u);
	EXPECT_EQ(Warnings(), Lines({
		"zscript warning: netmod.pk3: netfield NetProbe.nosuch is no mod's play field (fuanet.txt)",
		"zscript warning: netmod.pk3: netfield NetPlayerProbe.health is no mod's play field (fuanet.txt)",
		"zscript warning: netmod.pk3: netfield line 7: NetProbe.label sideways (fuanet.txt)" }));
}

TEST(NetFields, AModWithoutUiReadsHasNoSchemaAndNoHash)
{
	ASSERT_TRUE(Loaded({ { "zscript.zs", "version \"4.15.1\"\nclass NetQuiet : Thinker { int x; void F() { x = 1; } }\n" } }));
	EXPECT_FALSE(zs::HasNetFields());
	EXPECT_EQ(zs::NetSchemaHash(), 0u);
	EXPECT_TRUE(zs::NetSchemaLines().empty());
	DObject *obj = PClass::FindClass("NetQuiet")->CreateNew();
	std::vector<std::string> values;
	const std::vector<std::string> *defaults = nullptr;
	const std::vector<uint8_t> *audiences = nullptr;
	EXPECT_FALSE(zs::NetFieldValues(obj, values, defaults, audiences));
	EXPECT_FALSE(zs::NetFieldValues(nullptr, values, defaults, audiences));
	EXPECT_FALSE(zs::ApplyNetFields(obj, 1, (const uint8_t *)"\0", 1, 0, nullptr));
	EXPECT_FALSE(zs::ApplyNetFields(nullptr, 1, (const uint8_t *)"\0", 1, 0, nullptr));
	obj->Destroy();
	GC::FullGC();
}

TEST(NetFields, AHandlerThatTakesGuiEventsSendsItsUiFlagsAndOneThatTakesInputDoesNot)
{
	ASSERT_TRUE(Loaded({ { "zscript.zs", "version \"4.15.1\"\nclass UiTaker : EventHandler { override bool UiProcess(UiEvent e) { return false; } }\n" } }));
	EXPECT_EQ(SchemaNames("UiTaker"), Lines({ "isuiprocessor", "requiremouse" }));
	EXPECT_EQ(SchemaNames("StaticEventHandler"), Lines({ "isuiprocessor", "requiremouse" }));
	ASSERT_TRUE(Loaded({ { "zscript.zs", "version \"4.15.1\"\nclass KeyTaker : EventHandler { override bool InputProcess(InputEvent e) { return false; } }\n" } }));
	EXPECT_FALSE(zs::HasNetFields());
}

TEST(NetFields, TheSameReadsGiveTheSameHashAndAnotherAudienceAnother)
{
	ASSERT_TRUE(Loaded({ { "zscript.zs", Script } }));
	const uint32_t plain = zs::NetSchemaHash();
	ASSERT_TRUE(Loaded({ { "zscript.zs", Script } }));
	EXPECT_EQ(zs::NetSchemaHash(), plain);
	ASSERT_TRUE(Loaded({ { "zscript.zs", Script }, { "fuanet.txt", "NetProbe.d owner\n" } }));
	EXPECT_NE(zs::NetSchemaHash(), plain);
	EXPECT_TRUE(Warnings().empty());
}

TEST(NetFields, ASchemaPastSixtyFourFieldsKeepsItsFirstAndWarns)
{
	std::string fields, reads;
	for (int i = 0; i < 70; i++)
	{
		fields += "int f" + std::to_string(i) + "; ";
		reads += "Console.Printf(\"%d\", w.f" + std::to_string(i) + "); ";
	}
	ASSERT_TRUE(Loaded({ { "zscript.zs", "version \"4.15.1\"\nclass NetWide : Thinker { " + fields + "}\nclass NetWideView ui { static void Show(NetWide w) { " + reads + "} }\n" } }));
	const zs::NetSchema *schema = PClass::FindClass("NetWide")->ScriptNetSchema;
	ASSERT_NE(schema, nullptr);
	EXPECT_EQ(schema->Fields.size(), 64u);
	EXPECT_EQ(Folded(schema->Fields.back()->SymbolName.GetChars()), "f63");
	EXPECT_EQ(Warnings(), Lines({ "zscript warning: netmod.pk3: netfield NetWide replicates its first 64 fields" }));
	DObject *wide = PClass::FindClass("NetWide")->CreateNew();
	DObject *copy = PClass::FindClass("NetWide")->CreateNew();
	*(int *)wide->ScriptVar("f63", nullptr) = 9;
	uint64_t mask = 0;
	size_t at = 0;
	const std::string payload = Payload(wide, mask, at);
	EXPECT_EQ(mask, ~0ull);
	EXPECT_TRUE(zs::ApplyNetFields(copy, mask, (const uint8_t *)payload.data(), payload.size(), at, ObjectOf));
	EXPECT_EQ(*(int *)copy->ScriptVar("f63", nullptr), 9);
	wide->Destroy();
	copy->Destroy();
	GC::FullGC();
}

TEST(NetFields, ValuesCrossTheWireIntoAnotherObject)
{
	ASSERT_TRUE(Loaded({ { "zscript.zs", Script } }));
	InstallHooks();
	DObject *sent = PClass::FindClass("NetProbe")->CreateNew();
	DObject *got = PClass::FindClass("NetProbe")->CreateNew();
	Buddy = PClass::FindClass("NetProbe")->CreateNew();
	zs::VMValue param(sent);
	zs::VMCall(PClass::FindFunction("NetProbe", "Fill"), &param, 1, nullptr, 0);
	*(DObject **)sent->ScriptVar("buddy", nullptr) = Buddy;
	*(FState **)sent->ScriptVar("st", nullptr) = States(2);
	uint64_t mask = 0;
	size_t at = 0;
	const std::string payload = Payload(sent, mask, at);
	EXPECT_EQ(mask, 0xFFull);
	ASSERT_TRUE(zs::ApplyNetFields(got, mask, (const uint8_t *)payload.data(), payload.size(), at, ObjectOf));
	EXPECT_EQ(Shown(got), Shown(sent));
	EXPECT_EQ(Shown(got), "3 hi 1.5 NetTag 2 1 1 1 -2\n");
	EXPECT_EQ(*(DObject **)got->ScriptVar("buddy", nullptr), Buddy);
	EXPECT_EQ(*(FState **)got->ScriptVar("st", nullptr), States(2));
	Buddy->Destroy();
	sent->Destroy();
	got->Destroy();
	Buddy = nullptr;
	GC::FullGC();
}

TEST(NetFields, UnknownOnesArriveAsNull)
{
	ASSERT_TRUE(Loaded({ { "zscript.zs", Script } }));
	InstallHooks();
	DObject *sent = PClass::FindClass("NetProbe")->CreateNew();
	DObject *got = PClass::FindClass("NetProbe")->CreateNew();
	alignas(16) char strayBytes[16];
	*(FState **)sent->ScriptVar("st", nullptr) = (FState *)strayBytes;
	*(DObject **)sent->ScriptVar("buddy", nullptr) = got;
	*(DObject **)got->ScriptVar("buddy", nullptr) = sent;
	uint64_t mask = 0;
	size_t at = 0;
	const std::string payload = Payload(sent, mask, at);
	ASSERT_TRUE(zs::ApplyNetFields(got, mask, (const uint8_t *)payload.data(), payload.size(), at, nullptr));
	EXPECT_EQ(*(DObject **)got->ScriptVar("buddy", nullptr), nullptr);
	EXPECT_EQ(*(FState **)got->ScriptVar("st", nullptr), nullptr);
	zs::SetNetWireHooks(zs::NetWireHooks());
	const std::string bare = Payload(sent, mask, at);
	ASSERT_TRUE(zs::ApplyNetFields(got, mask, (const uint8_t *)bare.data(), bare.size(), at, nullptr));
	EXPECT_EQ(*(FState **)got->ScriptVar("st", nullptr), nullptr);
	sent->Destroy();
	got->Destroy();
	GC::FullGC();
}

TEST(NetFields, APayloadThatDoesNotFitTheSchemaIsRefused)
{
	ASSERT_TRUE(Loaded({ { "zscript.zs", Script } }));
	InstallHooks();
	DObject *sent = PClass::FindClass("NetProbe")->CreateNew();
	DObject *got = PClass::FindClass("NetProbe")->CreateNew();
	uint64_t mask = 0;
	size_t at = 0;
	const std::string payload = Payload(sent, mask, at);
	const uint8_t *p = (const uint8_t *)payload.data();
	EXPECT_FALSE(zs::ApplyNetFields(got, mask | (1ull << 8), p, payload.size(), at, nullptr));
	EXPECT_FALSE(zs::ApplyNetFields(got, mask, p, payload.size() - 1, at, nullptr));
	const std::string extra = payload + "x";
	EXPECT_FALSE(zs::ApplyNetFields(got, mask, (const uint8_t *)extra.data(), extra.size(), at, nullptr));
	// [rc4l] A list claiming more elements than any object sends: the list is the schema's last field, so its count is the payload's last varint.
	std::string huge = payload.substr(0, payload.size() - 1);
	zx::netsnapshot::ComputeWirePutVarint(huge, 5000);
	EXPECT_FALSE(zs::ApplyNetFields(got, 1ull << 7, (const uint8_t *)huge.data(), huge.size(), payload.size() - 1, nullptr));
	EXPECT_FALSE(zs::ApplyNetFields(got, 1ull << 1, (const uint8_t *)"\x05" "ab", 3, 0, nullptr));
	EXPECT_FALSE(zs::ApplyNetFields(got, 1ull << 2, (const uint8_t *)"\x01\x02", 2, 0, nullptr));
	EXPECT_FALSE(zs::ApplyNetFields(got, 1ull << 0, (const uint8_t *)"\x80", 1, 0, nullptr));
	sent->Destroy();
	got->Destroy();
	GC::FullGC();
}

TEST(NetFields, AMovementPawnSendsItsFieldsToItsPlayerAndPredictsThePlainOnes)
{
	const char *const mover =
		"version \"4.15.1\"\n"
		"class NetMoverBase : PlayerPawn\n{\n\tint base;\n}\n"
		"class NetMover : NetMoverBase\n{\n"
		"\tint jumps; double peak; String tag; Actor pal; int marks[3]; Vector3 dir; Name nm; bool on; Color tint; uint8 small;\n"
		"\toverride void CheckJump() { jumps++; }\n}\n"
		"class NetMoverChild : NetMover\n{\n\tbool dashing;\n}\n"
		"class NetStill : PlayerPawn\n{\n\tint idle;\n}\n"
		"class NetMoverView ui\n{\n\tstatic void Show(NetMover m) { Console.Printf(\"%d\", m.jumps); }\n}\n";
	ASSERT_TRUE(Loaded({ { "zscript.zs", mover } }));
	EXPECT_EQ(SchemaNames("NetMover"), Lines({ "base owner", "jumps", "peak owner", "tag owner", "pal owner", "marks owner", "dir owner", "nm owner", "on owner", "tint owner", "small owner" }));
	EXPECT_EQ(SchemaNames("NetMoverChild").back(), "dashing owner");
	EXPECT_EQ(PClass::FindClass("NetStill")->ScriptNetSchema, nullptr);
	EXPECT_EQ(SchemaNames("NetMoverBase"), Lines({ "base owner" }));
	const zs::NetSchema *schema = PClass::FindClass("NetMover")->ScriptNetSchema;
	ASSERT_NE(schema, nullptr);
	std::vector<size_t> sizes;
	for (const zs::FieldSpan &span : schema->Predicted) sizes.push_back(span.Size);
	EXPECT_EQ(sizes, std::vector<size_t>({ 4, 4, 8, 12, 24, 4, 1, 4, 1 }));
	EXPECT_EQ(PClass::FindClass("NetMoverChild")->ScriptNetSchema->Predicted.size(), 10u);
}
