// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-sbardef/computation/sbardef_compute.h"

#include "features/json/computation/jsonread_compute.h"

#include <algorithm>
#include <cstddef>

namespace zx { namespace sbardef {

namespace {

using json::JsonValue;

// [Doruk-Aksoy] Woof's width for a glyph a font lacks, so a missing digit still takes its room.
const int kSpaceWidth = 4;

const char *const kElemNames[] = { "canvas", "graphic", "animation", "face", "facebackground", "number", "percent" };

// [Doruk-Aksoy] An array the spec lets be null or missing but never empty: arr null when absent, false with error when present and empty or no array.
bool ReadOptionalArray(const JsonValue &obj, const char *key, const JsonValue *&arr, std::string &error)
{
	arr = nullptr;
	if (json::ComputeJsonAbsent(obj, key)) return true;
	arr = json::ComputeJsonArray(obj, key);
	if (arr == nullptr || arr->items.empty())
	{
		error = std::string("SBARDEF: ") + key + " is an empty array or no array";
		return false;
	}
	return true;
}

bool ReadInt(const JsonValue &obj, const char *key, int &out)
{
	double v = 0;
	if (!json::ComputeJsonHasNumber(obj, key, v)) return false;
	out = int(v);
	return true;
}

bool ReadElems(const JsonValue *arr, const std::vector<NumberFont> &fonts, std::vector<Elem> &out, std::string &error);

// [Doruk-Aksoy] The fields only one element type has: a graphic's patch, an animation's frames, a number's font and what it shows.
bool ReadTypeFields(const JsonValue &obj, const std::vector<NumberFont> &fonts, Elem &out, std::string &error)
{
	switch (out.type)
	{
	case ElemType::Graphic:
		out.patch = json::ComputeJsonString(obj, "patch");
		if (out.patch.empty())
		{
			error = "SBARDEF: a graphic has no patch";
			return false;
		}
		return true;
	case ElemType::Animation:
	{
		const JsonValue *frames = json::ComputeJsonArray(obj, "frames");
		if (frames == nullptr || frames->items.empty())
		{
			error = "SBARDEF: an animation's frames are not an array of at least one frame";
			return false;
		}
		for (const JsonValue &f : frames->items)
		{
			Frame frame;
			double seconds = 0;
			frame.lump = json::ComputeJsonString(f, "lump");
			if (frame.lump.empty() || !json::ComputeJsonHasNumber(f, "duration", seconds))
			{
				error = "SBARDEF: an animation frame lacks its lump or duration";
				return false;
			}
			frame.tics = ComputeFrameTics(seconds, 35);
			out.frames.push_back(frame);
		}
		out.ticsLeft = out.frames[0].tics;
		return true;
	}
	case ElemType::Number:
	case ElemType::Percent:
	{
		const std::string font = json::ComputeJsonString(obj, "font");
		for (size_t i = 0; i < fonts.size(); ++i)
		{
			if (fonts[i].name == font) out.font = int(i);
		}
		if (out.font < 0)
		{
			error = "SBARDEF: a number's font \"" + font + "\" is no number font";
			return false;
		}
		if (!ReadInt(obj, "type", out.numberType) || !ReadInt(obj, "param", out.param) || !ReadInt(obj, "maxlength", out.maxLength))
		{
			error = "SBARDEF: a number lacks its type, param or maxlength";
			return false;
		}
		return true;
	}
	default:
		return true;
	}
}

// [Doruk-Aksoy] One element from the first member naming a type the spec has, false with skip set when it names none, as Woof leaves out its own extensions.
bool ReadElem(const JsonValue &member, const std::vector<NumberFont> &fonts, Elem &out, bool &skip, std::string &error)
{
	skip = true;
	const JsonValue *obj = nullptr;
	for (size_t i = 0; i < member.members.size() && obj == nullptr; ++i)
	{
		const auto &m = member.members[i];
		for (size_t t = 0; t < sizeof(kElemNames) / sizeof(kElemNames[0]); ++t)
		{
			if (m.first == kElemNames[t] && m.second.kind == JsonValue::Kind::Object)
			{
				obj = &m.second;
				out.type = ElemType(t);
			}
		}
	}
	if (obj == nullptr) return false;
	skip = false;
	if (!ReadInt(*obj, "x", out.x) || !ReadInt(*obj, "y", out.y) || !ReadInt(*obj, "alignment", out.alignment))
	{
		error = "SBARDEF: an element lacks its x, y or alignment";
		return false;
	}
	out.tranmap = !json::ComputeJsonString(*obj, "tranmap").empty();
	out.translation = !json::ComputeJsonString(*obj, "translation").empty();
	const JsonValue *conditions = nullptr;
	if (!ReadOptionalArray(*obj, "conditions", conditions, error)) return false;
	if (conditions != nullptr)
	{
		for (const JsonValue &c : conditions->items)
		{
			Condition cond;
			if (!ReadInt(c, "condition", cond.type))
			{
				error = "SBARDEF: a condition has no condition number";
				return false;
			}
			ReadInt(c, "param", cond.param);
			out.conditions.push_back(cond);
		}
	}
	const JsonValue *children = nullptr;
	if (!ReadOptionalArray(*obj, "children", children, error)) return false;
	if (!ReadTypeFields(*obj, fonts, out, error)) return false;
	return ReadElems(children, fonts, out.children, error);
}

bool ReadElems(const JsonValue *arr, const std::vector<NumberFont> &fonts, std::vector<Elem> &out, std::string &error)
{
	if (arr == nullptr) return true;
	for (const JsonValue &member : arr->items)
	{
		Elem elem;
		bool skip = false;
		if (ReadElem(member, fonts, elem, skip, error)) out.push_back(elem);
		else if (!skip) return false;
	}
	return true;
}

bool ReadFont(const JsonValue &obj, NumberFont &out, std::string &error)
{
	out.name = json::ComputeJsonString(obj, "name");
	out.stem = json::ComputeJsonString(obj, "stem");
	if (out.name.empty() || out.stem.empty() || !ReadInt(obj, "type", out.type) || out.type < kFontMonoZero || out.type > kFontProportional)
	{
		error = "SBARDEF: a number font lacks its name or stem, or its type is not 0, 1 or 2";
		return false;
	}
	return true;
}

bool ReadBar(const JsonValue &obj, const std::vector<NumberFont> &fonts, StatusBar &out, std::string &error)
{
	const JsonValue *full = obj.Find("fullscreenrender");
	if (!ReadInt(obj, "height", out.height) || full == nullptr || full->kind != JsonValue::Kind::Bool)
	{
		error = "SBARDEF: a status bar lacks its height or fullscreenrender";
		return false;
	}
	out.fullscreen = full->boolean;
	out.fillFlat = json::ComputeJsonString(obj, "fillflat");
	const JsonValue *children = nullptr;
	if (!ReadOptionalArray(obj, "children", children, error)) return false;
	return ReadElems(children, fonts, out.children, error);
}

bool ReadAll(const std::string &text, SbarDef &out, std::string &error)
{
	JsonValue doc;
	if (!json::ComputeJsonParse(text, doc, error))
	{
		error = "SBARDEF: " + error;
		return false;
	}
	const JsonValue *data = json::ComputeJsonLumpData(doc, "statusbar");
	if (data == nullptr)
	{
		error = "SBARDEF: not a statusbar lump of version 1";
		return false;
	}
	const JsonValue *fonts = json::ComputeJsonArray(*data, "numberfonts");
	const JsonValue *bars = json::ComputeJsonArray(*data, "statusbars");
	if (fonts == nullptr || fonts->items.empty() || bars == nullptr || bars->items.empty())
	{
		error = "SBARDEF: numberfonts or statusbars is null or empty";
		return false;
	}
	for (const JsonValue &f : fonts->items)
	{
		out.fonts.emplace_back();
		if (!ReadFont(f, out.fonts.back(), error)) return false;
	}
	for (const JsonValue &b : bars->items)
	{
		out.bars.emplace_back();
		if (!ReadBar(b, out.fonts, out.bars.back(), error)) return false;
	}
	return true;
}

int AdjustX(int x, int width, int alignment)
{
	if (alignment & kAlignHMiddle) return x - width / 2;
	if (alignment & kAlignHRight) return x - width;
	return x;
}

int AdjustY(int y, int height, int alignment)
{
	if (alignment & kAlignVMiddle) return y - height / 2;
	if (alignment & kAlignVBottom) return y - height;
	return y;
}

// [Doruk-Aksoy] The offset a patch is drawn back by on one axis: none when centred there or told to ignore it.
int OffsetX(const PatchSize &patch, int alignment)
{
	return (alignment & (kAlignHMiddle | kAlignIgnoreXOffset)) ? 0 : patch.leftOffset;
}

int OffsetY(const PatchSize &patch, int alignment)
{
	return (alignment & (kAlignVMiddle | kAlignIgnoreYOffset)) ? 0 : patch.topOffset;
}

int GlyphWidth(const FontGlyphs &font, int glyph)
{
	return font.has[glyph] ? font.glyphs[glyph].width : kSpaceWidth;
}

// [Doruk-Aksoy] How far a mono font steps per glyph, as Woof measures it: the 0 glyph, or the widest of all twelve.
int MonoWidth(const FontGlyphs &font)
{
	if (font.type == kFontMonoZero) return GlyphWidth(font, 0);
	int widest = 0;
	for (int g = 0; g < kGlyphCount; ++g)
	{
		if (font.has[g]) widest = std::max(widest, font.glyphs[g].width);
	}
	return widest;
}

} // namespace

bool ComputeSbarDefRead(const std::string &text, SbarDef &out, std::string &error)
{
	out = SbarDef();
	if (ReadAll(text, out, error)) return true;
	out = SbarDef();
	return false;
}

bool ComputeSbarDefWins(bool loaded, bool doomGame, int sbardefLump, int sbarinfoLump)
{
	return loaded && doomGame && sbarinfoLump < sbardefLump;
}

int ComputeFrameTics(double seconds, int ticRate)
{
	const double tics = seconds * ticRate;
	return tics < 1 ? 1 : tics > 1e9 ? 1000000000 : int(tics);
}

void ComputeSbarTick(std::vector<Elem> &elems)
{
	for (Elem &e : elems)
	{
		if (e.type == ElemType::Animation && --e.ticsLeft <= 0)
		{
			e.frame = (e.frame + 1) % int(e.frames.size());
			e.ticsLeft = e.frames[e.frame].tics;
		}
		ComputeSbarTick(e.children);
	}
}

int ComputeSbarIndex(int hudState, int barCount)
{
	return std::max(0, std::min(hudState, barCount - 1));
}

int ComputeSbarAmmoIndex(int number)
{
	if (number == kId24FuelAmmo) return kSbarAmmoCount - 1;
	return number >= 0 && number < kSbarAmmoCount - 1 ? number : -1;
}

int ComputeSbarAmmoNumber(int index)
{
	if (index == kSbarAmmoCount - 1) return kId24FuelAmmo;
	return index >= 0 && index < kSbarAmmoCount - 1 ? index : -1;
}

namespace {

bool WeaponOwned(const Facts &facts, int weapon)
{
	return weapon >= 0 && size_t(weapon) < facts.weaponOwned.size() && facts.weaponOwned[weapon];
}

int WeaponAmmoType(const Facts &facts, int weapon)
{
	return weapon >= 0 && size_t(weapon) < facts.weaponAmmoType.size() ? facts.weaponAmmoType[weapon] : -1;
}

int Lookup(const std::vector<int> &values, int index)
{
	return index >= 0 && size_t(index) < values.size() ? values[index] : 0;
}

bool SlotOwned(const Facts &facts, int slot)
{
	return slot >= 0 && slot < 10 && facts.slotOwned[slot];
}

bool ItemOwned(const Facts &facts, int item)
{
	return item >= 0 && item < kItemCount && facts.items[item];
}

// [Doruk-Aksoy] One condition of the spec's table; one it does not number (a Woof extension) holds.
bool ConditionHolds(const Condition &c, const Facts &f)
{
	switch (c.type)
	{
	case 0: return WeaponOwned(f, c.param);
	case 1: return f.selectedWeapon == c.param;
	case 2: return f.selectedWeapon != c.param;
	case 3: return WeaponAmmoType(f, c.param) != -1;
	case 4: return f.selectedHasAmmoType;
	case 5: return f.selectedHasAmmoType && f.selectedAmmoType == c.param;
	case 6: return SlotOwned(f, c.param);
	case 7: return !SlotOwned(f, c.param);
	case 8: return f.selectedSlot == c.param;
	case 9: return f.selectedSlot != c.param;
	case 10: return ItemOwned(f, c.param);
	case 11: return !ItemOwned(f, c.param);
	case 12: return f.featureLevel >= c.param;
	case 13: return f.featureLevel < c.param;
	case 14: return f.sessionType == c.param;
	case 15: return f.sessionType != c.param;
	case 16: return f.gameMode == c.param;
	case 17: return f.gameMode != c.param;
	case 18: return f.hudMode == c.param;
	default: return true;
	}
}

} // namespace

int ComputeSessionType(bool singlePlayer, bool deathmatch)
{
	return deathmatch ? 2 : singlePlayer ? 0 : 1;
}

int ComputeGameMode(bool commercial, bool hasEpisode4)
{
	return commercial ? 2 : hasEpisode4 ? 1 : 0;
}

int ComputeHudMode(double aspect)
{
	// [Doruk-Aksoy] A hair under 4:3, so a 4:3 ratio rounded to float stays standard.
	return aspect < 4.0 / 3.0 - 1e-4 ? 1 : 0;
}

bool ComputeSbarConditions(const std::vector<Condition> &conditions, const Facts &facts)
{
	for (const Condition &c : conditions)
	{
		if (!ConditionHolds(c, facts)) return false;
	}
	return true;
}

int ComputeSbarNumber(int type, int param, const Facts &f)
{
	switch (type)
	{
	case 0: return f.health;
	case 1: return f.armor;
	case 2: return f.frags;
	case 3: return Lookup(f.ammo, ComputeSbarAmmoIndex(param));
	case 4: return f.selectedAmmo;
	case 5: return Lookup(f.maxAmmo, ComputeSbarAmmoIndex(param));
	case 6: return Lookup(f.ammo, ComputeSbarAmmoIndex(WeaponAmmoType(f, param)));
	case 7: return Lookup(f.maxAmmo, ComputeSbarAmmoIndex(WeaponAmmoType(f, param)));
	default: return 0;
	}
}

void ComputePatchPlace(int x, int y, const PatchSize &patch, int alignment, int &left, int &top)
{
	left = AdjustX(x, patch.width, alignment) - OffsetX(patch, alignment);
	top = AdjustY(y, patch.height, alignment) - OffsetY(patch, alignment);
}

void ComputeNumberLayout(const FontGlyphs &font, int value, int maxLength, bool percent, int x, int y, int alignment, std::vector<GlyphPlace> &out)
{
	// [Doruk-Aksoy] Woof's clamp: maxLength digits, one of them the minus when the font has one, so -99 fits a length of 3 and 1000 shows as 999.
	const bool canMinus = value < 0 && font.has[kGlyphMinus];
	const int power = std::max(0, std::min(9, canMinus ? maxLength - 1 : maxLength));
	int largest = 1;
	for (int i = 0; i < power; ++i) largest *= 10;
	largest -= 1;
	value = canMinus ? std::max(-largest, value) : std::max(0, std::min(largest, value));

	// [Doruk-Aksoy] At most a minus, nine digits and a percent, kept on the stack since this runs every frame.
	int glyphs[kGlyphCount];
	int count = 0;
	if (value < 0) glyphs[count++] = kGlyphMinus;
	int digits[10];
	int digitCount = 0;
	for (int rest = value < 0 ? -value : value; rest > 0 || digitCount == 0; rest /= 10) digits[digitCount++] = rest % 10;
	while (digitCount > 0) glyphs[count++] = digits[--digitCount];
	if (percent && font.has[kGlyphPercent]) glyphs[count++] = kGlyphPercent;

	// [Doruk-Aksoy] A mono font steps each glyph by one width, the spec's cursor; the last glyph's own width still counts toward where the number ends.
	const bool mono = font.type != kFontProportional;
	const int monoWidth = MonoWidth(font);
	int total = 0;
	for (int i = 0; i < count; ++i) total += mono ? monoWidth : GlyphWidth(font, glyphs[i]);
	if (mono) total += std::max(0, GlyphWidth(font, glyphs[count - 1]) - monoWidth);

	int maxHeight = 0;
	for (int d = 0; d < 10; ++d)
	{
		if (font.has[d]) maxHeight = std::max(maxHeight, font.glyphs[d].height);
	}

	out.clear();
	int cursor = AdjustX(x, total, alignment);
	const int row = AdjustY(y, maxHeight, alignment);
	for (int i = 0; i < count; ++i)
	{
		const int g = glyphs[i];
		if (font.has[g])
		{
			out.push_back({ g, cursor - OffsetX(font.glyphs[g], alignment), row - OffsetY(font.glyphs[g], alignment) });
		}
		cursor += mono ? monoWidth : GlyphWidth(font, g);
	}
}

int ComputeArmorClass(int amount, double savePercent)
{
	return amount <= 0 ? 0 : savePercent >= 0.5 ? 2 : 1;
}

}} // namespace zx::sbardef
