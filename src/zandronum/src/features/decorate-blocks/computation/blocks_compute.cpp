// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-blocks/computation/blocks_compute.h"

#include <algorithm>
#include <cctype>
#include <cstddef>

namespace zx { namespace decorateblocks {

LoopStep ComputeLoopStep(BlockSignal body)
{
	switch (body)
	{
	case kBlockBreak:
		return { true, kBlockNext };
	case kBlockReturn:
	case kBlockStop:
		return { true, body };
	default:
		return { false, kBlockNext };
	}
}

const char *ComputeLoopJumpError(BlockSignal jump, int loopDepth)
{
	if (loopDepth > 0)
		return nullptr;
	return jump == kBlockBreak ? "'break' outside of a loop" : "'continue' outside of a loop";
}

bool ComputeIfDropped(unsigned thenStatements, bool hasElse, bool elseIsIf, unsigned elseStatements)
{
	return thenStatements == 0 && (!hasElse || (!elseIsIf && elseStatements == 0));
}

bool ComputeLoopBudgetSpend(int &remaining)
{
	if (remaining <= 0)
		return false;
	--remaining;
	return true;
}

bool ComputeBlockTakesJump(bool inClientMode, bool clientsideOnly, bool captured)
{
	return captured || !inClientMode || clientsideOnly;
}

bool ComputeChainResult(BlockReturn kind, bool value)
{
	switch (kind)
	{
	case kReturnState:
		return false;
	case kReturnValue:
		return value;
	default:
		return true;
	}
}

bool ComputeReturnsAgree(const BlockReturn *kinds, unsigned count)
{
	for (unsigned i = 1; i < count; i++)
	{
		if (kinds[i] != kinds[0])
			return false;
	}
	return true;
}

bool ComputeBlockResolved(bool statementsResolved, int errorsBefore, int errorsAfter)
{
	return statementsResolved && errorsAfter == errorsBefore;
}

// [Doruk-Aksoy] Whether two names match, case aside, as DECORATE's names do.
static bool SameName(const char *a, const char *b)
{
	for (; *a != '\0' && *b != '\0'; ++a, ++b)
	{
		if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b)))
			return false;
	}
	return *a == *b;
}

// [Doruk-Aksoy] The row of a table keyed by its field name that names field, or nullptr.
template <typename Row, size_t N>
static const Row *FindNamed(const Row (&table)[N], const char *field)
{
	if (field == nullptr)
		return nullptr;
	for (size_t i = 0; i < N; ++i)
	{
		if (SameName(field, table[i].field))
			return &table[i];
	}
	return nullptr;
}

const char *ComputeFieldWriteHint(const char *field)
{
	static const struct { const char *field, *action; } kHints[] =
	{
		{ "x", "A_Warp" }, { "y", "A_Warp" }, { "z", "A_Warp" },
		{ "velx", "A_ChangeVelocity" }, { "vely", "A_ChangeVelocity" }, { "velz", "A_ChangeVelocity" },
		{ "momx", "A_ChangeVelocity" }, { "momy", "A_ChangeVelocity" }, { "momz", "A_ChangeVelocity" },
		{ "defthreshold", "A_SetChaseThreshold" }, { "radius", "A_SetSize" }, { "tid", "Thing_ChangeTID" },
	};
	const auto *hint = FindNamed(kHints, field);
	return hint != nullptr ? hint->action : nullptr;
}

FieldWrite ComputeFieldWrite(const char *field)
{
	// [Doruk-Aksoy] UZDoom's actor.zs: these are native readonly.
	static const struct { const char *field; } kReadOnly[] =
	{
		{ "x" }, { "y" }, { "z" }, { "velx" }, { "vely" }, { "velz" }, { "momx" }, { "momy" }, { "momz" },
		{ "radius" }, { "defthreshold" }, { "damage" }, { "waterlevel" }, { "tid" }, { "tidtohate" },
	};
	// [Doruk-Aksoy] UZDoom's writable members, each with the command that carries it to clients here.
	static const struct { const char *field; FieldSend send; } kWritable[] =
	{
		{ "speed", kSendSpeed }, { "friction", kSendFriction }, { "maxstepheight", kSendMaxStepHeight },
		{ "maxdropoffheight", kSendMaxDropOffHeight }, { "thrubits", kSendThruBits }, { "health", kSendHealth },
		{ "special", kSendSpecial }, { "args", kSendArgs }, { "tics", kSendTics }, { "reactiontime", kSendReactionTime },
		{ "gravity", kSendGravity }, { "floorclip", kSendFloorClip }, { "height", kSendHeight },
		{ "ceilingz", kSendNone }, { "floorz", kSendNone }, { "mass", kSendNone }, { "score", kSendNone },
		{ "accuracy", kSendNone }, { "stamina", kSendNone }, { "meleerange", kSendNone }, { "threshold", kSendNone },
		{ "floatspeed", kSendNone }, { "bouncefactor", kSendBounceFactor }, { "wallbouncefactor", kSendWallBounceFactor },
		{ "bouncecount", kSendNone }, { "damagefactor", kSendNone }, { "damagemultiply", kSendNone },
		{ "projectilepassheight", kSendNone }, { "painthreshold", kSendNone }, { "meleethreshold", kSendNone },
		{ "maxtargetrange", kSendNone }, { "designatedteam", kSendNone }, { "lastpush", kSendNone },
		{ "lastbump", kSendNone }, { "weaponspecial", kSendNone }, { "starthealth", kSendNone },
		{ "poisondamage", kSendNone }, { "poisonduration", kSendNone }, { "poisonperiod", kSendNone },
		{ "skillrespawncount", kSendNone }, { "ripperlevel", kSendNone }, { "riplevelmin", kSendNone },
		{ "riplevelmax", kSendNone },
	};
	if (FindNamed(kReadOnly, field) != nullptr)
		return FieldWrite{ kFieldReadOnly, kSendNone };
	const auto *row = FindNamed(kWritable, field);
	return row != nullptr ? FieldWrite{ kFieldWritable, row->send } : FieldWrite{ kFieldNotAssignable, kSendNone };
}

NativeField ComputeNativeField(const char *field)
{
	static const struct { const char *field; NativeField which; } kFields[] =
	{
		{ "angle", kNativeFieldAngle }, { "pitch", kNativeFieldPitch }, { "roll", kNativeFieldRoll },
		{ "alpha", kNativeFieldAlpha }, { "scalex", kNativeFieldScaleX }, { "scaley", kNativeFieldScaleY },
	};
	const auto *row = FindNamed(kFields, field);
	return row != nullptr ? row->which : kNativeFieldNone;
}

double ComputeSignedDegrees(double degrees)
{
	return degrees >= 180 ? degrees - 360 : degrees;
}


bool ComputeCallReturnsState(const char *action, bool takesState)
{
	// [Doruk-Aksoy] UZDoom's actions that take a state but return void or bool, setting the state themselves (actor.zs, mbf21.zs, id24calamityblade.zs).
	static const struct { const char *field; } kActsOnState[] =
	{
		{ "A_Chase" }, { "A_CheckAmmo" }, { "A_CheckForResurrection" }, { "A_CountdownArg" }, { "A_GunFlash" },
		{ "A_GunFlashTo" }, { "A_LookEx" }, { "A_Overlay" }, { "A_ReFire" }, { "A_RefireTo" }, { "MBF21_CheckAmmo" },
		{ "MBF21_GunFlashTo" }, { "MBF21_HealChase" }, { "MBF21_JumpIfFlagsSet" }, { "MBF21_JumpIfHealthBelow" },
		{ "MBF21_JumpIfTargetCloser" }, { "MBF21_JumpIfTargetInSight" }, { "MBF21_JumpIfTracerCloser" },
		{ "MBF21_JumpIfTracerInSight" }, { "MBF21_RefireTo" }, { "MBF21_WeaponJump" }, { "A_fua_Chase" },
	};
	return takesState && FindNamed(kActsOnState, action) == nullptr;
}

void ComputeNotePendingWrite(std::vector<PendingWrite> &list, const void *actor, const void *address, bool isFixed, FieldSend send, int64_t before)
{
	for (const PendingWrite &w : list)
	{
		if (w.address == address)
			return;
	}
	list.push_back(PendingWrite{ actor, address, isFixed, send, before, before, false });
}

std::vector<std::pair<const void *, FieldSend>> ComputeChangedSends(const std::vector<PendingWrite> &list)
{
	std::vector<std::pair<const void *, FieldSend>> sends;
	for (const PendingWrite &w : list)
	{
		const std::pair<const void *, FieldSend> send(w.actor, w.send);
		if (!w.gone && w.after != w.before && w.send != kSendNone && std::find(sends.begin(), sends.end(), send) == sends.end())
			sends.push_back(send);
	}
	return sends;
}

}} // namespace zx::decorateblocks
