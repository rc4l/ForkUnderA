// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] ID24's SBARDEF lump read into number fonts and status bars, and what each element shows and where, from the player's facts.
#ifndef ZX_SBARDEF_COMPUTE_H
#define ZX_SBARDEF_COMPUTE_H

#include <string>
#include <vector>

namespace zx { namespace sbardef {

// [Doruk-Aksoy] A number font's spacing: mono by its 0 glyph, mono by its widest glyph, or each glyph its own width.
enum FontType { kFontMonoZero = 0, kFontMonoWidest = 1, kFontProportional = 2 };

struct NumberFont
{
	std::string name, stem;
	int type = kFontMonoZero;
};

enum class ElemType { Canvas, Graphic, Animation, Face, FaceBackground, Number, Percent };

// [Doruk-Aksoy] Alignment bits: one horizontal and one vertical, and Woof's two that leave a patch's own offset out.
enum Alignment
{
	kAlignHMiddle = 0x01, kAlignHRight = 0x02, kAlignVMiddle = 0x04, kAlignVBottom = 0x08,
	kAlignIgnoreXOffset = 0x10, kAlignIgnoreYOffset = 0x20,
};

struct Condition
{
	int type = 0, param = 0;
};

// [Doruk-Aksoy] An animation frame: its patch and how many tics it shows for.
struct Frame
{
	std::string lump;
	int tics = 1;
};

// [Doruk-Aksoy] One element and its children, with an animation's frame and the tics it has left as it runs.
struct Elem
{
	ElemType type = ElemType::Canvas;
	int x = 0, y = 0, alignment = 0;
	std::string patch;
	std::vector<Frame> frames;
	int font = -1, numberType = 0, param = 0, maxLength = 0;
	bool tranmap = false, translation = false;
	std::vector<Condition> conditions;
	std::vector<Elem> children;
	int frame = 0, ticsLeft = 0;
};

struct StatusBar
{
	int height = 0;
	bool fullscreen = false;
	std::string fillFlat;
	std::vector<Elem> children;
};

struct SbarDef
{
	std::vector<NumberFont> fonts;
	std::vector<StatusBar> bars;
};

// [Doruk-Aksoy] Reads an SBARDEF lump; false with error naming the first thing the spec calls an error condition or a field missing, out then empty.
bool ComputeSbarDefRead(const std::string &text, SbarDef &out, std::string &error);

// [Doruk-Aksoy] How many tics a frame of seconds shows for, truncated as Woof does, at least one so an animation never stalls.
int ComputeFrameTics(double seconds, int ticRate);

// [Doruk-Aksoy] Whether a read SBARDEF draws the bar: in Doom, unless an SBARINFO lump (-1 for none) comes after it, as the later lump wins.
bool ComputeSbarDefWins(bool loaded, bool doomGame, int sbardefLump, int sbarinfoLump);

// [Doruk-Aksoy] One tic of every animation under elems: a frame whose tics run out gives way to the next, the last to the first.
void ComputeSbarTick(std::vector<Elem> &elems);

// [Doruk-Aksoy] Which bar shows for a HUD state of 0 (the status bar), 1 (the fullscreen HUD) or 2 (none), the last when there are fewer.
int ComputeSbarIndex(int hudState, int barCount);

// [Doruk-Aksoy] The ID24 pickup types a condition can ask the player about.
enum Item
{
	kItemBlueCard = 1, kItemYellowCard, kItemRedCard, kItemBlueSkull, kItemYellowSkull, kItemRedSkull, kItemBackpack,
	kItemGreenArmor = 14, kItemBlueArmor, kItemAreaMap, kItemLightAmp, kItemBerserk, kItemInvisibility, kItemRadSuit, kItemInvulnerability,
	kItemCount
};

// [Doruk-Aksoy] ID24's DeHackEd number for its fuel (0x90000000 as a signed int), past the four classic ammo types.
const int kId24FuelAmmo = -0x70000000;

// [Doruk-Aksoy] The ammo types the facts' ammo lists hold: the classic four, then ID24's fuel.
const int kSbarAmmoCount = 5;

// [Doruk-Aksoy] Where an ammo's DeHackEd number sits in the facts' ammo lists, -1 for a number they do not hold.
int ComputeSbarAmmoIndex(int number);

// [Doruk-Aksoy] The DeHackEd number of the ammo at a place in the facts' ammo lists, -1 past them.
int ComputeSbarAmmoNumber(int index);

// [Doruk-Aksoy] What the conditions and numbers ask of the player and the game, weapons and ammo by their DeHackEd numbers, -1 for none.
struct Facts
{
	std::vector<bool> weaponOwned;
	std::vector<int> weaponAmmoType;
	int selectedWeapon = -1;
	bool selectedHasAmmoType = false;
	int selectedAmmoType = -1, selectedAmmo = 0;
	std::vector<int> ammo, maxAmmo;
	bool slotOwned[10] = {};
	int selectedSlot = -1;
	bool items[kItemCount] = {};
	int featureLevel = 0, sessionType = 0, gameMode = 0, hudMode = 0;
	int health = 0, armor = 0, frags = 0;
};

// [Doruk-Aksoy] The session type conditions ask for: 0 single player, 1 cooperative, 2 any deathmatch, offline bots included.
int ComputeSessionType(bool singlePlayer, bool deathmatch);

// [Doruk-Aksoy] GAMECONF's game mode as Woof maps it: 0 shareware or registered, 1 retail (a fourth episode), 2 commercial.
int ComputeGameMode(bool commercial, bool hasEpisode4);

// [Doruk-Aksoy] The HUD mode for a screen's aspect ratio: compact (1) when narrower than 4:3.
int ComputeHudMode(double aspect);

// [Doruk-Aksoy] Whether every condition holds, an element with none always shown.
bool ComputeSbarConditions(const std::vector<Condition> &conditions, const Facts &facts);

// [Doruk-Aksoy] The value a number or percent element of type shows for param.
int ComputeSbarNumber(int type, int param, const Facts &facts);

// [Doruk-Aksoy] A patch's size and the offsets it carries.
struct PatchSize
{
	int width = 0, height = 0, leftOffset = 0, topOffset = 0;
};

// [Doruk-Aksoy] Where a patch's top-left corner goes for a transform and alignment: its offsets apply on an axis not centred, as Woof draws.
void ComputePatchPlace(int x, int y, const PatchSize &patch, int alignment, int &left, int &top);

// [Doruk-Aksoy] A number font's glyphs: 0 to 9, then minus and percent, each with whether the font has it.
enum Glyph { kGlyphMinus = 10, kGlyphPercent = 11, kGlyphCount = 12 };
struct FontGlyphs
{
	int type = kFontMonoZero;
	PatchSize glyphs[kGlyphCount];
	bool has[kGlyphCount] = {};
};

// [Doruk-Aksoy] One glyph of a number and its top-left corner.
struct GlyphPlace
{
	int glyph, left, top;
};

// [Doruk-Aksoy] The glyphs a number or percent shows for value, clamped to maxLength digits (the minus counting as one), laid out from the transform by alignment.
void ComputeNumberLayout(const FontGlyphs &font, int value, int maxLength, bool percent, int x, int y, int alignment, std::vector<GlyphPlace> &out);

// [Doruk-Aksoy] Doom's armor class from what the player's armor holds: 0 none, 1 green (a third saved), 2 blue (half or more saved).
int ComputeArmorClass(int amount, double savePercent);

}} // namespace zx::sbardef

#endif // ZX_SBARDEF_COMPUTE_H
