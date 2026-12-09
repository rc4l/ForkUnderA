// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/headless/symboldump.h"
#include <cstdint>
#include <iterator>
#include <vector>
#include "features/zscript/computation/symboldump_compute.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/frontend/zcc_parser.h"

namespace
{
	using namespace zs;

	struct Word
	{
		uint32_t bits;
		const char *word;
	};

	// [rc4l] The modifiers a row's flags column names; scope, version and deprecation have columns of their own.
	const Word FlagWords[] = {
		{ ZCC_Native, "native" }, { ZCC_Static, "static" }, { ZCC_Virtual, "virtual" }, { ZCC_Override, "override" },
		{ ZCC_Final, "final" }, { ZCC_Action, "action" }, { ZCC_Private, "private" }, { ZCC_Protected, "protected" },
		{ ZCC_VarArg, "vararg" }, { ZCC_ReadOnly, "readonly" }, { ZCC_Internal, "internal" }, { ZCC_Transient, "transient" },
		{ ZCC_Meta, "meta" }, { ZCC_Abstract, "abstract" }, { ZCC_Sealed, "sealed" }, { ZCC_NoRollback, "norollback" },
		{ ZCC_Latent, "latent" }, { ZCC_FuncConst | ZCC_FuncConstUnsafe, "const" },
		{ ZCC_UnsafeClearScope | ZCC_FuncConstUnsafe | ZCC_VMInternalStruct, "unsafe" },
	};

	const Word ScopeWords[] = { { ZCC_UIFlag, "ui" }, { ZCC_Play, "play" }, { ZCC_ClearScope, "clearscope" }, { ZCC_VirtualScope, "virtualscope" } };

	// [rc4l] The flag bit FlagDef sets in BitValue for `flagdef internal`.
	constexpr int InternalFlagDef = 0x10000;

	template <size_t N>
	std::string Words(uint32_t flags, const Word (&words)[N])
	{
		std::string out;
		for (const Word &w : words)
		{
			if (flags & w.bits) out += (out.empty() ? "" : " ") + std::string(w.word);
		}
		return out;
	}

	std::string Name(ENamedName name)
	{
		return FName(name).GetChars();
	}

	// [rc4l] A ring of identifiers joined, as a dotted class name or a property's field list.
	std::string Joined(const ZCC_Identifier *id, const char *sep)
	{
		std::string out;
		if (id == nullptr) return out;
		const ZCC_TreeNode *p = id;
		do
		{
			out += (out.empty() ? "" : sep) + Name(static_cast<const ZCC_Identifier *>(p)->Id);
			p = p->SiblingNext;
		} while (p != id);
		return out;
	}

	struct Row
	{
		std::string kind, flags, scope, version, deprecated, parent, replaces, parts;
	};

	void Qualify(Row &row, uint32_t flags, const VersionInfo &version)
	{
		row.flags = Words(flags, FlagWords);
		row.scope = Words(flags, ScopeWords);
		const std::string text = ComputeVersionText(version.major, version.minor, version.revision);
		if (flags & ZCC_Deprecated) row.deprecated = text;
		else if (flags & ZCC_Version) row.version = text;
	}

	// [rc4l] A head's hash covers what its row says of it, since its body's members have rows of their own.
	std::string HeadHash(const Row &row, const std::string &name)
	{
		return ComputeSymbolHash(row.kind + "|" + name + "|" + row.flags + "|" + row.scope + "|" + row.version + "|" + row.deprecated + "|" + row.parent + "|" + row.replaces);
	}

	// [rc4l] A member's hash covers its printed tree, body included, and the version and deprecation the tree does not print.
	std::string NodeHash(const Row &row, const ZCC_TreeNode *node, const std::string &suffix = "")
	{
		return ComputeSymbolHash(ZCC_PrintNode(node).GetChars() + ("|" + row.version + "|" + row.deprecated) + suffix);
	}

	class Dumper
	{
	public:
		std::string out;

		void Members(const ZCC_TreeNode *first, const std::string &owner)
		{
			if (first == nullptr) return;
			const ZCC_TreeNode *p = first;
			do p = Member(p, owner);
			while (p != first);
		}

	private:
		void Emit(const Row &row, const std::string &owner, const std::string &name, const ZCC_TreeNode *at, const std::string &hash)
		{
			out += ComputeTsvLine({ row.kind, owner, name, fileSystem.GetFileFullName(at->SourceLump, false).GetChars(), std::to_string(at->SourceLoc), row.flags, row.scope,
				row.version, row.deprecated, row.parent, row.replaces, row.parts, hash });
		}

		// [rc4l] Writes the member's rows and returns the node after it, past an enum's constants.
		const ZCC_TreeNode *Member(const ZCC_TreeNode *node, const std::string &owner)
		{
			Row row;
			switch (node->NodeType)
			{
			case AST_Class:
			case AST_Struct:
				Aggregate(static_cast<const ZCC_Struct *>(node), owner);
				break;
			case AST_MixinDef:
			{
				auto mixin = static_cast<const ZCC_MixinDef *>(node);
				row.kind = "mixin";
				Emit(row, "", Name(mixin->NodeName), node, HeadHash(row, Name(mixin->NodeName)));
				Members(mixin->Body, Name(mixin->NodeName));
				break;
			}
			case AST_Enum:
				return Enum(static_cast<const ZCC_Enum *>(node), owner);
			case AST_ConstantDef:
				row.kind = "const";
				Emit(row, owner, Name(static_cast<const ZCC_ConstantDef *>(node)->NodeName), node, NodeHash(row, node));
				break;
			case AST_StaticArrayStatement:
				row.kind = "const";
				Emit(row, owner, Name(static_cast<const ZCC_StaticArrayStatement *>(node)->Id), node, NodeHash(row, node));
				break;
			case AST_VarDeclarator:
				Fields(static_cast<const ZCC_VarDeclarator *>(node), owner);
				break;
			case AST_FuncDeclarator:
			{
				auto func = static_cast<const ZCC_FuncDeclarator *>(node);
				row.kind = "fn";
				Qualify(row, func->Flags, func->Version);
				Emit(row, owner, Name(func->Name), node, NodeHash(row, node));
				break;
			}
			case AST_Property:
			{
				auto prop = static_cast<const ZCC_Property *>(node);
				// [rc4l] `property prefix:` names the prefix of the class's properties, not a property.
				if (FName(prop->NodeName) == FName("prefix")) break;
				row.kind = "prop";
				row.parts = Joined(static_cast<const ZCC_Identifier *>(prop->Body), ",");
				Emit(row, owner, Name(prop->NodeName), node, NodeHash(row, node));
				break;
			}
			case AST_FlagDef:
			{
				auto flag = static_cast<const ZCC_FlagDef *>(node);
				row.kind = "flag";
				row.flags = (flag->BitValue & InternalFlagDef) ? "internal" : "";
				row.parts = Name(flag->RefName);
				Emit(row, owner, Name(flag->NodeName), node, NodeHash(row, node));
				break;
			}
			default:
				// [rc4l] States, Default blocks and mixin uses declare nothing of their own.
				break;
			}
			return node->SiblingNext;
		}

		void Aggregate(const ZCC_Struct *node, const std::string &owner)
		{
			const std::string name = owner.empty() ? Name(node->NodeName) : owner + "." + Name(node->NodeName);
			// [rc4l] An extension adds members to a class declared elsewhere, so only its members get rows.
			if (!(node->Flags & ZCC_Extension))
			{
				Row row;
				row.kind = node->NodeType == AST_Class ? "class" : "struct";
				Qualify(row, node->Flags, node->Version);
				if (node->NodeType == AST_Class)
				{
					auto cls = static_cast<const ZCC_Class *>(node);
					row.parent = Joined(cls->ParentName, ".");
					row.replaces = Joined(cls->Replaces, ".");
				}
				Emit(row, owner, Name(node->NodeName), node, HeadHash(row, name));
			}
			Members(node->Body, name);
		}

		const ZCC_TreeNode *Enum(const ZCC_Enum *node, const std::string &owner)
		{
			Row row;
			row.kind = "enum";
			std::string printed = ZCC_PrintNode(node).GetChars();
			const ZCC_TreeNode *p = node->SiblingNext;
			// [rc4l] The parser puts an enum's constants after it, ended by a terminator when there are any.
			if (node->Elements != nullptr)
			{
				for (; p->NodeType == AST_ConstantDef; p = p->SiblingNext)
				{
					row.parts += (row.parts.empty() ? "" : ",") + Name(static_cast<const ZCC_ConstantDef *>(p)->NodeName);
					printed += ZCC_PrintNode(p).GetChars();
				}
				p = p->SiblingNext;
			}
			Emit(row, owner, Name(node->NodeName), node, ComputeSymbolHash(printed));
			return p;
		}

		void Fields(const ZCC_VarDeclarator *node, const std::string &owner)
		{
			Row row;
			row.kind = "field";
			Qualify(row, node->Flags, node->Version);
			const ZCC_TreeNode *p = node->Names;
			do
			{
				const std::string name = Name(static_cast<const ZCC_VarName *>(p)->Name);
				// [rc4l] The names of one declaration share its tree, so each hashes its own name with it.
				Emit(row, owner, name, node, NodeHash(row, node, "|" + name));
				p = p->SiblingNext;
			} while (p != node->Names);
		}
	};
}

std::string zs_symbols::Dump(const zs::ZCC_TreeNode *top)
{
	Dumper dumper;
	dumper.Members(top, "");
	return dumper.out;
}
