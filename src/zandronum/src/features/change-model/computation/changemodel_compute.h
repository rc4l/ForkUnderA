// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] uzdoom@5abadd3aab, 98e6330eaa, 69ee1eb0a2, b55ffdbfd3 (ChangeModelNative, SetModelFlag, CalcModelOverrides, getFlags): what A_ChangeModel and the model flag actions keep for one actor, as plain values.
#ifndef ZX_CHANGEMODEL_COMPUTE_H
#define ZX_CHANGEMODEL_COMPUTE_H

#include <string>
#include <vector>

namespace zx { namespace changemodel {

// [Doruk-Aksoy] UZDoom's CMDL_ flags.
enum ChangeModelFlags
{
	kCmdlWeaponToPlayer = 1,
	kCmdlHideModel = 2,
	kCmdlUseSurfaceSkin = 4,
};

// [Doruk-Aksoy] Our MODELDEF frame's slots and an MD3's surfaces, past which a change is refused rather than grown without bound.
enum Limits
{
	kMaxSlots = 4,
	kMaxSurfaces = 32,
};

// [Doruk-Aksoy] What a slot draws: the frame's own model, none (CMDL_HIDEMODEL), or the one the slot names.
enum SlotState
{
	kSlotKeep = -1,
	kSlotHidden = -2,
	kSlotModel = 0,
};

// [Doruk-Aksoy] A model or skin file by its folder (empty, or ending in a slash) and name; no name keeps the frame's own.
struct FileRef
{
	std::string path, name;
};

// [Doruk-Aksoy] One model slot: what it draws, the slot whose frame number it shows (-1 its own), and its surfaces' skins.
struct Slot
{
	int state = kSlotKeep;
	FileRef model;
	int generator = -1;
	std::vector<FileRef> surfaceSkins;
};

// [Doruk-Aksoy] Everything an actor overrides: the class whose MODELDEF frames it uses, its slots, their skins, and UZDoom's MDL_ bits set and cleared.
struct ModelSpec
{
	std::string modelDef;
	std::vector<Slot> slots;
	std::vector<FileRef> skins;
	bool overrideFlags = false;
	unsigned flagsSet = 0, flagsClear = 0;
};

// [Doruk-Aksoy] A_ChangeModel's arguments that change the spec, its animation ones left out with IQM.
struct ChangeArgs
{
	std::string modelDef;
	int modelIndex = 0;
	std::string modelPath, model;
	int skinIndex = 0;
	std::string skinPath, skin;
	int flags = 0;
	int generator = -1;
};

// [Doruk-Aksoy] The folder a name is looked up under: empty, or with a slash added, as UZDoom adds one.
std::string ComputeModelPath(const std::string &path);

// [Doruk-Aksoy] What A_ChangeModel does to spec, given whether its named model and skin load; false, with spec unchanged, for an index past kMaxSlots or kMaxSurfaces or a name holding a tab or line break.
bool ComputeChangeModel(ModelSpec &spec, const ChangeArgs &args, bool modelFound, bool skinFound);

// [Doruk-Aksoy] SetModelFlag, ClearModelFlag and ResetModelFlags on UZDoom's MDL_ bits; a zero flag changes nothing.
void ComputeSetModelFlag(ModelSpec &spec, unsigned flag);
void ComputeClearModelFlag(ModelSpec &spec, unsigned flag);
void ComputeResetModelFlags(ModelSpec &spec);

// [Doruk-Aksoy] Whether spec overrides nothing, so the actor needs none (UZDoom's CleanupModelData).
bool ComputeSpecEmpty(const ModelSpec &spec);

// [Doruk-Aksoy] The spec as one line-based text, which saves keep and the server sends, and the reader for it, false on anything malformed or past the limits.
std::string ComputeSpecText(const ModelSpec &spec);
bool ComputeSpecRead(const std::string &text, ModelSpec &spec);

// [Doruk-Aksoy] Our MODELDEF flag bits as UZDoom's MDL_ bits and back; bits UZDoom lacks (ALIGNANGLE, ALIGNPITCH, ROLLAGAINSTANGLE, FlatSurface) are kept from ours, and UZDoom's we lack are dropped.
unsigned ComputeUzdoomModelFlags(unsigned ours);
unsigned ComputeOurModelFlags(unsigned uzdoom, unsigned oursKept);

// [Doruk-Aksoy] A frame's flags under spec: UZDoom's (flags | set) & ~clear while the override is on, else the frame's own.
unsigned ComputeEffectiveModelFlags(unsigned ours, const ModelSpec &spec);

// [Doruk-Aksoy] A model frame's slots as the renderer reads them, its pointers opaque here.
struct FrameView
{
	const void *model[kMaxSlots];
	const void *skin[kMaxSlots];
	const void *surface[kMaxSlots][kMaxSurfaces];
	int frame[kMaxSlots];
	unsigned flags;
};

// [Doruk-Aksoy] The spec's files as loaded, null where the spec names none or a file was not found, so the frame's own is kept.
struct ResolvedSpec
{
	const void *model[kMaxSlots];
	const void *skin[kMaxSlots];
	const void *surface[kMaxSlots][kMaxSurfaces];
};

// [Doruk-Aksoy] UZDoom's CalcModelOverrides on one frame: each slot's model hidden, replaced or kept, its frame number taken from its generator's slot, its skins replaced where the spec loaded one.
void ComputeOverrideFrame(const FrameView &base, const ModelSpec &spec, const ResolvedSpec &resolved, FrameView &out);

}} // namespace zx::changemodel

#endif // ZX_CHANGEMODEL_COMPUTE_H
