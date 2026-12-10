// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The binding registry the functionality tracker reads: each native FUA's library declares, with the status the compiler's rules give it.

#include <gtest/gtest.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include "features/zscript/computation/nativestatus_compute.h"
#include "features/zscript/core/types.h"
#include "features/zscript/headless/harness.h"
#include "features/zscript/interface/decoratecalls.h"
#include "features/zscript/interface/standins.h"
#include "headless.h"

// [rc4l] Inside zs, so its PSymbolTable is found before the engine's of the same name.
namespace zs {

namespace
{
	std::string Lower(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::tolower(c)); });
		return text;
	}

	// [rc4l] A row id in lower case, since a name keeps the case the engine first met it in and the tracker matches ids case aside.
	std::string RowId(const char *kind, const std::string &owner, const std::string &name)
	{
		return Lower(std::string(kind) + ":" + owner + "." + name);
	}

	// [rc4l] A native as the tracker reads it: both statuses the rules give it, whether this binary exports it, and whether the engine runs it through a DECORATE action.
	struct Native
	{
		std::string Exported, Unexported;
		bool Here = false;
		bool ViaDecorate = false;
		VMFunction *Impl = nullptr;
	};

	using DecorateTable = std::map<std::string, std::map<std::string, std::string>>;

	// [rc4l] FUA's DECORATE actions by class and name, both in lower case, each with its argument codes, from the lumps the engine loads.
	const DecorateTable &DecorateActions()
	{
		static DecorateTable table;
		if (!table.empty()) return table;
		for (const auto &entry : std::filesystem::recursive_directory_iterator(ZS_LIBRARY_DIR "/actors"))
		{
			if (entry.path().extension() != ".txt") continue;
			std::ifstream in(entry.path(), std::ios::binary);
			const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			for (const DecorateActionDecl &decl : ComputeDecorateActions(text)) table[Lower(decl.Class)][Lower(decl.Name)] = decl.Codes;
		}
		return table;
	}

	// [rc4l] Whether the engine runs a native through the DECORATE action of its name nearest its class, as it finds the action in the class's symbols.
	bool ViaDecorate(PContainerType *owner, const std::string &name, const PFunction::Variant &variant)
	{
		for (PClassType *cls = PType::toClass(owner); cls != nullptr; cls = cls->ParentType)
		{
			const auto actions = DecorateActions().find(Lower(cls->TypeName.GetChars()));
			if (actions == DecorateActions().end()) continue;
			const auto action = actions->second.find(Lower(name));
			if (action != actions->second.end()) return DecoratePlan(variant.Proto, variant.Flags, action->second, name).Ok;
		}
		return false;
	}

	// [rc4l] A native's entry: the rules' status for it bound and unbound, by its owner, name and scope.
	Native &Add(std::map<std::string, Native> &out, const char *kind, const std::string &owner, const std::string &name, uint32_t flags, bool here)
	{
		Native &n = out[RowId(kind, owner, name)];
		const bool ui = (flags & VARF_UI) != 0;
		n.Exported = ComputeNativeStatusName(ComputeNativeStatus(owner.c_str(), name.c_str(), true, ui));
		n.Unexported = ComputeNativeStatusName(ComputeNativeStatus(owner.c_str(), name.c_str(), false, ui));
		n.Here = here;
		return n;
	}

	void AddTable(std::map<std::string, Native> &out, PContainerType *owner, PSymbolTable &table)
	{
		const std::string ownerName = owner != nullptr ? owner->TypeName.GetChars() : "_";
		for (auto it = table.GetIterator(); ; )
		{
			PSymbolTable::MapType::Pair *pair;
			if (!it.NextPair(pair)) break;
			const std::string name = pair->Key.GetChars();
			if (auto func = dyn_cast<PFunction>(pair->Value))
			{
				if (!(func->Variants[0].Flags & VARF_Native)) continue;
				const bool here = owner != nullptr && FindFunction(owner, name.c_str()) != nullptr;
				Native &n = Add(out, "fn", ownerName, name, func->Variants[0].Flags, here);
				n.Impl = func->Variants[0].Implementation;
				n.ViaDecorate = !here && ViaDecorate(owner, name, func->Variants[0]);
			}
			else if (auto field = dyn_cast<PField>(pair->Value))
			{
				if (field->Flags & VARF_Native) Add(out, "field", ownerName, name, field->Flags, FindField(owner, name.c_str()) != nullptr);
			}
		}
	}

	// [rc4l] Every native of every type the library made, and the global ones, keyed by row id.
	std::map<std::string, Native> Registry()
	{
		std::map<std::string, Native> out;
		for (PType *bucket : TypeTable.TypeHash)
		{
			for (PType *type = bucket; type != nullptr; type = type->HashNext)
			{
				if (type->isContainer()) AddTable(out, static_cast<PContainerType *>(type), type->Symbols);
			}
		}
		AddTable(out, nullptr, Namespaces.GlobalNamespace->Symbols);
		return out;
	}
}

TEST(Registry, TheRulesGiveEachNativeTheStatusTheCompilerGaveIt)
{
	ASSERT_TRUE(zs_harness::Start()) << zs_headless::TakeOutput();
	const auto registry = Registry();
	for (const auto &entry : registry)
	{
		if (entry.second.Impl == nullptr) continue;
		WarnKind kind;
		const char *got = !IsStub(entry.second.Impl, &kind) ? "bound" : kind == WarnKind::Refused ? "refused" : kind == WarnKind::StubCosmetic ? "stub-cosmetic" : "stub-gameplay";
		EXPECT_EQ(got, entry.second.Here ? entry.second.Exported : entry.second.Unexported) << entry.first;
	}
	EXPECT_EQ(registry.at("fn:cvar.saveconfig").Exported, "refused");
	EXPECT_EQ(registry.at("fn:screen.getwidth").Unexported, "stub-cosmetic");
	EXPECT_TRUE(registry.at("fn:stringstruct.mid").Here);
	EXPECT_FALSE(registry.at("field:_.gameaction").Here);
	EXPECT_EQ(registry.at("field:_.gameaction").Unexported, "stub-gameplay");
}

TEST(Registry, ANativeRunsThroughTheDecorateActionWhoseArgumentsItFills)
{
	ASSERT_TRUE(zs_harness::Start()) << zs_headless::TakeOutput();
	const auto registry = Registry();
	EXPECT_TRUE(registry.at("fn:actor.a_chase").ViaDecorate);
	EXPECT_TRUE(registry.at("fn:actor.a_jump").ViaDecorate);
	EXPECT_FALSE(registry.at("fn:actor.a_spawnprojectile").ViaDecorate);
	EXPECT_TRUE(registry.at("fn:inventory.a_fireprojectile").ViaDecorate);
}

// [rc4l] The tracker's run: with ZS_REGISTRY_OUT set, writes one line per native, its row id in lower case, both statuses and whether this binary exports it.
TEST(Registry, WritesTheLibrarysNatives)
{
	const char *out = getenv("ZS_REGISTRY_OUT");
	if (out == nullptr) GTEST_SKIP() << "ZS_REGISTRY_OUT names where to write the registry";
	ASSERT_TRUE(zs_harness::Start()) << zs_headless::TakeOutput();
	std::ofstream file(out, std::ios::binary);
	for (const auto &entry : Registry())
	{
		file << entry.first << '\t' << entry.second.Exported << '\t' << entry.second.Unexported << '\t' << (entry.second.Here || entry.second.ViaDecorate ? 1 : 0) << '\n';
	}
}

} // namespace zs
