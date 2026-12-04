// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-player-fields/computation/playerfields_compute.h"

#include <cctype>
#include <cstddef>

namespace zx { namespace playerfields {

namespace {

#define ZX_PF_MEMBER_ROW(name, kind, count, writable, route, save) { #name, kind, count, writable, route, save },
#define ZX_PF_CLASS_ROW(name, kind, count, writable, route, meta) { #name, kind, count, writable, route, kSaveNone },
const Field kFields[] = {
	ZX_PLAYER_MEMBER_FIELDS(ZX_PF_MEMBER_ROW)
	ZX_PLAYER_CLASS_FIELDS(ZX_PF_CLASS_ROW)
};
#undef ZX_PF_MEMBER_ROW
#undef ZX_PF_CLASS_ROW

#define ZX_PF_COUNT(...) + 1
constexpr int kMemberCount = 0 ZX_PLAYER_MEMBER_FIELDS(ZX_PF_COUNT);
#undef ZX_PF_COUNT

constexpr int kCount = int(sizeof(kFields) / sizeof(kFields[0]));

bool SameName(const char *a, const char *b)
{
	for (; *a != '\0' && *b != '\0'; ++a, ++b)
	{
		if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b)))
			return false;
	}
	return *a == *b;
}

} // namespace

int ComputeFieldCount()
{
	return kCount;
}

int ComputeMemberFieldCount()
{
	return kMemberCount;
}

const Field &ComputeFieldAt(int index)
{
	return kFields[index];
}

int ComputeFieldIndex(const char *name)
{
	if (name == nullptr)
		return -1;
	for (int i = 0; i < kCount; ++i)
	{
		if (SameName(kFields[i].name, name))
			return i;
	}
	return -1;
}

bool ComputeIsText(Kind kind)
{
	switch (kind)
	{
	case kName:
	case kInventoryClass:
	case kActorClass:
	case kTexture:
	case kSprite:
	case kSoundClass:
	case kMetaString:
	case kMetaName:
		return true;
	default:
		return false;
	}
}

zx::acsfields::FieldShape ComputeNumberShape(const Field &field)
{
	zx::acsfields::FieldKind kind;
	switch (field.kind)
	{
	case kInt: kind = zx::acsfields::kFieldInt; break;
	case kFixed: kind = zx::acsfields::kFieldFixed; break;
	case kSingle: kind = zx::acsfields::kFieldSingle; break;
	case kBool: kind = zx::acsfields::kFieldBool; break;
	default: return zx::acsfields::FieldShape{ zx::acsfields::kFieldNone, 0, false };
	}
	return zx::acsfields::FieldShape{ kind, field.count, field.writable };
}

bool ComputeWriteAllowed(const Field &field, int index, bool netClient)
{
	return field.writable && !netClient && index >= 0 && index < field.count;
}

bool ComputeSends(const Field &field)
{
	return field.writable && field.route == kRouteNone;
}

bool ComputeSavedInBlock(const Field &field, int saveVersion, int newVersion)
{
	return field.save == kSaveNew && saveVersion >= newVersion;
}

bool ComputeWireOk(int index, int element)
{
	return index >= 0 && index < kCount && ComputeSends(kFields[index]) && element >= 0 && element < kFields[index].count;
}

int ComputeHandlePlayer(bool hasPlayer, bool isPlayersBody, bool dolls, int playerNumber)
{
	if (!hasPlayer || (!isPlayersBody && !dolls))
		return -1;
	return playerNumber;
}

}} // namespace zx::playerfields
