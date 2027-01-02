// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/change-model/changemodel.h"
#include "features/handoff/gamethread.h"
#include "features/models/models.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/ghostactor.h"	// [Kaori-Chani] SetMirrorModelBlends

#include "actor.h"
#include "c_dispatch.h"
#include "d_player.h"
#include "farchive.h"
#include "info.h"
#include "network.h"
#include "networkshared.h"
#include "w_wad.h"

#include <cstddef>
#include <cstring>
#include <string>
#include <unordered_map>

namespace zx { namespace changemodel {

struct ModelOverride
{
	ModelSpec spec;
	std::string text;
	const PClass *frameClass;
	// [Doruk-Aksoy] Each MODELDEF frame of the frame class, by its own address, as the spec draws it.
	std::unordered_map<const FSpriteModelFrame *, FSpriteModelFrame> frames;
};

namespace {

// [Doruk-Aksoy] Overrides by text and frame class, and whether a model or skin file loads, by kind and full name; only a tic or the main thread standing in for one touches them, so never two threads at once.
std::unordered_map<std::string, const ModelOverride *> g_store;
std::unordered_map<std::string, bool> g_found;
unsigned g_generation = 0;
bool g_haveGeneration = false;

// [Doruk-Aksoy] Every override and answer goes with the models they point at, the old overrides kept for a frame still holding one.
void FollowModels()
{
	const unsigned gen = ModelsGeneration();
	if (g_haveGeneration && gen == g_generation) return;
	g_haveGeneration = true;
	g_generation = gen;
	g_store.clear();
	g_found.clear();
}

// [Doruk-Aksoy] Whether this machine changes the actor itself: offline, the server, or a client for an actor of its own.
bool ChangesHere(const AActor *actor)
{
	return !NETWORK_InClientModeAndActorNotClientHandled(actor);
}

FTexture *SkinOf(const FileRef &ref)
{
	return ref.name.empty() ? NULL : LoadSkin(ref.path.c_str(), ref.name.c_str());
}

// [Doruk-Aksoy] A model file is found when its lump is there, as FindModel first asks, so a server with no models answers as a client does; a skin when LoadSkin finds a texture.
bool Found(char kind, const std::string &path, const std::string &name)
{
	if (name.empty()) return false;
	FollowModels();
	const std::string full = ComputeModelPath(path) + name;
	const std::string key = kind + full;
	auto it = g_found.find(key);
	if (it != g_found.end()) return it->second;
	bool found = false;
	zx::handoff::AskMainFor([&] {
		found = kind == 'M' ? Wads.CheckNumForFullName(full.c_str()) >= 0 : LoadSkin(ComputeModelPath(path).c_str(), name.c_str()) != NULL;
	});
	if (kind == 'M' && !found) Printf("A_ChangeModel: model '%s' not found\n", full.c_str());
	g_found.emplace(key, found);
	return found;
}

FrameView ViewOf(const FSpriteModelFrame &smf)
{
	FrameView v;
	for (int i = 0; i < kMaxSlots; i++)
	{
		v.model[i] = smf.models[i];
		v.skin[i] = smf.skins[i];
		for (int s = 0; s < kMaxSurfaces; s++) v.surface[i][s] = smf.surfaceskins[i][s];
		v.frame[i] = smf.modelframes[i];
	}
	v.flags = smf.flags;
	return v;
}

// [Doruk-Aksoy] Writes a view back into a frame copy, its pointers the models and textures the view was made of.
void PutView(const FrameView &v, FSpriteModelFrame &smf)
{
	for (int i = 0; i < kMaxSlots; i++)
	{
		smf.models[i] = static_cast<FModel *>(const_cast<void *>(v.model[i]));
		smf.skins[i] = static_cast<FTexture *>(const_cast<void *>(v.skin[i]));
		for (int s = 0; s < kMaxSurfaces; s++) smf.surfaceskins[i][s] = static_cast<FTexture *>(const_cast<void *>(v.surface[i][s]));
		smf.modelframes[i] = v.frame[i];
	}
	smf.flags = v.flags;
}

// [Doruk-Aksoy] Loads the spec's files and rebuilds each MODELDEF frame of the frame class under it, on the main thread, which alone loads models and textures.
void Build(ModelOverride &ov)
{
	ResolvedSpec resolved;
	memset(&resolved, 0, sizeof(resolved));
	for (size_t i = 0; i < ov.spec.slots.size(); i++)
	{
		const Slot &slot = ov.spec.slots[i];
		if (slot.state == kSlotModel) resolved.model[i] = FindModel(slot.model.path.c_str(), slot.model.name.c_str());
		for (size_t s = 0; s < slot.surfaceSkins.size(); s++) resolved.surface[i][s] = SkinOf(slot.surfaceSkins[s]);
	}
	for (size_t i = 0; i < ov.spec.skins.size(); i++) resolved.skin[i] = SkinOf(ov.spec.skins[i]);

	TArray<FSpriteModelFrame *> frames;
	gl_ModelFramesOf(ov.frameClass, frames);
	for (unsigned i = 0; i < frames.Size(); i++)
	{
		FrameView out;
		ComputeOverrideFrame(ViewOf(*frames[i]), ov.spec, resolved, out);
		FSpriteModelFrame copy = *frames[i];
		PutView(out, copy);
		ov.frames.emplace(frames[i], copy);
	}
}

// [Doruk-Aksoy] The one override for a spec on an actor of actorClass, made the first time; none for an empty spec.
const ModelOverride *Intern(const ModelSpec &spec, const PClass *actorClass)
{
	if (ComputeSpecEmpty(spec)) return nullptr;
	FollowModels();
	const PClass *frameClass = spec.modelDef.empty() ? NULL : PClass::FindClass(spec.modelDef.c_str());
	if (frameClass == NULL) frameClass = actorClass;
	const std::string text = ComputeSpecText(spec);
	const std::string key = text + frameClass->TypeName.GetChars();
	auto it = g_store.find(key);
	if (it != g_store.end()) return it->second;
	ModelOverride *ov = new ModelOverride;
	ov->spec = spec;
	ov->text = text;
	ov->frameClass = frameClass;
	// [Doruk-Aksoy] A dedicated server draws nothing, so it keeps the spec alone.
	if (!zx::net::IsServer()) zx::handoff::AskMainFor([&] { Build(*ov); });
	g_store.emplace(key, ov);
	return ov;
}

const ModelOverride *OverrideOf(const AActor *actor)
{
	return actor->Ext().ChangedModels;
}

ModelSpec SpecOf(const AActor *actor)
{
	const ModelOverride *ov = OverrideOf(actor);
	return ov != nullptr ? ov->spec : ModelSpec();
}

// [Doruk-Aksoy] Sends the actor's overrides from a server, unless the text is past what a packet's string carries.
void Send(AActor *actor, int client)
{
	if (!zx::net::IsServer() || (actor->NetworkFlags & NETFL_CLIENTSIDEONLY)) return;
	const char *text = SpecText(actor);
	if (strlen(text) >= MAX_NETWORK_STRING)
	{
		Printf("A_ChangeModel: %s's models are too long to send\n", actor->GetClass()->TypeName.GetChars());
		return;
	}
	zx::netreplication::SendModelData(actor, text, client);
}

// [Doruk-Aksoy] Gives the actor the spec's override, and sends it from a server, unless it already has that one.
void Apply(AActor *actor, const ModelSpec &spec)
{
	const ModelOverride *ov = Intern(spec, actor->GetClass());
	if (ov == OverrideOf(actor)) return;
	actor->SetExt(&ZxActorExt::ChangedModels, ov);
	Send(actor, -1);
}

// [Doruk-Aksoy] Runs one edit of the actor's spec where this machine changes it.
template <class F> void Edit(AActor *mobj, F &&edit)
{
	if (mobj == NULL || !ChangesHere(mobj)) return;
	ModelSpec spec = SpecOf(mobj);
	if (!edit(spec)) return;
	Apply(mobj, spec);
}

} // namespace

void Change(AActor *mobj, const ChangeArgs &args)
{
	if (mobj == NULL) return;
	if (!args.modelDef.empty())
	{
		const PClass *def = PClass::FindClass(args.modelDef.c_str());
		if (def == NULL || !def->IsDescendantOf(RUNTIME_CLASS(AActor)))
		{
			Printf("Attempt to pass invalid modeldef name %s in %s.\n", args.modelDef.c_str(), mobj->GetClass()->TypeName.GetChars());
			return;
		}
	}
	Edit(mobj, [&](ModelSpec &spec) {
		const bool modelFound = !(args.flags & kCmdlHideModel) && Found('M', args.modelPath, args.model);
		if (ComputeChangeModel(spec, args, modelFound, Found('S', args.skinPath, args.skin))) return true;
		Printf("A_ChangeModel on %s refused: an index past %d models or %d surfaces, or a name holding a tab\n", mobj->GetClass()->TypeName.GetChars(), int(kMaxSlots), int(kMaxSurfaces));
		return false;
	});
}

void SetFlag(AActor *mobj, unsigned flag)
{
	Edit(mobj, [&](ModelSpec &spec) { ComputeSetModelFlag(spec, flag); return true; });
}

void ClearFlag(AActor *mobj, unsigned flag)
{
	Edit(mobj, [&](ModelSpec &spec) { ComputeClearModelFlag(spec, flag); return true; });
}

void ResetFlags(AActor *mobj)
{
	Edit(mobj, [](ModelSpec &spec) { ComputeResetModelFlags(spec); return true; });
}

const FSpriteModelFrame *FindFrame(const ModelOverride *ov, const PClass *ti, int sprite, int frame, bool dropped)
{
	if (ov == nullptr) return gl_FindModelFrame(ti, sprite, frame, dropped);
	const FSpriteModelFrame *base = gl_FindModelFrame(ov->frameClass, sprite, frame, dropped);
	auto it = ov->frames.find(base);
	return it != ov->frames.end() ? &it->second : base;
}

// [Kaori-Chani] Whether an actor's model moves with its state's tics, by NextModelFrame's rules
// less the moment's own, so a mirror whose does is never at rest.
static bool ModelBlends(const AActor *actor)
{
	const FState *const state = actor->state;
	FState *next = state != nullptr ? state->GetNextState() : nullptr;
	if (next == nullptr || next == state) return false;
	const ModelOverride *const models = OverrideOf(actor);
	const PClass *const type = actor->GetClass();
	const FSpriteModelFrame *const now = FindFrame(models, type, actor->sprite, actor->frame,
		!!(actor->flags & MF_DROPPED));
	if (now == nullptr || (now->flags & MDL_NOINTERPOLATION)) return false;
	if ((now->flags & MDL_INTERPOLATEDOUBLEDFRAMES) && state->sprite == next->sprite
		&& state->Frame == next->Frame)
		next = next->GetNextState();
	const FSpriteModelFrame *const then = next == nullptr ? nullptr
		: FindFrame(models, type, next->sprite, next->GetFrame(), false);
	for (int i = 0; then != nullptr && i < MAX_MODELS_PER_FRAME; i++)
		if (now->models[i] != nullptr && now->modelframes[i] != then->modelframes[i]
			&& now->models[i]->Interpolates())
			return true;
	return false;
}
static const bool s_modelBlends = (netsnapshot::SetMirrorModelBlends(&ModelBlends), true);

const PClass *FrameClassOf(const ModelOverride *ov, const PClass *ti)
{
	return ov != nullptr ? ov->frameClass : ti;
}

const char *SpecText(const AActor *actor)
{
	const ModelOverride *ov = OverrideOf(actor);
	return ov != nullptr ? ov->text.c_str() : "";
}

void TakeFromServer(AActor *actor, const char *text)
{
	ModelSpec spec;
	if (actor == NULL || (text[0] != 0 && !ComputeSpecRead(text, spec))) return;
	actor->SetExt(&ZxActorExt::ChangedModels, Intern(spec, actor->GetClass()));
}

void SendTo(AActor *actor, unsigned client)
{
	if (OverrideOf(actor) != nullptr) Send(actor, int(client));
}

void Serialize(FArchive &arc, AActor *actor)
{
	FString text = SpecText(actor);
	arc << text;
	ModelSpec spec;
	if (arc.IsLoading() && ComputeSpecRead(text.GetChars(), spec))
		actor->SetExt(&ZxActorExt::ChangedModels, Intern(spec, actor->GetClass()));
}

} }
