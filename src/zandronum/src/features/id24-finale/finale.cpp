// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-finale/finale.h"

#include "doomdef.h"
#include "c_console.h"
#include "c_dispatch.h"
#include "doomstat.h"
#include "g_level.h"
#include "d_dehacked.h"
#include "d_event.h"
#include "gstrings.h"
#include "s_sound.h"
#include "v_font.h"
#include "v_video.h"
#include "w_wad.h"
#include "intermission/intermission.h"
#include "textures/textures.h"
#include "features/id24-finale/computation/finale_compute.h"

#include <cstddef>
#include <string>
#include <vector>

namespace zx { namespace id24finale {

namespace {

// [Doruk-Aksoy] The bunny scroller's timing in tics, Doom's own (and the stock Inter_Bunny's).
const int kBunnyDelay = 230;
const int kBunnyScroll = 640;
const int kBunnyTime = 1130;
const int kOverlayFirstTics = 50;
const int kOverlayStepTics = 5;

// [Doruk-Aksoy] Plays a DeHackEd sound number on the interface, overlapping the others as Doom's originless sounds do.
// [Doruk-Aksoy] How many finale sounds have played and the last one's number and name, for fua_finale.
int g_soundCount = 0;
int g_lastSound = 0;
FString g_lastSoundName;

void PlayDehSound(int number)
{
	if (number <= 0) return;
	const FSoundID id = DEH_SoundForNumber(number);
	g_soundCount++;
	g_lastSound = number;
	g_lastSoundName = (int(id) > 0 && unsigned(int(id)) < S_sfx.Size()) ? S_sfx[int(id)].name : FString();
	S_Sound(CHAN_AUTO | CHAN_UI, id, 1, ATTN_NONE);
}

// [Doruk-Aksoy] A page of the bunny's overlay, whose DeHackEd sound is looked up when it shows, after the patches have named it.
struct FIntermissionActionXImage : public FIntermissionAction
{
	int mDehSound;
	FIntermissionActionXImage();
};

// [Doruk-Aksoy] One cast member's page.
struct FIntermissionActionXCast : public FIntermissionAction
{
	CastMember mMember;
	FIntermissionActionXCast();
};

}

class DIntermissionScreenXImage : public DIntermissionScreen
{
	DECLARE_CLASS(DIntermissionScreenXImage, DIntermissionScreen)

	FString mOverlayName;

public:
	DIntermissionScreenXImage() {}
	virtual void Init(FIntermissionAction *desc, bool first);
	void Report() const;
};

class DIntermissionScreenXCast : public DIntermissionScreen
{
	DECLARE_CLASS(DIntermissionScreenXCast, DIntermissionScreen)

	const CastMember *mMember;
	CastState mState;

	void Play(const CastSounds &sounds);

public:
	DIntermissionScreenXCast() : mMember(NULL) {}
	virtual void Init(FIntermissionAction *desc, bool first);
	virtual int Responder(event_t *ev);
	virtual int Ticker();
	virtual void Drawer();
	void Report() const;
};

IMPLEMENT_CLASS(DIntermissionScreenXImage)
IMPLEMENT_CLASS(DIntermissionScreenXCast)

namespace {

FIntermissionActionXImage::FIntermissionActionXImage() : mDehSound(0)
{
	mSize = sizeof(FIntermissionActionXImage);
	mClass = RUNTIME_CLASS(DIntermissionScreenXImage);
}

FIntermissionActionXCast::FIntermissionActionXCast()
{
	mSize = sizeof(FIntermissionActionXCast);
	mClass = RUNTIME_CLASS(DIntermissionScreenXCast);
}

// [Doruk-Aksoy] The first page carries the music, the later ones keep it playing.
void SetMusic(FIntermissionAction *action, const FinaleDef &def)
{
	action->mMusic = def.music.c_str();
	action->mMusicLooping = def.musicLoops;
}

void AddArt(FIntermissionDescriptor *desc, const FinaleDef &def)
{
	FIntermissionAction *art = new FIntermissionAction;
	SetMusic(art, def);
	art->mBackground = def.background.c_str();
	desc->mActions.Push(art);
}

// [Doruk-Aksoy] The stitched picture scrolls in from the right onto the background, then the overlay pictures play over it as Doom's THE END.
void AddBunny(FIntermissionDescriptor *desc, const FinaleDef &def)
{
	FIntermissionActionScroller *scroller = new FIntermissionActionScroller;
	SetMusic(scroller, def);
	scroller->mBackground = def.bunny.stitchImage.c_str();
	scroller->mSecondPic = def.background.c_str();
	scroller->mScrollDir = SCROLL_Left;
	scroller->mScrollDelay = kBunnyDelay;
	scroller->mScrollTime = kBunnyScroll;
	scroller->mDuration = kBunnyTime;
	desc->mActions.Push(scroller);

	if (def.bunny.overlay.empty()) return;
	for (int i = 0; i < def.bunny.overlayCount; i++)
	{
		FIntermissionActionXImage *image = new FIntermissionActionXImage;
		image->mDuration = i == 0 ? kOverlayFirstTics : kOverlayStepTics;
		image->mDehSound = i == 0 ? 0 : def.bunny.overlaySound;
		FIntermissionPatch patch;
		patch.mName = ComputeBunnyOverlayName(def.bunny.overlay, i).c_str();
		patch.x = def.bunny.overlayX;
		patch.y = def.bunny.overlayY;
		image->mOverlays.Push(patch);
		desc->mActions.Push(image);
	}
	// [Doruk-Aksoy] Before the next map the last picture waits for a key, as an ending's does.
	if (def.doNextMap) desc->mActions.Last()->mDuration = 0;
}

void AddCast(FIntermissionDescriptor *desc, const FinaleDef &def)
{
	for (size_t i = 0; i < def.cast.size(); i++)
	{
		FIntermissionActionXCast *page = new FIntermissionActionXCast;
		if (i == 0) SetMusic(page, def);
		page->mBackground = def.background.c_str();
		page->mMember = def.cast[i];
		desc->mActions.Push(page);
	}
}

}

void DIntermissionScreenXImage::Init(FIntermissionAction *desc, bool first)
{
	Super::Init(desc, first);
	if (desc->mOverlays.Size() > 0) mOverlayName = desc->mOverlays[0].mName;
	PlayDehSound(static_cast<FIntermissionActionXImage *>(desc)->mDehSound);
}

void DIntermissionScreenXImage::Report() const
{
	const bool found = TexMan.CheckForTexture(mOverlayName, FTexture::TEX_MiscPatch).isValid();
	Printf("finale overlay \"%s\" found %d\n", mOverlayName.GetChars(), found ? 1 : 0);
}

void DIntermissionScreenXCast::Play(const CastSounds &sounds)
{
	for (int i = 0; i < sounds.count; i++) PlayDehSound(sounds.sound[i]);
}

void DIntermissionScreenXCast::Init(FIntermissionAction *desc, bool first)
{
	Super::Init(desc, first);
	mMember = &static_cast<FIntermissionActionXCast *>(desc)->mMember;
	Play(ComputeCastStart(*mMember, mState));
}

int DIntermissionScreenXCast::Responder(event_t *ev)
{
	if (ev->type != EV_KeyDown) return 0;
	Play(ComputeCastKill(*mMember, mState));
	return 1;
}

int DIntermissionScreenXCast::Ticker()
{
	Super::Ticker();
	Play(ComputeCastTick(*mMember, mState));
	return mState.done ? -1 : 0;
}

void DIntermissionScreenXCast::Drawer()
{
	Super::Drawer();

	const char *name = GStrings[mMember->name.c_str()];
	if (name == NULL) name = mMember->name.c_str();
	screen->DrawText(SmallFont, CR_UNTRANSLATED, (SCREENWIDTH - SmallFont->StringWidth(name) * CleanXfac) / 2,
		(SCREENHEIGHT * 180) / 200, name, DTA_CleanNoMove, true, TAG_DONE);

	const std::vector<FinaleFrame> &frames = mState.alive ? mMember->alive : mMember->death;
	const FinaleFrame &frame = frames[mState.frame];
	const FTextureID pic = TexMan.CheckForTexture(frame.lump.c_str(), FTexture::TEX_Sprite);
	if (pic.isValid())
	{
		screen->DrawTexture(TexMan[pic], 160, 170, DTA_320x200, true, DTA_FlipX, frame.flipped, TAG_DONE);
	}
}

void DIntermissionScreenXCast::Report() const
{
	const std::vector<FinaleFrame> &frames = mState.alive ? mMember->alive : mMember->death;
	const FinaleFrame &frame = frames[mState.frame];
	const bool found = TexMan.CheckForTexture(frame.lump.c_str(), FTexture::TEX_Sprite).isValid();
	const char *name = GStrings[mMember->name.c_str()];
	Printf("finale cast \"%s\" \"%s\" %s frame \"%s\" found %d flipped %d\n", mMember->name.c_str(), name != NULL ? name : "",
		mState.done ? "done" : mState.alive ? "alive" : "dying", frame.lump.c_str(), found ? 1 : 0, frame.flipped ? 1 : 0);
}

FName RegisterFinale(const char *lumpName, bool &doNextMap, FString &error)
{
	const int lump = Wads.CheckNumForName(lumpName);
	if (lump == -1)
	{
		error.Format("no finale lump %s", lumpName);
		return NAME_None;
	}
	FinaleDef def;
	std::string why;
	if (!ComputeFinaleRead(Wads.ReadLump(lump).GetString().GetChars(), TICRATE, def, why))
	{
		error.Format("%s: %s", lumpName, why.c_str());
		return NAME_None;
	}

	FIntermissionDescriptor *desc = new FIntermissionDescriptor;
	switch (def.type)
	{
	case kFinaleBunny: AddBunny(desc, def); break;
	case kFinaleCast: AddCast(desc, def); break;
	default: AddArt(desc, def); break;
	}

	FString seqname;
	seqname << "@XFinale_" << lumpName;
	const FName name(seqname);
	// [Doruk-Aksoy] A cast call that ends the game starts over after its last member, as Doom's does.
	if (def.type == kFinaleCast && !def.doNextMap) desc->mLink = name;
	ReplaceIntermission(name, desc);
	doNextMap = def.doNextMap;
	return name;
}

}} // namespace zx::id24finale

// [Doruk-Aksoy] What the finale shows: the screen, its background and tic, a cast member's frame or an overlay, and the last sound it played.
DIAG_ONLY_CCMD(fua_finale)
{
	using namespace zx::id24finale;
	Printf("finale gamestate %d map %s\n", int(gamestate), level.MapName.GetChars());
	DIntermissionController *controller = DIntermissionController::CurrentIntermission;
	DIntermissionScreen *page = controller != NULL ? controller->GetScreen() : NULL;
	if (page == NULL)
	{
		Printf("finale none\n");
		return;
	}
	bool fill = false;
	const FTextureID bg = page->GetBackground(&fill);
	Printf("finale screen %s tic %d background \"%s\"\n", page->GetClass()->TypeName.GetChars(), page->mTicker,
		bg.isValid() ? TexMan[bg]->Name.GetChars() : "");
	if (page->IsKindOf(RUNTIME_CLASS(DIntermissionScreenXCast))) static_cast<DIntermissionScreenXCast *>(page)->Report();
	if (page->IsKindOf(RUNTIME_CLASS(DIntermissionScreenXImage))) static_cast<DIntermissionScreenXImage *>(page)->Report();
	Printf("finale sounds %d last %d \"%s\"\n", g_soundCount, g_lastSound, g_lastSoundName.GetChars());
}
