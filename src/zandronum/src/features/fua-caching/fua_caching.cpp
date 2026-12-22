//-----------------------------------------------------------------------------
//
// [ForkUnderA] cl_fua_caching -- level-load asset precache (see fua_caching.h)
//
// The spawn closure works off a fact of this DECORATE dialect: a literal
// class argument like A_SpawnItemEx("FooDebris") is constant-folded into an
// FxConstant holding the resolved PClass at parse time (FxClassTypeCast::
// Resolve), and sound literals fold the same way. So the closure never runs
// the expression evaluator against a live actor -- it only reads constants
// out of the global StateParams table, keyed by the class that owns each
// state. Arguments computed at run time can't be resolved here and simply
// stay lazy-loaded, which is the stock behavior.
//
//-----------------------------------------------------------------------------

#include "doomtype.h"
#include "doomstat.h"
#include "templates.h"
#include "actor.h"
#include "info.h"
#include "dthinker.h"
#include "g_level.h"
#include "r_state.h"
#include "s_sound.h"
#include "c_cvars.h"
#include "c_console.h"
#include "thingdef/thingdef.h"
#include "thingdef/thingdef_exp.h"
#include "features/fua-caching/fua_caching.h"
#include "decallib.h"
#include "textures/textures.h"
#include "features/fua-caching/computation/animmarks_compute.h"
#include "features/fua-caching/computation/spritetier_compute.h"
#include "p_terrain.h"   // [rc4l] Splashes
#include "p_acs.h"   // [Doruk-Aksoy] the level's ACS modules, whose strings name classes and sounds
#include "features/fua-caching/computation/acsnames_compute.h"
#include <vector>

CVAR (Int, cl_fua_caching, 2, CVAR_ARCHIVE)
// [Doruk-Aksoy] How many megabytes of textures a level load makes ahead: 0 picks from the graphics card's memory, -1 makes every marked one.
CVAR (Int, cl_fua_caching_budget, 0, CVAR_ARCHIVE)
// [Doruk-Aksoy] Dev A/B switch for what the level's ACS strings name: 0 nothing, 1 their sounds, 2 their sounds and their classes joining the closure.
CVAR (Int, fua_caching_acs_names, 1, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

// [Doruk-Aksoy] The tier marks sit beside FTextureManager's own hit bits, which GetHitlist stamps them with.
static_assert (zx::caching::kHitSprite == FTextureManager::HIT_Sprite
	&& ((zx::caching::kHitReach | zx::caching::kHitHeld) & (FTextureManager::HIT_Columnmode | FTextureManager::HIT_Flat)) == 0
	&& (zx::caching::kHitReach & zx::caching::kHitHeld) == 0, "spritetier hit bits must match FTextureManager's");

// Backstop against pathological mods whose spawn graph reaches everything;
// what is cut off just stays lazy-loaded.
static const unsigned int FUA_CACHING_MAX_CLASSES = 4096;



int FUA_CachingMode ()
{
	return clamp<int> (cl_fua_caching, 0, 2);
}

int FUA_CachingBudgetMb ()
{
	return cl_fua_caching_budget;
}

//==========================================================================
//
// Constant class/sound references in DECORATE state parameters, grouped by
// the class that owns the states. StateParams is immutable once DECORATE
// has been parsed, so this is built once per process on first use.
//
//==========================================================================

struct FStateRefs
{
	TArray<const PClass *> classes;
	TArray<int> sounds;
};

static TMap<const PClass *, FStateRefs> g_stateRefs;
static bool g_stateRefsBuilt;

void FUA_CachingReset ()
{
	g_stateRefs.Clear();
	g_stateRefsBuilt = false;
}


static void BuildStateRefs ()
{
	for (unsigned int i = 0; i < StateParams.Size (); ++i)
	{
		FxExpression *x = StateParams.Get (i);
		if (x == NULL || !x->isConstant ())
			continue;
		const PClass *owner = StateParams.GetOwner (i);
		if (owner == NULL)
			continue;

		ExpVal val = x->EvalExpression (NULL);
		if (val.Type == VAL_Class)
		{
			const PClass *cls = val.GetClass ();
			if (cls != NULL)
				g_stateRefs[owner].classes.Push (cls);
		}
		else if (val.Type == VAL_Sound)
		{
			int id = val.GetSoundID ();
			if (id > 0)
				g_stateRefs[owner].sounds.Push (id);
		}
	}
	g_stateRefsBuilt = true;
}

//==========================================================================
//
// The cached-class set for the current level: classes of all spawned
// actors, MAPINFO PrecacheClasses, and (mode 2) the closure over constant
// spawn references, drop items, replacements and blood types.
//
//==========================================================================

static void AddClass (const PClass *cls, TArray<const PClass *> &open, TMap<const PClass *, BYTE> &seen, BYTE tier)
{
	if (cls == NULL || cls->ActorInfo == NULL)
		return;
	if (seen.CheckKey (cls) != NULL)
		return;
	seen[cls] = tier;
	open.Push (cls);
}

// [Doruk-Aksoy] tiers, when given, gets each class's spritetier_compute tier beside it.
// [Doruk-Aksoy] Each string of the level's ACS modules that could be a name, for the classes scripts give or spawn and the sounds they play by name.
template <class F> static void ForEachAcsName (F &&f)
{
	for (int m = 0; m < FBehavior::StaticModuleCount (); ++m)
	{
		const FBehavior *module = FBehavior::StaticGetModule (m);
		if (module == NULL)
			continue;
		for (DWORD i = 0;; ++i)
		{
			const char *s = module->LookupString (i);
			if (s == NULL)
				break;
			if (zx::caching::ComputeAcsNameCandidate (s))
				f (s);
		}
	}
}

static void CollectCachedClasses (TArray<const PClass *> &out, TArray<BYTE> *tiers = NULL)
{
	out.Clear ();
	if (tiers != NULL)
		tiers->Clear ();
	const int mode = FUA_CachingMode ();
	if (mode < 1)
		return;
	if (mode >= 2 && !g_stateRefsBuilt)
		BuildStateRefs ();

	TArray<const PClass *> open;
	TMap<const PClass *, BYTE> seen;

	// [Doruk-Aksoy] What the players carry, walked once all the level's own classes and their closure are, so a mod's arsenal comes after its monsters.
	TArray<const PClass *> held;
	{
		AActor *actor;
		TThinkerIterator<AActor> iterator;
		while ((actor = iterator.Next ()) != NULL)
		{
			if (actor->IsKindOf (RUNTIME_CLASS (AInventory)))
			{
				AActor *owner = static_cast<AInventory *> (actor)->Owner;
				if (owner != NULL && owner->player != NULL)
				{
					held.Push (actor->GetClass ());
					continue;
				}
			}
			AddClass (actor->GetClass (), open, seen, zx::caching::kTierPlaced);
		}
	}
	if (level.info != NULL)
	{
		for (unsigned int c = 0; c < level.info->PrecacheClasses.Size (); ++c)
			AddClass (PClass::FindClass (level.info->PrecacheClasses[c]), open, seen, zx::caching::kTierPlaced);
	}
	// [rc4l] TERRAIN's splashes, which a shot landing in lava or water spawns by no constant any state names.
	for (unsigned int t = 0; t < Splashes.Size (); ++t)
	{
		AddClass (Splashes[t].SmallSplash, open, seen, zx::caching::kTierPlaced);
		AddClass (Splashes[t].SplashBase, open, seen, zx::caching::kTierPlaced);
		AddClass (Splashes[t].SplashChunk, open, seen, zx::caching::kTierPlaced);
	}

	// [Doruk-Aksoy] Walked first in first out, so the level's own classes, then the nearest reached ones, then what only the players hold, come before the cap.
	unsigned int head = 0;
	bool heldAdded = false, scriptedAdded = false;
	for (; out.Size () < FUA_CACHING_MAX_CLASSES; ++head)
	{
		if (head == open.Size () && !heldAdded)
		{
			heldAdded = true;
			for (unsigned int h = 0; h < held.Size (); ++h)
				AddClass (held[h], open, seen, zx::caching::kTierHeld);
		}
		// [Doruk-Aksoy] Then the classes the level's scripts name, which they may give or spawn at any time, weighed as what the players hold.
		if (head == open.Size () && !scriptedAdded)
		{
			scriptedAdded = true;
			if (mode >= 2 && fua_caching_acs_names >= 2)
				ForEachAcsName ([&] (const char *s) { AddClass (PClass::FindClass (s), open, seen, zx::caching::kTierHeld); });
		}
		if (head >= open.Size ())
			break;
		const PClass *cls = open[head];
		const BYTE tier = *seen.CheckKey (cls);
		out.Push (cls);
		if (tiers != NULL)
			tiers->Push (tier);

		if (mode < 2)
			continue;

		// [Doruk-Aksoy] What the closure reaches from here is reached, or held when only the players' inventory leads to it.
		const BYTE reached = zx::caching::ComputeReachedTier (tier);

		// Spawn calls go through ALLOW_REPLACE, so a reachable class means
		// its replacement is what actually appears.
		AddClass (cls->GetReplacement (), open, seen, reached);

		// Constant class/sound refs live with the class that owns the state,
		// so inherited states mean walking the ancestor chain.
		for (const PClass *anc = cls; anc != NULL; anc = anc->ParentClass)
		{
			FStateRefs *refs = g_stateRefs.CheckKey (anc);
			if (refs != NULL)
			{
				for (unsigned int j = 0; j < refs->classes.Size (); ++j)
					AddClass (refs->classes[j], open, seen, reached);
			}
		}

		int index = cls->Meta.GetMetaInt (ACMETA_DropItems) - 1;
		if (index >= 0 && index < (int)DropItemList.Size ())
		{
			for (FDropItem *di = DropItemList[index]; di != NULL; di = di->Next)
			{
				const PClass *drop = PClass::FindClass (di->Name);
				AddClass (drop, open, seen, reached);
			}
		}

		AddClass (PClass::FindClass ((ENamedName)cls->Meta.GetMetaInt (AMETA_BloodType, NAME_Blood)), open, seen, reached);
		AddClass (PClass::FindClass ((ENamedName)cls->Meta.GetMetaInt (AMETA_BloodType2, NAME_BloodSplatter)), open, seen, reached);
		AddClass (PClass::FindClass ((ENamedName)cls->Meta.GetMetaInt (AMETA_BloodType3, NAME_AxeBlood)), open, seen, reached);
	}

	const unsigned int left = open.Size () - head + (heldAdded ? 0 : held.Size ());
	if (left > 0)
		Printf (TEXTCOLOR_YELLOW "FUA caching: class cap (%u) reached; %u classes stay lazy-loaded\n",
			FUA_CACHING_MAX_CLASSES, left);
}

//==========================================================================
//
// FUA_MarkCachedSprites
//
//==========================================================================

void FUA_MarkCachedSprites (BYTE *spritelist, unsigned int numsprites)
{
	TArray<const PClass *> classes;
	TArray<BYTE> tiers;
	CollectCachedClasses (classes, &tiers);

	// An actor displays states owned by its class and every ancestor; shared
	// ancestor chains are walked once, the placed classes coming first.
	TMap<const PClass *, BYTE> done;
	for (unsigned int i = 0; i < classes.Size (); ++i)
	{
		for (const PClass *anc = classes[i]; anc != NULL && anc->ActorInfo != NULL; anc = anc->ParentClass)
		{
			if (done.CheckKey (anc) != NULL)
				break;
			done[anc] = 1;

			const FActorInfo *ai = anc->ActorInfo;
			for (int s = 0; s < ai->NumOwnedStates; ++s)
			{
				WORD spr = ai->OwnedStates[s].sprite;
				if (spr < numsprites)
					spritelist[spr] = zx::caching::ComputeMergeTier (spritelist[spr], tiers[i]);
			}
		}
	}
}

//==========================================================================
//
// FUA_MarkCachedSounds
//
//==========================================================================

void FUA_MarkCachedSounds ()
{
	TArray<const PClass *> classes;
	CollectCachedClasses (classes);
	const int mode = FUA_CachingMode ();

	TMap<const PClass *, BYTE> done;
	for (unsigned int i = 0; i < classes.Size (); ++i)
	{
		// Non-virtual on purpose: Defaults are memcpy-built, so their vtable
		// pointer must not be trusted. The subclass sound additions (weapon
		// up/ready, player sound class, ambients) are covered by the
		// live-actor pass in S_PrecacheLevel.
		const PClass *cls = classes[i];
		if (cls->Defaults != NULL)
			((const AActor *)cls->Defaults)->MarkPropertySounds (cls);

		if (mode < 2)
			continue;
		for (const PClass *anc = cls; anc != NULL; anc = anc->ParentClass)
		{
			if (done.CheckKey (anc) != NULL)
				break;
			done[anc] = 1;

			FStateRefs *refs = g_stateRefs.CheckKey (anc);
			if (refs != NULL)
			{
				for (unsigned int j = 0; j < refs->sounds.Size (); ++j)
				{
					if (refs->sounds[j] > 0 && refs->sounds[j] < (int)S_sfx.Size ())
						FSoundID (refs->sounds[j]).MarkUsed ();
				}
			}
		}
	}
	// [Doruk-Aksoy] The sounds the level's scripts play by name, which no class names.
	if (mode >= 2 && fua_caching_acs_names >= 1)
	{
		ForEachAcsName ([] (const char *s)
		{
			const int id = S_FindSound (s);
			if (id > 0)
				FSoundID (id).MarkUsed ();
		});
	}
}

//==========================================================================
//
// [rc4l] Decal graphics, which no hitlist marks.
//
//==========================================================================

static FUA_DecalPrecacheFn g_decalPrecache = NULL;

void FUA_SetDecalPrecache (FUA_DecalPrecacheFn fn)
{
	g_decalPrecache = fn;
}

// [rc4l] One template's graphic sent with the translation and shading its marks draw with.
static void SendDecalTemplate (const FDecalTemplate *t, void *)
{
	FTexture *tex = TexMan[t->PicNum];
	if (tex != NULL)
		g_decalPrecache (tex, (int)t->Translation, (t->RenderStyle.Flags & STYLEF_RedIsAlpha) != 0);
}

void FUA_PrecacheDecals ()
{
	if (FUA_CachingMode () <= 0 || g_decalPrecache == NULL)
		return;
	DecalLibrary.ForEachTemplate (SendDecalTemplate, NULL);
}

//==========================================================================
//
// [rc4l] The pictures a marked texture turns into, which the hitlist marks only the first of.
//
//==========================================================================

// [rc4l] A switch's pictures: the one it shows, the frames it plays and those of the switch it turns into.
static void AddSwitchFrames (const FSwitchDef *sw, std::vector<int> &frames)
{
	frames.push_back (sw->PreTexture.GetIndex ());
	for (int f = 0; f < sw->NumFrames; f++)
		frames.push_back (sw->frames[f].Texture.GetIndex ());
}

void FUA_MarkAnimatedTextures (BYTE *hitlist)
{
	if (FUA_CachingMode () <= 0)
		return;
	const int count = TexMan.NumTextures ();
	const TArray<FAnimDef *> &anims = TexMan.GetAnimations ();
	for (unsigned int i = 0; i < anims.Size (); ++i)
	{
		const FAnimDef *a = anims[i];
		std::vector<int> listed;
		if (a->bDiscrete)
			for (int f = 0; f < a->NumFrames; f++)
				listed.push_back (a->Frames[f].FramePic.GetIndex ());
		zx::caching::ComputeSpreadMarks (hitlist, count, zx::caching::ComputeAnimationFrames (a->bDiscrete, a->BasePic.GetIndex (), a->NumFrames, listed, count));
	}
	for (int i = 0; i < count; ++i)
	{
		FTexture *tex = TexMan.ByIndex (i);
		if (!(hitlist[i] & FTextureManager::HIT_Wall) || tex == NULL)
			continue;
		const FSwitchDef *sw = TexMan.FindSwitch (tex->id);
		if (sw == NULL)
			continue;
		std::vector<int> frames;
		AddSwitchFrames (sw, frames);
		if (sw->PairDef != NULL)
			AddSwitchFrames (sw->PairDef, frames);
		zx::caching::ComputeSpreadMarks (hitlist, count, frames);
	}
}
