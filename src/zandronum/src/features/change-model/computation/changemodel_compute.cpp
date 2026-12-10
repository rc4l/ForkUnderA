// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "changemodel_compute.h"

#include <climits>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>

namespace zx { namespace changemodel {

namespace {

// [Doruk-Aksoy] Our MODELDEF flag bits (features/models/models.h), named here since this unit links no engine header.
enum OurFlags : unsigned
{
	kOurIgnoreTranslation = 1,
	kOurPitchFromMomentum = 2,
	kOurRotating = 4,
	kOurInterpolateDoubledFrames = 8,
	kOurNoInterpolation = 16,
	kOurInheritActorPitch = 32,
	kOurInheritActorRoll = 64,
	kOurAlignAngle = 128,
	kOurAlignPitch = 256,
	kOurRollAgainstAngle = 512,
	kOurDontCullBackfaces = 1024,
	kOurForceCullBackfaces = 2048,
	kOurFlatSurface = 4096,
	kOurNoPerPixelLighting = 8192,
	kOurUseActorPitch = 16384,
};

// [Doruk-Aksoy] UZDoom's MDL_ bits that have one of ours.
enum UzdoomFlags : unsigned
{
	kUzIgnoreTranslation = 1u << 0,
	kUzPitchFromMomentum = 1u << 1,
	kUzRotating = 1u << 2,
	kUzInterpolateDoubledFrames = 1u << 3,
	kUzNoInterpolation = 1u << 4,
	kUzUseActorPitch = 1u << 5,
	kUzUseActorRoll = 1u << 6,
	kUzBadRotation = 1u << 7,
	kUzDontCullBackfaces = 1u << 8,
	kUzNoPerPixelLighting = 1u << 10,
	kUzForceCullBackfaces = 1u << 14,
};

struct FlagPair
{
	unsigned ours, uzdoom;
};

const FlagPair kFlagPairs[] = {
	{ kOurIgnoreTranslation, kUzIgnoreTranslation },
	{ kOurPitchFromMomentum, kUzPitchFromMomentum },
	{ kOurRotating, kUzRotating },
	{ kOurInterpolateDoubledFrames, kUzInterpolateDoubledFrames },
	{ kOurNoInterpolation, kUzNoInterpolation },
	{ kOurInheritActorPitch, kUzUseActorPitch | kUzBadRotation },
	{ kOurInheritActorRoll, kUzUseActorRoll },
	{ kOurDontCullBackfaces, kUzDontCullBackfaces },
	{ kOurForceCullBackfaces, kUzForceCullBackfaces },
	{ kOurNoPerPixelLighting, kUzNoPerPixelLighting },
	{ kOurUseActorPitch, kUzUseActorPitch },
};

const unsigned kOursOnly = kOurAlignAngle | kOurAlignPitch | kOurRollAgainstAngle | kOurFlatSurface;

const char kHeader[] = "ZXMDL1";

bool HasBreak(const std::string &s)
{
	return s.find_first_of("\t\n") != std::string::npos;
}

std::vector<std::string> Split(const std::string &s, char sep)
{
	std::vector<std::string> parts;
	std::size_t start = 0;
	for (;;)
	{
		const std::size_t at = s.find(sep, start);
		if (at == std::string::npos)
		{
			parts.push_back(s.substr(start));
			return parts;
		}
		parts.push_back(s.substr(start, at - start));
		start = at + 1;
	}
}

bool ReadNumber(const std::string &s, long long lo, long long hi, long long &v)
{
	if (s.empty())
		return false;
	char *end = nullptr;
	v = std::strtoll(s.c_str(), &end, 10);
	return end == s.c_str() + s.size() && v >= lo && v <= hi;
}

void AddRef(std::string &t, const FileRef &ref)
{
	t += '\t';
	t += ref.path;
	t += '\t';
	t += ref.name;
}

} // namespace

std::string ComputeModelPath(const std::string &path)
{
	if (path.empty() || path.back() == '/')
		return path;
	return path + '/';
}

bool ComputeChangeModel(ModelSpec &spec, const ChangeArgs &args, bool modelFound, bool skinFound)
{
	const unsigned modelIndex = args.modelIndex < 0 ? 0u : unsigned(args.modelIndex);
	const unsigned skinIndex = args.skinIndex < 0 ? 0u : unsigned(args.skinIndex);
	const bool surface = (args.flags & kCmdlUseSurfaceSkin) != 0;
	if (modelIndex >= kMaxSlots || skinIndex >= unsigned(surface ? kMaxSurfaces : kMaxSlots))
		return false;
	if (HasBreak(args.modelDef) || HasBreak(args.modelPath) || HasBreak(args.model) || HasBreak(args.skinPath) || HasBreak(args.skin))
		return false;

	const int state = (args.flags & kCmdlHideModel) ? kSlotHidden : (!args.model.empty() && modelFound) ? kSlotModel : kSlotKeep;
	FileRef modelRef, skinRef;
	if (state == kSlotModel)
		modelRef = FileRef { ComputeModelPath(args.modelPath), args.model };
	if (!args.skin.empty() && skinFound)
		skinRef = FileRef { ComputeModelPath(args.skinPath), args.skin };

	spec.modelDef = args.modelDef;
	if (spec.slots.size() < modelIndex)
		spec.slots.resize(modelIndex);
	if (spec.slots.size() == modelIndex)
	{
		Slot slot;
		slot.state = state;
		slot.model = modelRef;
		slot.generator = args.generator;
		if (surface)
		{
			slot.surfaceSkins.resize(skinIndex);
			slot.surfaceSkins.push_back(skinRef);
		}
		spec.slots.push_back(slot);
	}
	else
	{
		Slot &slot = spec.slots[modelIndex];
		if (surface)
		{
			if (slot.surfaceSkins.size() <= skinIndex)
				slot.surfaceSkins.resize(skinIndex + 1);
			slot.surfaceSkins[skinIndex] = skinRef;
		}
		if (state != kSlotKeep)
		{
			slot.state = state;
			slot.model = modelRef;
		}
		if (args.generator != -1)
			slot.generator = args.generator;
	}

	if (!surface)
	{
		if (spec.skins.size() <= skinIndex)
			spec.skins.resize(skinIndex + 1);
		spec.skins[skinIndex] = skinRef;
	}
	return true;
}

void ComputeSetModelFlag(ModelSpec &spec, unsigned flag)
{
	if (flag == 0)
		return;
	spec.overrideFlags = true;
	spec.flagsSet |= flag;
	spec.flagsClear &= ~flag;
}

void ComputeClearModelFlag(ModelSpec &spec, unsigned flag)
{
	if (flag == 0)
		return;
	spec.overrideFlags = true;
	spec.flagsClear |= flag;
	spec.flagsSet &= ~flag;
}

void ComputeResetModelFlags(ModelSpec &spec)
{
	spec.overrideFlags = false;
	spec.flagsSet = 0;
	spec.flagsClear = 0;
}

bool ComputeSpecEmpty(const ModelSpec &spec)
{
	return spec.modelDef.empty() && spec.slots.empty() && spec.skins.empty() && !spec.overrideFlags;
}

std::string ComputeSpecText(const ModelSpec &spec)
{
	std::string t = kHeader;
	t += "\nD\t" + spec.modelDef;
	t += "\nF\t" + std::to_string(spec.overrideFlags ? 1 : 0) + '\t' + std::to_string(spec.flagsSet) + '\t' + std::to_string(spec.flagsClear) + '\n';
	for (const Slot &slot : spec.slots)
	{
		t += "S\t" + std::to_string(slot.state) + '\t' + std::to_string(slot.generator);
		AddRef(t, slot.model);
		t += '\t' + std::to_string(slot.surfaceSkins.size());
		for (const FileRef &skin : slot.surfaceSkins)
			AddRef(t, skin);
		t += '\n';
	}
	for (const FileRef &skin : spec.skins)
	{
		t += 'K';
		AddRef(t, skin);
		t += '\n';
	}
	return t;
}

bool ComputeSpecRead(const std::string &text, ModelSpec &out)
{
	std::vector<std::string> lines = Split(text, '\n');
	if (lines.size() < 4 || lines[0] != kHeader || !lines.back().empty())
		return false;
	lines.pop_back();

	ModelSpec spec;
	std::vector<std::string> f = Split(lines[1], '\t');
	if (f.size() != 2 || f[0] != "D")
		return false;
	spec.modelDef = f[1];

	f = Split(lines[2], '\t');
	long long on = 0, set = 0, clear = 0;
	if (f.size() != 4 || f[0] != "F" || !ReadNumber(f[1], 0, 1, on) || !ReadNumber(f[2], 0, UINT_MAX, set) || !ReadNumber(f[3], 0, UINT_MAX, clear))
		return false;
	spec.overrideFlags = on != 0;
	spec.flagsSet = unsigned(set);
	spec.flagsClear = unsigned(clear);

	for (std::size_t i = 3; i < lines.size(); i++)
	{
		f = Split(lines[i], '\t');
		long long state = 0, generator = 0, count = 0;
		if (f[0] == "S" && spec.skins.empty())
		{
			if (f.size() < 6 || spec.slots.size() >= kMaxSlots || !ReadNumber(f[1], kSlotHidden, kSlotModel, state)
				|| !ReadNumber(f[2], -1, INT_MAX, generator) || !ReadNumber(f[5], 0, kMaxSurfaces, count) || f.size() != 6 + 2 * std::size_t(count))
				return false;
			Slot slot;
			slot.state = int(state);
			slot.generator = int(generator);
			slot.model = FileRef { f[3], f[4] };
			for (std::size_t k = 0; k < std::size_t(count); k++)
				slot.surfaceSkins.push_back(FileRef { f[6 + 2 * k], f[7 + 2 * k] });
			spec.slots.push_back(slot);
		}
		else if (f[0] == "K" && f.size() == 3 && spec.skins.size() < kMaxSlots)
			spec.skins.push_back(FileRef { f[1], f[2] });
		else
			return false;
	}
	out = spec;
	return true;
}

unsigned ComputeUzdoomModelFlags(unsigned ours)
{
	unsigned uzdoom = 0;
	for (const FlagPair &pair : kFlagPairs)
	{
		if (ours & pair.ours)
			uzdoom |= pair.uzdoom;
	}
	return uzdoom;
}

unsigned ComputeOurModelFlags(unsigned uzdoom, unsigned oursKept)
{
	unsigned ours = oursKept & kOursOnly;
	for (const FlagPair &pair : kFlagPairs)
	{
		if ((uzdoom & pair.uzdoom) == pair.uzdoom)
			ours |= pair.ours;
	}
	// [Doruk-Aksoy] USEACTORPITCH with BADROTATION is our INHERITACTORPITCH, not that and USEACTORPITCH both.
	if (ours & kOurInheritActorPitch)
		ours &= ~unsigned(kOurUseActorPitch);
	return ours;
}

unsigned ComputeEffectiveModelFlags(unsigned ours, const ModelSpec &spec)
{
	if (!spec.overrideFlags)
		return ours;
	return ComputeOurModelFlags((ComputeUzdoomModelFlags(ours) | spec.flagsSet) & ~spec.flagsClear, ours);
}

void ComputeOverrideFrame(const FrameView &base, const ModelSpec &spec, const ResolvedSpec &resolved, FrameView &out)
{
	out = base;
	for (int i = 0; i < kMaxSlots; i++)
	{
		const Slot *slot = std::size_t(i) < spec.slots.size() ? &spec.slots[i] : nullptr;
		if (slot && slot->state == kSlotHidden)
			out.model[i] = nullptr;
		else if (resolved.model[i])
			out.model[i] = resolved.model[i];

		if (slot && slot->generator >= 0 && slot->generator < kMaxSlots && base.frame[slot->generator] >= 0)
			out.frame[i] = base.frame[slot->generator];

		if (resolved.skin[i])
			out.skin[i] = resolved.skin[i];

		for (int s = 0; s < kMaxSurfaces; s++)
		{
			if (resolved.surface[i][s])
				out.surface[i][s] = resolved.surface[i][s];
		}
	}
	out.flags = ComputeEffectiveModelFlags(base.flags, spec);
}

}} // namespace zx::changemodel
