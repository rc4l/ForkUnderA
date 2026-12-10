// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Replicated script fields on the compiler's side (netfields.h).
#include "features/zscript/interface/netfields.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include "features/zscript/zscript.h"
#include "features/zscript/backend/codegen.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/core/scopebarrier.h"
#include "features/zscript/core/types.h"
#include "features/zscript/computation/events_compute.h"
#include "features/zscript/computation/netschema_compute.h"
#include "features/zscript/interface/eventslots.h"
#include "features/zscript/interface/loadreport.h"
#include "features/zscript/interface/savefields.h"
#include "features/zscript/interface/standins.h"
#include "features/net-snapshot/computation/scriptwire_compute.h"
#include "dobject.h"

namespace zs {

namespace {

// [rc4l] Each play field mods' ui code reads, with the audience the reads give it.
std::map<const PField *, uint8_t> Reads;

// [rc4l] The schemas this load made, one a class with replicated fields, and their lines.
std::vector<std::unique_ptr<NetSchema>> Schemas;
std::vector<std::string> Lines;

// [rc4l] The side the code being compiled runs on, a virtual function's that takes its class's scope being its class's.
int OuterSide(FCompileContext &ctx)
{
	if (ctx.Function == nullptr || ctx.Function->Variants.Size() == 0) return FScopeBarrier::Side_PlainData;
	const int flags = ctx.Function->Variants[0].Flags;
	if (((flags & (VARF_VirtualScope | VARF_Virtual)) == (VARF_VirtualScope | VARF_Virtual)) && ctx.Class != nullptr) return FScopeBarrier::SideFromObjectFlags(ctx.Class->ScopeFlags);
	return FScopeBarrier::SideFromFlags(flags);
}

bool IsGlobalNamed(FxExpression *x, const char *name)
{
	return x != nullptr && x->ExprType == EFX_GlobalVariable && static_cast<FxMemberBase *>(x)->membervar->SymbolName == FName(name);
}

// [rc4l] Whether object is the console player's pawn, players[consoleplayer].mo or a status bar's CPlayer.mo, through any casts.
bool ThroughConsolePlayer(FxExpression *object)
{
	while (object != nullptr && object->ExprType == EFX_DynamicCast) object = static_cast<FxDynamicCast *>(object)->expr;
	if (object == nullptr || object->ExprType != EFX_StructMember) return false;
	auto mo = static_cast<FxStructMember *>(object);
	if (mo->membervar->SymbolName != FName("mo") || mo->classx == nullptr) return false;
	FxExpression *player = mo->classx;
	if (player->ExprType == EFX_ArrayElement)
	{
		auto element = static_cast<FxArrayElement *>(player);
		return IsGlobalNamed(element->Array, "players") && IsGlobalNamed(element->index, "consoleplayer");
	}
	return (player->ExprType == EFX_ClassMember || player->ExprType == EFX_StructMember) && static_cast<FxMemberBase *>(player)->membervar->SymbolName == FName("CPlayer");
}

// [rc4l] Whether a field is one a mod declares and play code owns: no engine field, library field, constant, static or ui field replicates.
bool ModField(const PField *field)
{
	return field != nullptr && field->mDefFileNo > 0 && !(field->Flags & (VARF_Native | VARF_Meta | VARF_Static)) && FScopeBarrier::SideFromFlags(field->Flags) != FScopeBarrier::Side_UI;
}

// [rc4l] Whether a field's value is all in its bytes, so a client may put back the bytes it saved.
bool PlainValue(PType *type)
{
	if (type->isArray()) return PlainValue(static_cast<PArray *>(type)->ElementType);
	return type->isNumeric() || type == TypeBool || type == TypeName || type == TypeSound || type == TypeColor || type == TypeTextureID ||
		type == TypeVector2 || type == TypeVector3 || type == TypeVector4 || type == TypeFVector2 || type == TypeFVector3 || type == TypeFVector4;
}

// [rc4l] The mod fields of each PlayerPawn class whose movement script a client runs for its own pawn, from that class up to PlayerPawn: each goes to its player, as a read through the console player would send it.
void ChooseMovementFields(std::map<const PField *, uint8_t> &chosen, std::set<const PField *> &predicted)
{
	const PClass *pawn = PClass::FindClass("PlayerPawn");
	if (pawn == nullptr) return;
	for (PClass *cls : PClass::m_Types)
	{
		if (!(cls->ScriptOverrides & (SO_PlayerThink | SO_MovePlayer | SO_CheckJump)) || !cls->IsDescendantOf(pawn)) continue;
		for (PClass *c = cls; c != nullptr && c != pawn; c = c->ParentClass)
		{
			if (c->VMType == nullptr) continue;
			for (PField *field : c->Fields)
			{
				if (!ModField(field)) continue;
				auto was = chosen.find(field);
				chosen[field] = was == chosen.end() ? NetAudience_Owner : ComputeNetAudienceMerge(was->second, NetAudience_Owner);
				if (PlainValue(field->Type)) predicted.insert(field);
			}
		}
	}
}

// [rc4l] The script field a FUANET line names on its class or an ancestor, or null.
// [rc4l] A handler's UI flags, which the server's play code sets and each client's input reads, once a mod's handler takes GUI events.
void ChooseHandlerUiFields(std::map<const PField *, uint8_t> &chosen)
{
	PClass *base = PClass::FindClass("StaticEventHandler");
	if (base == nullptr) return;
	bool takesGui = false;
	for (PClass *cls : PClass::m_Types) takesGui |= cls->IsDescendantOf(base) && (EventMask(cls) & ComputeEventBit(EV_UiProcess)) != 0;
	if (!takesGui) return;
	for (const char *name : { "IsUiProcessor", "RequireMouse" })
	{
		PField *field = dyn_cast<PField>(base->FindSymbol(name, false));
		if (field != nullptr) chosen.emplace(field, uint8_t(NetAudience_All));
	}
}

PField *FindRuleField(const NetFieldRule &rule)
{
	for (const PClass *cls = PClass::FindClass(rule.cls.c_str()); cls != nullptr && cls->VMType != nullptr; cls = cls->ParentClass)
	{
		for (PField *field : cls->Fields)
		{
			if (field->SymbolName == FName(rule.field.c_str())) return field;
		}
	}
	return nullptr;
}

// [rc4l] One FUANET lump's rules over the chosen fields, each line it cannot apply a load warning.
void ApplyRules(const LumpSource &source, int lump, std::map<const PField *, uint8_t> &chosen)
{
	std::string text(source.Length(lump), '\0');
	if (!text.empty()) source.Read(lump, &text[0]);
	const int container = source.Container(lump);
	const FString where = source.FullName(lump);
	std::vector<std::string> problems;
	for (const NetFieldRule &rule : ComputeNetFieldRules(text, problems))
	{
		PField *field = FindRuleField(rule);
		if (!ModField(field))
		{
			AddLoadWarning(container, WarnKind::NetField, FStringf("%s.%s is no mod's play field", rule.cls.c_str(), rule.field.c_str()), where);
			continue;
		}
		if (rule.audience == NetAudience_None) chosen.erase(field);
		else chosen[field] = rule.audience;
	}
	for (const std::string &problem : problems) AddLoadWarning(container, WarnKind::NetField, problem.c_str(), where);
}

// [rc4l] A class's replicated fields, its ancestors' first and its own by offset, each declaring class's own lines added once.
const std::vector<const PField *> &ClassFields(PClass *cls, const std::map<const PField *, uint8_t> &chosen, std::map<PClass *, std::vector<const PField *>> &memo)
{
	auto known = memo.find(cls);
	if (known != memo.end()) return known->second;
	std::vector<const PField *> fields;
	if (cls->ParentClass != nullptr) fields = ClassFields(cls->ParentClass, chosen, memo);
	std::vector<const PField *> own;
	if (cls->VMType != nullptr)
	{
		for (PField *field : cls->Fields)
		{
			if (chosen.count(field) == 0) continue;
			own.push_back(field);
			const uint8_t audience = chosen.at(field);
			Lines.push_back(FStringf("%s.%s %s %s", cls->TypeName.GetChars(), field->SymbolName.GetChars(), field->Type->DescriptiveName(), audience == NetAudience_Owner ? "owner" : "all").GetChars());
		}
	}
	std::sort(own.begin(), own.end(), [](const PField *a, const PField *b) { return a->Offset < b->Offset; });
	fields.insert(fields.end(), own.begin(), own.end());
	return memo[cls] = fields;
}

NetWireHooks Hooks;

// [rc4l] The most elements a received array or map may claim, past which the payload is refused.
constexpr uint64_t ReceivedCountMax = 4096;

using zx::netsnapshot::ComputeWirePutVarint;
using zx::netsnapshot::ComputeWireGetVarint;
using zx::netsnapshot::ComputeWirePutText;

// [rc4l] Writes each value it is shown: integers zigzagged, floats in 32 bits, text capped, an object by its net id, a class or state by name.
class WireOut : public FieldArchive
{
	std::string &Out;

public:
	explicit WireOut(std::string &out) : Out(out) {}
	bool Storing() const override { return true; }
	void Int(int &value) override { ComputeWirePutVarint(Out, zx::netsnapshot::ComputeWireZigzag(value)); }
	void Float(double &value) override { zx::netsnapshot::ComputeWirePutFloat(Out, value); }
	void String(FString &value) override { ComputeWirePutText(Out, value.GetChars()); }
	void Name(FName &value) override { ComputeWirePutText(Out, value.GetChars()); }
	void Sound(int &id) override { Int(id); }
	void Texture(int &id) override { Int(id); }
	void Object(DObject *&value) override
	{
		const bool live = value != nullptr && !(value->ObjectFlags & OF_EuthanizeMe) && Hooks.NetIdOf != nullptr;
		ComputeWirePutVarint(Out, live ? Hooks.NetIdOf(value) : 0);
	}
	void State(FState *&value) override
	{
		std::string owner;
		unsigned index = 0;
		if (value == nullptr || Hooks.StateName == nullptr || !Hooks.StateName(value, owner, index)) owner.clear(), index = 0;
		ComputeWirePutText(Out, owner);
		ComputeWirePutVarint(Out, index);
	}
	void Class(PClass *&value) override { ComputeWirePutText(Out, value != nullptr ? value->TypeName.GetChars() : ""); }
	void Count(unsigned &count) override { ComputeWirePutVarint(Out, count); }
};

// [rc4l] Reads them back into an object's fields, an object through objectOf and past the collector's barrier; Bad once anything is cut short.
class WireIn : public FieldArchive
{
	const uint8_t *P;
	size_t Len;
	size_t &At;
	DObject *Holder;
	DObject *(*ObjectOf)(unsigned);

	std::string Text()
	{
		std::string text;
		if (!zx::netsnapshot::ComputeWireGetText(P, Len, At, text)) Bad = true;
		return text;
	}

	uint64_t Varint()
	{
		uint64_t value = 0;
		if (!ComputeWireGetVarint(P, Len, At, value)) Bad = true;
		return value;
	}

public:
	bool Bad = false;
	WireIn(const uint8_t *p, size_t len, size_t &at, DObject *holder, DObject *(*objectOf)(unsigned)) : P(p), Len(len), At(at), Holder(holder), ObjectOf(objectOf) {}
	bool Storing() const override { return false; }
	void Int(int &value) override { value = (int)zx::netsnapshot::ComputeWireUnzigzag(Varint()); }
	void Float(double &value) override
	{
		if (!zx::netsnapshot::ComputeWireGetFloat(P, Len, At, value)) Bad = true;
	}
	void String(FString &value) override { value = Text().c_str(); }
	void Name(FName &value) override { value = FName(Text().c_str()); }
	void Sound(int &id) override { Int(id); }
	void Texture(int &id) override { Int(id); }
	void Object(DObject *&value) override
	{
		const uint64_t id = Varint();
		value = id != 0 && ObjectOf != nullptr ? ObjectOf((unsigned)id) : nullptr;
		if (value != nullptr) GC::WriteBarrier(Holder, value);
	}
	void State(FState *&value) override
	{
		const std::string owner = Text();
		const uint64_t index = Varint();
		value = !owner.empty() && Hooks.StateAt != nullptr ? Hooks.StateAt(owner.c_str(), (unsigned)index) : nullptr;
	}
	void Class(PClass *&value) override
	{
		const std::string name = Text();
		value = name.empty() ? nullptr : const_cast<PClass *>(PClass::FindClass(name.c_str()));
	}
	void Count(unsigned &count) override
	{
		uint64_t n = Varint();
		if (n > ReceivedCountMax)
		{
			Bad = true;
			n = 0;
		}
		count = (unsigned)n;
	}
};

// [rc4l] The fields at base as wire bytes, one string a field.
void Encode(void *base, const NetSchema &schema, std::vector<std::string> &values)
{
	values.resize(schema.Fields.size());
	for (size_t f = 0; f < schema.Fields.size(); f++)
	{
		values[f].clear();
		WireOut out(values[f]);
		ArchiveFieldAt(base, schema.Fields[f], out);
	}
}

} // namespace

void SetNetWireHooks(const NetWireHooks &hooks)
{
	Hooks = hooks;
}

bool NetFieldValues(DObject *obj, std::vector<std::string> &values, const std::vector<std::string> *&defaults, const std::vector<uint8_t> *&audiences)
{
	if (obj == nullptr || obj->GetClass()->ScriptNetSchema == nullptr) return false;
	const PClass *cls = obj->GetClass();
	NetSchema &schema = const_cast<NetSchema &>(*cls->ScriptNetSchema);
	// [rc4l] A class with no defaults block has none to leave out, so every field goes once.
	if (!schema.HaveDefaults && cls->Defaults != nullptr) Encode(cls->Defaults, schema, schema.Defaults);
	schema.HaveDefaults = true;
	Encode(obj, schema, values);
	defaults = &schema.Defaults;
	audiences = &schema.Audiences;
	return true;
}

bool ApplyNetFields(DObject *obj, uint64_t mask, const uint8_t *p, size_t len, size_t at, DObject *(*objectOf)(unsigned))
{
	if (obj == nullptr || obj->GetClass()->ScriptNetSchema == nullptr) return false;
	const NetSchema &schema = *obj->GetClass()->ScriptNetSchema;
	if (schema.Fields.size() < zx::netsnapshot::SCRIPT_FIELDS_MAX && (mask >> schema.Fields.size()) != 0) return false;
	WireIn in(p, len, at, obj, objectOf);
	for (size_t f = 0; f < schema.Fields.size() && !in.Bad; f++)
	{
		if (mask & (1ull << f)) ArchiveFieldAt(obj, schema.Fields[f], in);
	}
	return !in.Bad && at == len;
}

void NoteNetFieldRead(const PField *field, FxExpression *object, FCompileContext &ctx)
{
	if (!ModField(field)) return;
	if (object == nullptr || object->ValueType == nullptr || !object->ValueType->isObjectPointer()) return;
	if (ContainerOf(ctx) <= 0 || OuterSide(ctx) != FScopeBarrier::Side_UI) return;
	PClass *cls = static_cast<PObjectPointer *>(object->ValueType)->PointedClass();
	if (cls == nullptr || cls->VMType == nullptr || FScopeBarrier::SideFromObjectFlags(cls->VMType->ScopeFlags) != FScopeBarrier::Side_Play) return;
	const uint8_t audience = ThroughConsolePlayer(object) ? NetAudience_Owner : NetAudience_All;
	auto was = Reads.find(field);
	Reads[field] = was == Reads.end() ? audience : ComputeNetAudienceMerge(was->second, audience);
}

void BuildNetSchemas()
{
	for (PClass *cls : PClass::m_Types) cls->ScriptNetSchema = nullptr;
	Schemas.clear();
	Lines.clear();
	std::map<const PField *, uint8_t> chosen = Reads;
	std::set<const PField *> predicted;
	ChooseMovementFields(chosen, predicted);
	ChooseHandlerUiFields(chosen);
	const LumpSource *source = GetLumpSource();
	if (source != nullptr)
	{
		for (int lump : source->LumpsNamed("FUANET")) ApplyRules(*source, lump, chosen);
	}
	if (chosen.empty()) return;
	std::map<PClass *, std::vector<const PField *>> memo;
	for (PClass *cls : PClass::m_Types)
	{
		std::vector<const PField *> fields = ClassFields(cls, chosen, memo);
		if (fields.empty()) continue;
		if (fields.size() > zx::netsnapshot::SCRIPT_FIELDS_MAX)
		{
			AddLoadWarning(fields[zx::netsnapshot::SCRIPT_FIELDS_MAX]->mDefFileNo, WarnKind::NetField, FStringf("%s replicates its first %d fields", cls->TypeName.GetChars(), int(zx::netsnapshot::SCRIPT_FIELDS_MAX)), "");
			fields.resize(zx::netsnapshot::SCRIPT_FIELDS_MAX);
		}
		auto schema = std::make_unique<NetSchema>();
		schema->Fields = fields;
		for (const PField *field : fields)
		{
			schema->Audiences.push_back(chosen.at(field));
			if (predicted.count(field) != 0) schema->Predicted.push_back({ size_t(field->Offset), size_t(field->Type->Size) });
		}
		cls->ScriptNetSchema = schema.get();
		Schemas.push_back(std::move(schema));
	}
	std::sort(Lines.begin(), Lines.end());
}

void ClearNetFields()
{
	Reads.clear();
	for (PClass *cls : PClass::m_Types) cls->ScriptNetSchema = nullptr;
	Schemas.clear();
	Lines.clear();
}

std::vector<std::string> NetSchemaLines()
{
	return Lines;
}

bool HasNetFields()
{
	return !Schemas.empty();
}

uint32_t NetSchemaHash()
{
	return ComputeNetSchemaHash(Lines);
}

} // namespace zs
