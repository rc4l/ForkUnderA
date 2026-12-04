// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-player-fields/playerfields.h"

#include <cstddef>
#include <cstring>
#include <type_traits>

#include "actor.h"
#include "d_player.h"
#include "farchive.h"
#include "info.h"
#include "p_acs.h"
#include "r_state.h"
#include "version.h"
#include "textures/textures.h"
#include "g_shared/a_pickups.h"
#include "features/acs-handles/acshandles.h"
#include "features/acs-parity/acsparity.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"

static_assert(zx::playerfields::kSaveVersion <= SAVEVER, "SAVEVER holds the player fields' block");
static_assert(sizeof(PalEntry) == sizeof(int32_t), "DamageFade reads as an int");

namespace zx { namespace playerfields {

namespace {

// [Doruk-Aksoy] Whether a member of type T holds a field of `kind`, so the table can't name a field by the wrong kind.
template <class T> constexpr bool Holds(Kind kind)
{
	return (kind == kInt || kind == kSprite) ? (std::is_same<T, int>::value || std::is_same<T, PalEntry>::value)
		: kind == kFixed ? std::is_same<T, fixed_t>::value
		: kind == kSingle ? std::is_same<T, float>::value
		: kind == kBool ? std::is_same<T, bool>::value
		: kind == kName ? std::is_same<T, FNameNoInit>::value
		: (kind == kInventoryClass || kind == kActorClass) ? std::is_same<T, const PClass *>::value
		: kind == kTexture ? std::is_same<T, FTextureID>::value
		: kind == kInventory ? std::is_same<T, TObjPtr<AInventory>>::value
		: false;
}

#define ZX_PF_CHECK(name, kind, count, writable, route, save) \
	static_assert(Holds<std::remove_extent<decltype(APlayerPawn::name)>::type>(kind), #name " is held as its kind says"); \
	static_assert(sizeof(APlayerPawn::name) == sizeof(std::remove_extent<decltype(APlayerPawn::name)>::type) * (count), #name " has its count");
ZX_PLAYER_MEMBER_FIELDS(ZX_PF_CHECK)
#undef ZX_PF_CHECK

#define ZX_PF_ADDRESS(name, kind, count, writable, route, save) [](APlayerPawn *p) -> unsigned char * { return reinterpret_cast<unsigned char *>(&p->name); },
unsigned char *(*const kAddress[])(APlayerPawn *) = { ZX_PLAYER_MEMBER_FIELDS(ZX_PF_ADDRESS) };
#undef ZX_PF_ADDRESS

#define ZX_PF_SIZE(name, kind, count, writable, route, save) sizeof(std::remove_extent<decltype(APlayerPawn::name)>::type),
const size_t kElementSize[] = { ZX_PLAYER_MEMBER_FIELDS(ZX_PF_SIZE) };
#undef ZX_PF_SIZE

#define ZX_PF_META(name, kind, count, writable, route, meta) APMETA_##meta,
const int kMeta[] = { ZX_PLAYER_CLASS_FIELDS(ZX_PF_META) };
#undef ZX_PF_META

APlayerPawn *PawnOf(AActor *actor)
{
	return actor != NULL && actor->IsKindOf(RUNTIME_CLASS(APlayerPawn)) ? static_cast<APlayerPawn *>(actor) : NULL;
}

unsigned char *ElementOf(APlayerPawn *pawn, int field, int index)
{
	return kAddress[field](pawn) + kElementSize[field] * size_t(index);
}

const char *NameOrEmpty(FName name)
{
	return name == NAME_None ? "" : name.GetChars();
}

// [Doruk-Aksoy] A text field's element as a string, "" for none.
FString TextOf(APlayerPawn *pawn, int field, int index)
{
	const Field &f = ComputeFieldAt(field);
	if (field >= ComputeMemberFieldCount())
	{
		const FMetaTable &meta = pawn->GetClass()->Meta;
		const int id = kMeta[field - ComputeMemberFieldCount()];
		switch (f.kind)
		{
		case kSoundClass: return zx::acsparity::SoundClassOf(pawn);
		case kMetaName: return NameOrEmpty(ENamedName(meta.GetMetaInt(id, NAME_None)));
		default:
		{
			const char *text = meta.GetMetaString(id + index);
			return text != NULL ? text : "";
		}
		}
	}
	const unsigned char *at = ElementOf(pawn, field, index);
	switch (f.kind)
	{
	case kName: return NameOrEmpty(*reinterpret_cast<const FNameNoInit *>(at));
	case kTexture:
	{
		const FTextureID id = *reinterpret_cast<const FTextureID *>(at);
		FTexture *texture = id.isValid() ? TexMan[id] : NULL;
		return texture != NULL ? texture->Name : FString();
	}
	case kSprite:
	{
		const int sprite = *reinterpret_cast<const int *>(at);
		return sprite > 0 && unsigned(sprite) < sprites.Size() ? sprites[sprite].name : "";
	}
	default:
	{
		const PClass *type = *reinterpret_cast<const PClass *const *>(at);
		return type != NULL ? type->TypeName.GetChars() : "";
	}
	}
}

// [Doruk-Aksoy] A number field's element as ACS reads it.
int32_t NumberOf(APlayerPawn *pawn, int field, int index)
{
	const Field &f = ComputeFieldAt(field);
	if (field >= ComputeMemberFieldCount())
	{
		const int meta = pawn->GetClass()->Meta.GetMetaInt(kMeta[field - ComputeMemberFieldCount()]);
		switch (f.kind)
		{
		case kMetaLowByte: return meta & 255;
		case kMetaHighByte: return (meta >> 8) & 255;
		default: return zx::acsfields::ComputeFixedToAcs(pawn->GetClass()->Meta.GetMetaFixed(kMeta[field - ComputeMemberFieldCount()] + index).Raw());
		}
	}
	if (f.kind == kInventory)
		return zx::acshandles::HandleFor(*reinterpret_cast<TObjPtr<AInventory> *>(ElementOf(pawn, field, index)));
	return zx::acsfields::ComputeFieldRead(ComputeNumberShape(f), kAddress[field](pawn), index);
}

// [Doruk-Aksoy] Stores an unrouted member field's element, a text kind by its name; false for a name naming nothing it can hold.
bool Store(APlayerPawn *pawn, int field, int index, int32_t value, const char *text)
{
	const Field &f = ComputeFieldAt(field);
	unsigned char *at = ElementOf(pawn, field, index);
	switch (f.kind)
	{
	case kName:
		*reinterpret_cast<FNameNoInit *>(at) = FName(text);
		return true;
	case kInventoryClass:
	case kActorClass:
	{
		const PClass *type = *text != '\0' ? PClass::FindClass(text) : NULL;
		if (*text != '\0' && (type == NULL || !type->IsDescendantOf(f.kind == kInventoryClass ? RUNTIME_CLASS(AInventory) : RUNTIME_CLASS(AActor))))
			return false;
		*reinterpret_cast<const PClass **>(at) = type;
		return true;
	}
	case kTexture:
	{
		FTextureID id;
		id.SetInvalid();
		if (*text != '\0')
			id = TexMan.CheckForTexture(text, FTexture::TEX_Any);
		if (*text != '\0' && !id.isValid())
			return false;
		*reinterpret_cast<FTextureID *>(at) = id;
		return true;
	}
	case kSprite:
	{
		const int sprite = *text != '\0' ? (strlen(text) == 4 ? GetSpriteIndex(text, false) : -1) : 0;
		if (sprite < 0)
			return false;
		*reinterpret_cast<int *>(at) = sprite;
		return true;
	}
	default:
		return zx::acsfields::ComputeFieldWrite(ComputeNumberShape(f), kAddress[field](pawn), index, value);
	}
}

// [Doruk-Aksoy] Sends an unrouted field's element as it now stands, to every client or to `client` alone.
void Send(APlayerPawn *pawn, int field, int index, int client)
{
	const bool text = ComputeIsText(ComputeFieldAt(field).kind);
	zx::netreplication::SendPlayerField(pawn, field, index, text ? 0 : NumberOf(pawn, field, index), text ? TextOf(pawn, field, index).GetChars() : "", client);
}

int PropertyOf(Route route)
{
	switch (route)
	{
	case kRouteJumpZ: return APROP_JumpZ;
	case kRouteViewHeight: return APROP_ViewHeight;
	case kRouteMaxHealth: return APROP_SpawnHealth;
	case kRouteMvType: return APROP_MvType;
	default: return APROP_RejumpDelay;
	}
}

} // namespace

bool Has(AActor *actor, const char *name)
{
	return PawnOf(actor) != NULL && ComputeFieldIndex(name) >= 0;
}

int32_t Get(AActor *actor, const char *name, int index)
{
	APlayerPawn *pawn = PawnOf(actor);
	const int field = ComputeFieldIndex(name);
	if (pawn == NULL || field < 0 || index < 0 || index >= ComputeFieldAt(field).count)
		return 0;
	if (ComputeIsText(ComputeFieldAt(field).kind))
		return GlobalACSStrings.AddString(TextOf(pawn, field, index));
	return NumberOf(pawn, field, index);
}

bool Set(AActor *actor, const char *name, int index, int32_t value, const PropertyWriter &writer)
{
	APlayerPawn *pawn = PawnOf(actor);
	const int field = ComputeFieldIndex(name);
	if (pawn == NULL || field < 0 || !ComputeWriteAllowed(ComputeFieldAt(field), index, zx::net::InClientMode()))
		return false;
	const Field &f = ComputeFieldAt(field);
	const char *text = ComputeIsText(f.kind) ? FBehavior::StaticLookupString(value) : "";
	if (text == NULL)
		return false;
	if (f.route == kRouteSoundClass)
	{
		zx::acsparity::SetSoundClass(pawn, text);
		return true;
	}
	if (f.route != kRouteNone)
	{
		writer.set(writer.script, pawn, PropertyOf(f.route), value);
		return NumberOf(pawn, field, index) == value;
	}
	if (!Store(pawn, field, index, value, text))
		return false;
	Send(pawn, field, index, -1);
	return true;
}

int HandlePlayer(AActor *actor, bool dolls)
{
	if (actor == NULL)
		return -1;
	return ComputeHandlePlayer(actor->player != NULL, actor->player != NULL && actor->player->mo == actor, dolls,
		actor->player != NULL ? int(actor->player - players) : -1);
}

void Serialize(FArchive &arc, APlayerPawn *pawn)
{
	for (int field = 0; field < ComputeMemberFieldCount(); ++field)
	{
		const Field &f = ComputeFieldAt(field);
		if (!ComputeSavedInBlock(f, SaveVersion, kSaveVersion))
			continue;
		for (int index = 0; index < f.count; ++index)
		{
			unsigned char *at = ElementOf(pawn, field, index);
			switch (f.kind)
			{
			case kFixed: arc << *reinterpret_cast<fixed_t *>(at); break;
			case kSingle: arc << *reinterpret_cast<float *>(at); break;
			case kBool: arc << *reinterpret_cast<bool *>(at); break;
			case kInventoryClass:
			case kActorClass: arc << *reinterpret_cast<const PClass **>(at); break;
			case kName: arc << *reinterpret_cast<FNameNoInit *>(at); break;
			case kTexture: arc << *reinterpret_cast<FTextureID *>(at); break;
			default: arc << *reinterpret_cast<int *>(at); break;
			}
		}
	}
}

void SendChanged(AActor *actor, unsigned int client)
{
	APlayerPawn *pawn = PawnOf(actor);
	if (pawn == NULL)
		return;
	APlayerPawn *defaults = static_cast<APlayerPawn *>(pawn->GetDefault());
	for (int field = 0; field < ComputeMemberFieldCount(); ++field)
	{
		if (!ComputeSends(ComputeFieldAt(field)))
			continue;
		for (int index = 0; index < ComputeFieldAt(field).count; ++index)
		{
			if (memcmp(ElementOf(pawn, field, index), ElementOf(defaults, field, index), kElementSize[field]) != 0)
				Send(pawn, field, index, int(client));
		}
	}
}

bool Apply(AActor *actor, int field, int element, int32_t value, const char *text)
{
	APlayerPawn *pawn = PawnOf(actor);
	if (pawn == NULL || !ComputeWireOk(field, element) || field >= ComputeMemberFieldCount())
		return false;
	return Store(pawn, field, element, value, text != NULL ? text : "");
}

}} // namespace zx::playerfields
