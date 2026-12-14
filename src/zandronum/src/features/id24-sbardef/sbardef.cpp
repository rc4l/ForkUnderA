// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ID24's SBARDEF status bars (doomwiki.org/wiki/SBARDEF), drawn from the player's state with the decisions in computation/sbardef_compute.

#include "features/id24-sbardef/sbardef.h"

#include "doomtype.h"
#include "doomstat.h"
#include "c_console.h"
#include "c_dispatch.h"
#include "d_dehacked.h"
#include "d_player.h"
#include "g_level.h"
#include "gi.h"
#include "gamemode.h"
#include "sbar.h"
#include "v_video.h"
#include "w_wad.h"
#include "a_pickups.h"
#include "a_artifacts.h"
#include "a_keys.h"
#include "v_text.h"
#include "r_data/r_translate.h"
#include "textures/textures.h"
#include "features/damage-tint/damagetint.h"
#include "features/net-session/netrole.h"
#include "features/id24-sbardef/computation/sbardef_compute.h"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace zx { namespace id24sbardef {

namespace {

using namespace zx::sbardef;

SbarDef g_def;
bool g_loaded = false;
int g_lump = -1;

// [Doruk-Aksoy] Woof's feature level, MBF21 with its extensions, as GAMECONF numbers it.
const int kFeatureLevel = 7;

// [Doruk-Aksoy] How many weapons DeHackEd numbers for Doom.
const int kDehWeapons = 9;

const char *const kKeyClasses[] = { "BlueCard", "YellowCard", "RedCard", "BlueSkull", "YellowSkull", "RedSkull" };

// [Doruk-Aksoy] One patch the last frame drew, at its top-left corner in the virtual 320x200 screen, for fua_sbardef.
struct DrawRecord
{
	std::string lump;
	int left, top;
};
std::vector<DrawRecord> g_drawn;
int g_drawnBar = -1;
Facts g_drawnFacts;

} // namespace

}} // namespace zx::id24sbardef

// [Doruk-Aksoy] A class DeHackEd numbers and the class that replaces it, since a mod's replacement is what the player holds.
struct FSbarDehClass
{
	const PClass *cls = NULL, *replacement = NULL;

	// [Doruk-Aksoy] A replacement of another kind (a mod's random spawner for the pistol) is no class a player holds, so the original stands.
	void Set(const PClass *type, const PClass *base)
	{
		cls = type != NULL && type->IsDescendantOf(base) ? type : NULL;
		const PClass *repl = cls != NULL && cls->ActorInfo != NULL ? cls->GetReplacement() : NULL;
		replacement = repl != NULL && repl->IsDescendantOf(base) ? repl : cls;
	}

	bool Matches(const PClass *held) const
	{
		return held != NULL && cls != NULL && (held->IsDescendantOf(cls) || held->IsDescendantOf(replacement));
	}

	AInventory *Find(AActor *mo) const
	{
		if (cls == NULL) return NULL;
		AInventory *item = mo->FindInventory(cls, true);
		return item != NULL || replacement == cls ? item : mo->FindInventory(replacement, true);
	}
};

// [Doruk-Aksoy] A number font's glyph textures and their sizes.
struct FSbarFont
{
	zx::sbardef::FontGlyphs glyphs;
	FTexture *tex[zx::sbardef::kGlyphCount] = {};
	std::string names[zx::sbardef::kGlyphCount];
};

class DSbarDefStatusBar : public DBaseStatusBar
{
	DECLARE_CLASS(DSbarDefStatusBar, DBaseStatusBar)
public:
	DSbarDefStatusBar();

	void Tick();
	void Draw(EHudState state);
	void AttachToPlayer(player_t *player);
	void ReceivedWeapon(AWeapon *weapon);
	void SetMugShotState(const char *state_name, bool wait_till_done, bool reset);

private:
	void Gather(zx::sbardef::Facts &f);
	int AmmoNumber(const PClass *type) const;
	void DrawElem(const zx::sbardef::Elem &e, int x, int y);
	void DrawPatch(FTexture *tex, const std::string &name, int x, int y, int alignment, FRemapTable *remap);
	void DrawAt(FTexture *tex, const std::string &name, int left, int top, FRemapTable *remap);

	std::vector<zx::sbardef::StatusBar> Bars;
	std::vector<FSbarFont> Fonts;
	std::map<std::string, FTexture *> Patches;
	FSbarDehClass Weapons[zx::id24sbardef::kDehWeapons], Ammo[zx::sbardef::kSbarAmmoCount], Keys[6];
	int GameMode;
	zx::sbardef::Facts Current;
	std::vector<zx::sbardef::GlyphPlace> Glyphs;
	bool BarFullscreen;
	int BarTop;
	FMugShot MugShot;
};

IMPLEMENT_CLASS(DSbarDefStatusBar)

namespace {

// [Doruk-Aksoy] Every patch an element tree names: graphics and animation frames.
void CollectPatches(const std::vector<zx::sbardef::Elem> &elems, std::map<std::string, FTexture *> &out)
{
	for (const zx::sbardef::Elem &e : elems)
	{
		if (!e.patch.empty()) out[e.patch] = NULL;
		for (const zx::sbardef::Frame &f : e.frames) out[f.lump] = NULL;
		CollectPatches(e.children, out);
	}
}

zx::sbardef::PatchSize SizeOf(FTexture *tex)
{
	zx::sbardef::PatchSize size;
	if (tex != NULL)
	{
		size.width = tex->GetScaledWidth();
		size.height = tex->GetScaledHeight();
		size.leftOffset = tex->GetScaledLeftOffset();
		size.topOffset = tex->GetScaledTopOffset();
	}
	return size;
}

} // namespace

DSbarDefStatusBar::DSbarDefStatusBar()
	: DBaseStatusBar(zx::id24sbardef::g_def.bars[0].fullscreen ? 0 : zx::id24sbardef::g_def.bars[0].height),
	GameMode(0), BarFullscreen(false), BarTop(0)
{
	using namespace zx::id24sbardef;
	Bars = g_def.bars;
	for (const zx::sbardef::NumberFont &nf : g_def.fonts)
	{
		FSbarFont font;
		font.glyphs.type = nf.type;
		for (int g = 0; g < zx::sbardef::kGlyphCount; ++g)
		{
			font.names[g] = nf.stem + (g < 10 ? "NUM" + std::to_string(g) : g == zx::sbardef::kGlyphMinus ? std::string("MINUS") : std::string("PRCNT"));
			font.tex[g] = TexMan[font.names[g].c_str()];
			font.glyphs.has[g] = font.tex[g] != NULL;
			font.glyphs.glyphs[g] = SizeOf(font.tex[g]);
		}
		Fonts.push_back(font);
	}
	for (const zx::sbardef::StatusBar &bar : Bars) CollectPatches(bar.children, Patches);
	for (auto &p : Patches)
	{
		p.second = TexMan[p.first.c_str()];
		if (p.second == NULL) Printf(TEXTCOLOR_ORANGE "SBARDEF: no patch %s\n", p.first.c_str());
	}
	for (int i = 0; i < kDehWeapons; ++i) Weapons[i].Set(DEH_WeaponForNumber(i), RUNTIME_CLASS(AWeapon));
	for (int i = 0; i < zx::sbardef::kSbarAmmoCount; ++i)
	{
		const int number = zx::sbardef::ComputeSbarAmmoNumber(i);
		Ammo[i].Set(number == zx::sbardef::kId24FuelAmmo ? PClass::FindClass("ID24Fuel") : DEH_AmmoForNumber(number), RUNTIME_CLASS(AAmmo));
	}
	for (int i = 0; i < 6; ++i) Keys[i].Set(PClass::FindClass(kKeyClasses[i]), RUNTIME_CLASS(AKey));
	GameMode = zx::sbardef::ComputeGameMode((gameinfo.flags & GI_MAPxx) != 0, Wads.CheckNumForName("E4M1") != -1);
}

void DSbarDefStatusBar::Tick()
{
	DBaseStatusBar::Tick();
	MugShot.Tick(CPlayer);
	for (zx::sbardef::StatusBar &bar : Bars) zx::sbardef::ComputeSbarTick(bar.children);
}

void DSbarDefStatusBar::AttachToPlayer(player_t *player)
{
	DBaseStatusBar::AttachToPlayer(player);
	MugShot.Grin(false);
}

void DSbarDefStatusBar::ReceivedWeapon(AWeapon *weapon)
{
	MugShot.Grin(true);
}

void DSbarDefStatusBar::SetMugShotState(const char *state_name, bool wait_till_done, bool reset)
{
	MugShot.SetState(state_name, wait_till_done, reset);
}

int DSbarDefStatusBar::AmmoNumber(const PClass *type) const
{
	for (int i = 0; i < zx::sbardef::kSbarAmmoCount; ++i)
	{
		if (Ammo[i].Matches(type)) return zx::sbardef::ComputeSbarAmmoNumber(i);
	}
	return -1;
}

void DSbarDefStatusBar::Gather(zx::sbardef::Facts &f)
{
	using namespace zx::sbardef;
	AActor *mo = CPlayer->mo;
	AWeapon *ready = CPlayer->ReadyWeapon;
	f.weaponOwned.assign(zx::id24sbardef::kDehWeapons, false);
	f.weaponAmmoType.assign(zx::id24sbardef::kDehWeapons, -1);
	f.selectedWeapon = -1;
	for (int i = 0; i < zx::id24sbardef::kDehWeapons; ++i)
	{
		if (Weapons[i].cls == NULL) continue;
		f.weaponOwned[i] = Weapons[i].Find(mo) != NULL;
		const AWeapon *def = static_cast<const AWeapon *>(GetDefaultByType(Weapons[i].replacement));
		f.weaponAmmoType[i] = AmmoNumber(def->AmmoType1);
		if (f.selectedWeapon < 0 && ready != NULL && Weapons[i].Matches(ready->GetClass())) f.selectedWeapon = i;
	}
	f.selectedHasAmmoType = ready != NULL && ready->AmmoType1 != NULL;
	f.selectedAmmoType = ready != NULL ? AmmoNumber(ready->AmmoType1) : -1;
	f.selectedAmmo = ready != NULL && ready->Ammo1 != NULL ? ready->Ammo1->Amount : 0;
	f.ammo.assign(kSbarAmmoCount, 0);
	f.maxAmmo.assign(kSbarAmmoCount, 0);
	for (int i = 0; i < kSbarAmmoCount; ++i)
	{
		if (Ammo[i].cls == NULL) continue;
		const AInventory *held = Ammo[i].Find(mo);
		f.ammo[i] = held != NULL ? held->Amount : 0;
		f.maxAmmo[i] = held != NULL ? held->MaxAmount : static_cast<const AInventory *>(GetDefaultByType(Ammo[i].replacement))->MaxAmount;
	}
	f.selectedSlot = -1;
	for (int s = 0; s < 10; ++s)
	{
		f.slotOwned[s] = false;
		const FWeaponSlot &slot = CPlayer->weapons.Slots[s];
		for (int w = 0; w < slot.Size() && !f.slotOwned[s]; ++w)
		{
			f.slotOwned[s] = slot.GetWeapon(w) != NULL && mo->FindInventory(slot.GetWeapon(w)) != NULL;
		}
	}
	int slot = 0, index = 0;
	if (ready != NULL && CPlayer->weapons.LocateWeapon(ready->GetClass(), &slot, &index)) f.selectedSlot = slot;

	for (int i = 0; i < kItemCount; ++i) f.items[i] = false;
	for (int k = 0; k < 6; ++k) f.items[kItemBlueCard + k] = Keys[k].Find(mo) != NULL;
	f.items[kItemBackpack] = mo->FindInventory(RUNTIME_CLASS(ABackpackItem), true) != NULL;
	const ABasicArmor *armor = mo->FindInventory<ABasicArmor>();
	const int armorClass = armor != NULL ? ComputeArmorClass(armor->Amount, FIXED2DBL(armor->SavePercent)) : 0;
	f.items[kItemGreenArmor] = armorClass == 1;
	f.items[kItemBlueArmor] = armorClass == 2;
	f.items[kItemAreaMap] = (level.flags2 & LEVEL2_ALLMAP) != 0;
	f.items[kItemLightAmp] = mo->FindInventory(RUNTIME_CLASS(APowerLightAmp), true) != NULL;
	f.items[kItemBerserk] = mo->FindInventory(RUNTIME_CLASS(APowerStrength), true) != NULL;
	f.items[kItemInvisibility] = mo->FindInventory(RUNTIME_CLASS(APowerInvisibility), true) != NULL;
	f.items[kItemRadSuit] = mo->FindInventory(RUNTIME_CLASS(APowerIronFeet), true) != NULL;
	f.items[kItemInvulnerability] = mo->FindInventory(RUNTIME_CLASS(APowerInvulnerable), true) != NULL || (CPlayer->cheats & CF_GODMODE) != 0;

	f.featureLevel = zx::id24sbardef::kFeatureLevel;
	f.sessionType = ComputeSessionType(zx::net::IsSinglePlayer(), (GAMEMODE_GetCurrentFlags() & (GMF_DEATHMATCH | GMF_TEAMGAME)) != 0);
	f.gameMode = GameMode;
	f.hudMode = ComputeHudMode(ActiveRatio(SCREENWIDTH, SCREENHEIGHT));
	f.health = CPlayer->health;
	f.armor = armor != NULL ? armor->Amount : 0;
	f.frags = CPlayer->fragcount;
}

void DSbarDefStatusBar::Draw(EHudState state)
{
	using namespace zx::id24sbardef;
	DBaseStatusBar::Draw(state);
	if (CPlayer == NULL || CPlayer->mo == NULL || state == HUD_AltHud) return;
	const int index = zx::sbardef::ComputeSbarIndex(state == HUD_StatusBar ? 0 : state == HUD_Fullscreen ? 1 : 2, int(Bars.size()));
	const zx::sbardef::StatusBar &bar = Bars[index];
	Gather(Current);
	BarFullscreen = bar.fullscreen;
	// [Doruk-Aksoy] A status bar's own (0,0) is its top-left corner, height units above the bottom of the 320x200 screen.
	BarTop = bar.fullscreen ? 0 : 200 - bar.height;
	g_drawn.clear();
	g_drawnBar = index;
	g_drawnFacts = Current;
	for (const zx::sbardef::Elem &e : bar.children) DrawElem(e, 0, 0);
}

void DSbarDefStatusBar::DrawElem(const zx::sbardef::Elem &e, int x, int y)
{
	using namespace zx::sbardef;
	if (!ComputeSbarConditions(e.conditions, Current)) return;
	x += e.x;
	y += e.y;
	switch (e.type)
	{
	case ElemType::Graphic:
		DrawPatch(Patches[e.patch], e.patch, x, y, e.alignment, NULL);
		break;
	case ElemType::Animation:
		DrawPatch(Patches[e.frames[e.frame].lump], e.frames[e.frame].lump, x, y, e.alignment, NULL);
		break;
	case ElemType::Face:
	{
		FTexture *face = MugShot.GetFace(CPlayer, "STF", 5);
		// [Doruk-Aksoy] features/damage-tint reaches this face as it does the stock bar's.
		float coverage = 0.0f;
		bool glow = false;
		const PalEntry overlay = DamageTint_FaceOverlay(&coverage, &glow);
		DamageTint_Arm2D(overlay, overlay.a ? coverage : 0.0f, glow);
		DrawPatch(face, face != NULL ? std::string(face->Name.GetChars()) : std::string(), x, y, e.alignment, NULL);
		DamageTint_Disarm2D();
		break;
	}
	case ElemType::FaceBackground:
		DrawPatch(TexMan["STFBANY"], "STFBANY", x, y, e.alignment, translationtables[TRANSLATION_Players][int(CPlayer - players)]);
		break;
	case ElemType::Number:
	case ElemType::Percent:
	{
		const FSbarFont &font = Fonts[e.font];
		ComputeNumberLayout(font.glyphs, ComputeSbarNumber(e.numberType, e.param, Current), e.maxLength, e.type == ElemType::Percent, x, y, e.alignment, Glyphs);
		for (const GlyphPlace &g : Glyphs) DrawAt(font.tex[g.glyph], font.names[g.glyph], g.left, g.top, NULL);
		break;
	}
	default:
		break;
	}
	for (const Elem &child : e.children) DrawElem(child, x, y);
}

void DSbarDefStatusBar::DrawPatch(FTexture *tex, const std::string &name, int x, int y, int alignment, FRemapTable *remap)
{
	if (tex == NULL) return;
	int left = 0, top = 0;
	zx::sbardef::ComputePatchPlace(x, y, SizeOf(tex), alignment, left, top);
	DrawAt(tex, name, left, top, remap);
}

void DSbarDefStatusBar::DrawAt(FTexture *tex, const std::string &name, int left, int top, FRemapTable *remap)
{
	zx::id24sbardef::g_drawn.push_back({ name, left, top + BarTop });
	if (BarFullscreen)
	{
		// [Doruk-Aksoy] A fullscreen bar draws in the 4:3 320x200 screen whatever the window's shape, as the spec asks.
		screen->DrawTexture(tex, left, top,
			DTA_VirtualWidth, 320, DTA_VirtualHeight, 200, DTA_KeepRatio, true,
			DTA_LeftOffset, 0, DTA_TopOffset, 0, DTA_Translation, remap, TAG_DONE);
	}
	else
	{
		// [Doruk-Aksoy] Where the stock bar draws: ST_X and ST_Y place a RelTop-high bar, scaled from 320x200 when st_scale is on.
		screen->DrawTexture(tex, left + ST_X, top + ST_Y + RelTop - (200 - BarTop),
			DTA_Bottom320x200, Scaled, DTA_LeftOffset, 0, DTA_TopOffset, 0, DTA_Translation, remap, TAG_DONE);
	}
}

namespace zx { namespace id24sbardef {

void Load()
{
	g_def = SbarDef();
	g_loaded = false;
	g_lump = Wads.CheckNumForName("SBARDEF");
	if (g_lump == -1) return;
	std::string error;
	if (!ComputeSbarDefRead(Wads.ReadLump(g_lump).GetString().GetChars(), g_def, error))
	{
		Printf(TEXTCOLOR_RED "%s\n", error.c_str());
		return;
	}
	g_loaded = true;
}

DBaseStatusBar *CreateStatusBar()
{
	// [Doruk-Aksoy] A mod's SBARINFO loaded after the SBARDEF keeps its own bar, as the later lump wins between the two.
	if (!ComputeSbarDefWins(g_loaded, (gameinfo.gametype & GAME_DoomChex) != 0, g_lump, Wads.CheckNumForName("SBARINFO"))) return NULL;
	return new DSbarDefStatusBar;
}

}} // namespace zx::id24sbardef

DIAG_ONLY_CCMD(fua_sbardef)
{
	using namespace zx::id24sbardef;
	if (!g_loaded)
	{
		Printf("sbardef none\n");
		return;
	}
	const bool active = ::StatusBar != NULL && ::StatusBar->IsKindOf(RUNTIME_CLASS(DSbarDefStatusBar));
	Printf("sbardef bars %d fonts %d active %d\n", int(g_def.bars.size()), int(g_def.fonts.size()), int(active));
	const zx::sbardef::Facts &f = g_drawnFacts;
	Printf("sbardef bar %d session %d mode %d hud %d weapon %d slot %d ammotype %d health %d armor %d\n",
		g_drawnBar, f.sessionType, f.gameMode, f.hudMode, f.selectedWeapon, f.selectedSlot, f.selectedAmmoType, f.health, f.armor);
	for (const DrawRecord &d : g_drawn) Printf("sbardef draw \"%s\" %d %d\n", d.lump.c_str(), d.left, d.top);
}
