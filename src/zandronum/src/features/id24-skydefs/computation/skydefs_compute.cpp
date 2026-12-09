// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-skydefs/computation/skydefs_compute.h"

#include "features/json/computation/jsonread_compute.h"

#include <cmath>
#include <cstddef>

namespace zx { namespace skydefs {

namespace {

using json::JsonValue;

// [Doruk-Aksoy] Whether key is missing or null, which the spec allows for a part a sky does not have.
bool Absent(const JsonValue &obj, const char *key)
{
	const JsonValue *v = obj.Find(key);
	return v == nullptr || v->kind == JsonValue::Kind::Null;
}

// [Doruk-Aksoy] The number under key into out; false when it is missing or no number.
bool Number(const JsonValue &obj, const char *key, double &out)
{
	const JsonValue *v = obj.Find(key);
	if (v == nullptr || v->kind != JsonValue::Kind::Number) return false;
	out = v->number;
	return true;
}

// [Doruk-Aksoy] A layer's texture and its five numbers, every one of which a sky must give.
bool ReadLayer(const JsonValue &obj, SkyLayerDef &out, std::string &error)
{
	out.name = json::ComputeJsonString(obj, "name");
	if (out.name.empty())
	{
		error = "SKYDEFS: a sky has no texture name";
		return false;
	}
	if (!Number(obj, "mid", out.mid) || !Number(obj, "scrollx", out.scrollx) || !Number(obj, "scrolly", out.scrolly) ||
		!Number(obj, "scalex", out.scalex) || !Number(obj, "scaley", out.scaley))
	{
		error = "SKYDEFS: sky " + out.name + " lacks mid, scrollx, scrolly, scalex or scaley";
		return false;
	}
	return true;
}

// [Doruk-Aksoy] A fire sky's palette of at least one palette index and its positive step time.
bool ReadFire(const JsonValue *fire, SkyDef &out, std::string &error)
{
	const JsonValue *palette = fire != nullptr ? json::ComputeJsonArray(*fire, "palette") : nullptr;
	if (palette == nullptr || palette->items.empty())
	{
		error = "SKYDEFS: fire sky " + out.background.name + " has no palette";
		return false;
	}
	for (const JsonValue &c : palette->items)
	{
		if (c.kind != JsonValue::Kind::Number || c.number < 0 || c.number > 255 || c.number != std::floor(c.number))
		{
			error = "SKYDEFS: fire sky " + out.background.name + " has a palette entry that is no palette index";
			return false;
		}
		out.firePalette.push_back(int(c.number));
	}
	if (!Number(*fire, "updatetime", out.fireUpdateTime) || out.fireUpdateTime <= 0)
	{
		error = "SKYDEFS: fire sky " + out.background.name + " needs an updatetime above zero";
		return false;
	}
	return true;
}

bool ReadSky(const JsonValue &obj, SkyDef &out, std::string &error)
{
	double type = -1;
	if (obj.kind != JsonValue::Kind::Object || !Number(obj, "type", type) || (type != kSkyNormal && type != kSkyFire && type != kSkyWithForeground))
	{
		error = "SKYDEFS: a sky's type is not 0, 1 or 2";
		return false;
	}
	out.type = int(type);
	if (!ReadLayer(obj, out.background, error)) return false;
	if (out.type == kSkyFire)
	{
		const JsonValue *fire = obj.Find("fire");
		if (!ReadFire(fire != nullptr && fire->kind == JsonValue::Kind::Object ? fire : nullptr, out, error)) return false;
	}
	else if (!Absent(obj, "fire"))
	{
		error = "SKYDEFS: sky " + out.background.name + " has fire but is no fire sky";
		return false;
	}
	if (out.type == kSkyWithForeground)
	{
		const JsonValue *fg = obj.Find("foregroundtex");
		if (fg == nullptr || fg->kind != JsonValue::Kind::Object)
		{
			error = "SKYDEFS: sky " + out.background.name + " has no foregroundtex";
			return false;
		}
		return ReadLayer(*fg, out.foreground, error);
	}
	if (!Absent(obj, "foregroundtex"))
	{
		error = "SKYDEFS: sky " + out.background.name + " has a foregroundtex but is no foreground sky";
		return false;
	}
	return true;
}

// [Doruk-Aksoy] The array under key, null when the key is missing or null; false for anything else that is no array of at least one entry.
bool OptionalArray(const JsonValue &data, const char *key, const JsonValue *&out, std::string &error)
{
	out = nullptr;
	if (Absent(data, key)) return true;
	out = json::ComputeJsonArray(data, key);
	if (out != nullptr && !out->items.empty()) return true;
	error = std::string("SKYDEFS: ") + key + " is neither null nor an array of at least one entry";
	return false;
}

// [Doruk-Aksoy] One step of xorshift32, the spread's own random numbers.
uint32_t NextRandom(uint32_t &seed)
{
	seed ^= seed << 13;
	seed ^= seed >> 17;
	seed ^= seed << 5;
	return seed;
}

} // namespace

bool ComputeSkyDefsRead(const std::string &text, SkyDefs &out, std::string &error)
{
	out = SkyDefs();
	JsonValue doc;
	if (!json::ComputeJsonParse(text, doc, error))
	{
		error = "SKYDEFS: " + error;
		return false;
	}
	if (json::ComputeJsonString(doc, "type") != "skydefs" || json::ComputeJsonString(doc, "version").compare(0, 2, "1.") != 0)
	{
		error = "SKYDEFS: not a skydefs lump of version 1";
		return false;
	}
	const JsonValue *data = doc.Find("data");
	if (data == nullptr || data->kind != JsonValue::Kind::Object)
	{
		error = "SKYDEFS: no data";
		return false;
	}
	const JsonValue *skies = nullptr, *flats = nullptr;
	if (!OptionalArray(*data, "skies", skies, error) || !OptionalArray(*data, "flatmapping", flats, error)) return false;
	SkyDefs read;
	for (size_t i = 0; skies != nullptr && i < skies->items.size(); i++)
	{
		SkyDef sky;
		if (!ReadSky(skies->items[i], sky, error)) return false;
		read.skies.push_back(sky);
	}
	for (size_t i = 0; flats != nullptr && i < flats->items.size(); i++)
	{
		FlatMapDef map;
		map.flat = json::ComputeJsonString(flats->items[i], "flat");
		map.sky = json::ComputeJsonString(flats->items[i], "sky");
		if (map.flat.empty() || map.sky.empty())
		{
			error = "SKYDEFS: a flat mapping lacks its flat or its sky";
			return false;
		}
		read.flatMaps.push_back(map);
	}
	out = read;
	return true;
}

int ComputeFireUpdateTics(double seconds, int ticRate)
{
	const int tics = int(seconds * ticRate);
	return tics > 0 ? tics : 1;
}

void ComputeFireInit(FireState &fire, int width, int height, int paletteSize)
{
	fire.width = width > 0 ? width : 0;
	fire.height = height > 0 ? height : 0;
	fire.cells.assign(size_t(fire.width) * fire.height, 0);
	const uint8_t hottest = uint8_t(paletteSize > 0 ? paletteSize - 1 : 0);
	for (int x = 0; x < fire.width && fire.height > 0; x++) fire.cells[size_t(fire.height - 1) * fire.width + x] = hottest;
	for (int i = 0; i < 64; i++) ComputeFireStep(fire);
}

void ComputeFireStep(FireState &fire)
{
	// [Doruk-Aksoy] Column by column as Woof walks it, since a cell's spread reaches its neighbours' columns.
	const int w = fire.width;
	for (int x = 0; x < w; x++)
	{
		for (int y = 1; y < fire.height; y++)
		{
			const int src = y * w + x;
			const uint8_t pixel = fire.cells[src];
			const int above = src - w;
			if (pixel == 0)
			{
				fire.cells[above] = 0;
				continue;
			}
			const int r = int(NextRandom(fire.seed) & 3);
			const int to = above - r + 1;
			if (to >= 0) fire.cells[to] = uint8_t(pixel - (r & 1));
		}
	}
}

int ComputeFireStepsDue(int now, int &next, int updateTics, int cap)
{
	if (updateTics < 1) updateTics = 1;
	if (next - now > updateTics) next = now;
	int steps = 0;
	while (next <= now && steps < cap)
	{
		next += updateTics;
		steps++;
	}
	if (next <= now) next = now + updateTics;
	return steps;
}

void ComputeFirePixels(const FireState &fire, const std::vector<int> &palette, uint8_t *columns)
{
	const int last = int(palette.size()) - 1;
	for (int x = 0; x < fire.width; x++)
	{
		for (int y = 0; y < fire.height; y++)
		{
			int cell = fire.cells[size_t(y) * fire.width + x];
			if (cell > last) cell = last;
			columns[size_t(x) * fire.height + y] = uint8_t(last >= 0 ? palette[cell] : 0);
		}
	}
}

SkyLayerDraw ComputeSkyLayerDraw(const SkyLayerDef &layer, long ms, int texh)
{
	SkyLayerDraw d;
	const double seconds = ms / 1000.0;
	// [Doruk-Aksoy] Horizontal scroll counts texels of the 1024 a turn spans before scalex, as Woof adds it to the view angle.
	d.xOffset = float(std::fmod(seconds * layer.scrollx, 1024.0) * 360.0 / 1024.0);
	const double scrolled = texh > 0 ? std::fmod(seconds * layer.scrolly, double(texh)) : 0.0;
	d.yRaise = float(layer.mid - 100.0 + scrolled);
	// [Doruk-Aksoy] A scale of zero is one, as Woof reads it.
	d.uScale = float(layer.scalex != 0 ? 1.0 / layer.scalex : 1.0);
	d.vScale = float(layer.scaley != 0 ? 1.0 / layer.scaley : 1.0);
	d.wrapV = layer.scrolly != 0;
	return d;
}

}} // namespace zx::skydefs
