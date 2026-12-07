// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/exactvalues.h"

#include "actor.h"
#include "farchive.h"
#include "m_fixed.h"

#include <cstdint>

namespace zx { namespace decorateuzdoom {

using namespace zx::decorateblocks;

static int64_t FieldBits(const AActor *actor, NativeField field)
{
	switch (field)
	{
	case kNativeFieldAngle: return actor->angle;
	case kNativeFieldPitch: return actor->pitch.Raw();
	case kNativeFieldRoll: return actor->roll;
	case kNativeFieldAlpha: return actor->alpha.Raw();
	case kNativeFieldScaleX: return actor->scaleX.Raw();
	default: return actor->scaleY.Raw();
	}
}

static bool IsAngle(NativeField field)
{
	return field == kNativeFieldAngle || field == kNativeFieldPitch || field == kNativeFieldRoll;
}

// [Doruk-Aksoy] The engine's value in degrees or units, a pitch signed as DECORATE reads it.
static double FieldValue(const AActor *actor, NativeField field)
{
	if (field == kNativeFieldPitch)
		return ANGLE2DBL((int)actor->pitch.Raw());
	if (IsAngle(field))
		return ANGLE2DBL((angle_t)FieldBits(actor, field));
	return double(FieldBits(actor, field)) / 65536.;
}

void KeepExactWrite(AActor *actor, NativeField field, double value)
{
	const bool kept = ComputeExactKept(value, FieldValue(actor, field), IsAngle(field) ? 90. / ANGLE_90 : 1. / 65536., IsAngle(field));
	if (!kept && actor->Ext().FuaExact.Size() == 0)
		return;
	TArray<ExactValue> &exact = actor->ExtW().FuaExact;
	if (exact.Size() == 0)
	{
		const ExactValue none = { 0, 0, false };
		for (int i = 0; i < kNativeFields; ++i)
			exact.Push(none);
	}
	const ExactValue written = { FieldBits(actor, field), value, kept };
	exact[field] = written;
}

double ReadExact(const AActor *actor, NativeField field, double engineValue)
{
	const TArray<ExactValue> &exact = actor->Ext().FuaExact;
	return exact.Size() == kNativeFields ? ComputeExactRead(exact[field], FieldBits(actor, field), engineValue) : engineValue;
}

void SerializeExact(FArchive &arc, AActor *actor)
{
	DWORD count = actor->Ext().FuaExact.Size();
	arc << count;
	if (count == 0)
		return;
	TArray<ExactValue> &exact = actor->ExtW().FuaExact;
	exact.Resize(count);
	for (DWORD i = 0; i < count; ++i)
	{
		// [Doruk-Aksoy] SQWORD, since int64_t is a long on Linux and FArchive takes a long long.
		SQWORD bits = exact[i].bits;
		arc << bits << exact[i].value << exact[i].set;
		exact[i].bits = bits;
	}
}

}} // namespace zx::decorateuzdoom
