// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-blocks/computation/blocks_compute.h"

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
		{ "speed", "A_SetSpeed" }, { "args", "A_SetArg" }, { "health", "A_SetHealth" }, { "special", "A_SetSpecial" },
		{ "x", "A_Warp" }, { "y", "A_Warp" }, { "z", "A_Warp" },
		{ "velx", "A_ChangeVelocity" }, { "vely", "A_ChangeVelocity" }, { "velz", "A_ChangeVelocity" },
		{ "momx", "A_ChangeVelocity" }, { "momy", "A_ChangeVelocity" }, { "momz", "A_ChangeVelocity" },
		{ "floatspeed", "A_SetFloatSpeed" },
		{ "gravity", "A_SetGravity" }, { "painthreshold", "A_SetPainThreshold" }, { "mass", "A_SetMass" },
		{ "tics", "A_SetTics" }, { "floorclip", "A_SetFloorClip" }, { "threshold", "A_SetChaseThreshold" },
		{ "defthreshold", "A_SetChaseThreshold" }, { "height", "A_SetSize" }, { "radius", "A_SetSize" },
	};
	const auto *hint = FindNamed(kHints, field);
	return hint != nullptr ? hint->action : nullptr;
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
		{ "MBF21_JumpIfTracerInSight" }, { "MBF21_RefireTo" }, { "MBF21_WeaponJump" },
	};
	return takesState && FindNamed(kActsOnState, action) == nullptr;
}

}} // namespace zx::decorateblocks
