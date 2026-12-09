// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mapinfo-id24-interlevel/computation/interlevel_compute.h"

#include "features/json/computation/jsonread_compute.h"

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>

namespace zx { namespace interlevel {

namespace {

using json::JsonValue;

// [Doruk-Aksoy] A member's string, or empty when it is missing or no string.
std::string StringOf(const JsonValue &obj, const char *key)
{
	const JsonValue *v = obj.Find(key);
	return v != nullptr && v->kind == JsonValue::Kind::String ? v->text : std::string();
}

// [Doruk-Aksoy] A member's number, or 0 when it is missing or no number.
double NumberOf(const JsonValue &obj, const char *key)
{
	const JsonValue *v = obj.Find(key);
	return v != nullptr && v->kind == JsonValue::Kind::Number ? v->number : 0;
}

// [Doruk-Aksoy] The array under key, or null when the key is missing, null or no array, as UZDoom skips each of those.
const JsonValue *ArrayOf(const JsonValue &obj, const char *key)
{
	const JsonValue *v = obj.Find(key);
	return v != nullptr && v->kind == JsonValue::Kind::Array ? v : nullptr;
}

// [Doruk-Aksoy] Reads a conditions array, whose object entries each give a condition and its parameter.
bool ReadConditions(const JsonValue *arr, std::vector<ConditionDef> &out, std::string &error, const std::string &where)
{
	if (arr == nullptr) return true;
	if (arr->items.empty())
	{
		error = "Condition array empty and not null for " + where;
		return false;
	}
	for (const auto &c : arr->items)
	{
		if (c.kind != JsonValue::Kind::Object) continue;
		ConditionDef d;
		d.condition = int(NumberOf(c, "condition"));
		d.param = int(NumberOf(c, "param"));
		out.push_back(d);
	}
	return true;
}

// [Doruk-Aksoy] Reads an anim's frames, each a picture and how long it shows.
bool ReadFrames(const JsonValue &a, Anim &anim, int ticRate, std::string &error, const std::string &where)
{
	const JsonValue *frames = ArrayOf(a, "frames");
	if (frames == nullptr || frames->items.empty())
	{
		error = "No frames defined for " + where;
		return false;
	}
	for (const auto &f : frames->items)
	{
		if (f.kind != JsonValue::Kind::Object) continue;
		Frame frame;
		frame.type = unsigned(NumberOf(f, "type"));
		frame.duration = ComputeInterFrameTics(NumberOf(f, "duration"), ticRate);
		frame.maxDuration = ComputeInterFrameTics(NumberOf(f, "maxduration"), ticRate);
		frame.image = StringOf(f, "image");
		if (frame.image.empty())
		{
			error = "No image defined for frame " + std::to_string(anim.frames.size() + 1) + ", " + where;
			return false;
		}
		anim.frames.push_back(frame);
	}
	return true;
}

// [Doruk-Aksoy] A draw in [0, n), or 0 when n leaves no room, where UZDoom divides by zero.
int Below(unsigned random, int n)
{
	return n > 0 ? int(random % unsigned(n)) : 0;
}

} // namespace

int ComputeInterFrameTics(double seconds, int ticRate)
{
	int tics = int(std::round(seconds * double(ticRate)));
	if (tics <= 0 && seconds > 0.0) tics = 1;
	return tics;
}

bool ComputeInterlevelRead(const std::string &text, const std::string &lumpName, int ticRate, InterlevelDef &out, std::string &error)
{
	out = InterlevelDef();
	JsonValue doc;
	if (!json::ComputeJsonParse(text, doc, error))
		return false;
	if (StringOf(doc, "type") != "interlevel")
	{
		error = "Interlevel lump " + lumpName + " is not interlevel!";
		return false;
	}
	const JsonValue *data = doc.Find("data");
	if (data == nullptr || data->kind != JsonValue::Kind::Object)
	{
		error = "No data in intermission animation " + lumpName + "!";
		return false;
	}

	out.music = StringOf(*data, "music");
	if (out.music.empty())
	{
		error = "No music lump specified for intermission animation " + lumpName + "!";
		return false;
	}
	out.background = StringOf(*data, "backgroundimage");
	if (out.background.empty())
	{
		error = "No background image specified for intermission animation " + lumpName + "!";
		return false;
	}

	const JsonValue *layers = ArrayOf(*data, "layers");
	if (layers == nullptr) return true;
	if (layers->items.empty())
	{
		error = "Zero-length 'layers' array in " + lumpName;
		return false;
	}
	for (const auto &l : layers->items)
	{
		if (l.kind != JsonValue::Kind::Object) continue;
		out.layers.emplace_back();
		Layer &layer = out.layers.back();
		const std::string inLayer = "layer " + std::to_string(out.layers.size()) + " in lump " + lumpName;
		if (!ReadConditions(ArrayOf(l, "conditions"), layer.conditions, error, inLayer))
			return false;

		const JsonValue *anims = ArrayOf(l, "anims");
		if (anims == nullptr) continue;
		if (anims->items.empty())
		{
			error = "No animations defined for " + inLayer;
			return false;
		}
		for (const auto &a : anims->items)
		{
			if (a.kind != JsonValue::Kind::Object) continue;
			layer.anims.emplace_back();
			Anim &anim = layer.anims.back();
			const std::string inAnim = "anim " + std::to_string(layer.anims.size()) + ", " + inLayer;
			anim.x = int(NumberOf(a, "x"));
			anim.y = int(NumberOf(a, "y"));
			if (!ReadConditions(ArrayOf(a, "conditions"), anim.conditions, error, inAnim))
				return false;
			if (!ReadFrames(a, anim, ticRate, error, inAnim))
				return false;
		}
	}
	return true;
}

bool ComputeInterConditionsMet(const std::vector<ConditionDef> &conditions, const ConditionState &state)
{
	for (const auto &c : conditions)
	{
		switch (c.condition)
		{
		case kCondGreater:
			if (!state.haveLevel || state.levelNum <= c.param) return false;
			break;
		case kCondEqual:
			if (!state.haveLevel || state.levelNum != c.param) return false;
			break;
		case kCondVisited:
		{
			// [Doruk-Aksoy] The first map with that levelnum answers, as FindLevelByNum finds it.
			const LevelVisit *found = nullptr;
			for (const auto &l : state.levels)
				if (l.levelNum == c.param) { found = &l; break; }
			if (found == nullptr || !found->visited) return false;
			break;
		}
		case kCondNotSecret:
			if (!state.haveLevel || state.levelSecret) return false;
			break;
		case kCondSecretVisited:
			if (!state.secretVisited) return false;
			break;
		case kCondTally:
			if (!state.tally) return false;
			break;
		case kCondEntering:
			if (state.tally) return false;
			break;
		default:
			break;
		}
	}
	return true;
}

AnimRun ComputeInterAnimStart(const Anim &anim, unsigned random)
{
	AnimRun run;
	if (anim.frames.empty()) return run;
	const Frame &f = anim.frames[0];
	if (f.type & kFrameRandomStart)
	{
		run.nexttic = 1 + Below(random, f.duration);
		return run;
	}
	switch (f.type)
	{
	case kFrameInfinite:
		run.frozen = true;
		break;
	case kFrameRandom:
		run.nexttic = 1 + Below(random, f.maxDuration - f.duration + 1) + f.duration;
		break;
	case kFrameFixed:
		run.nexttic = 1 + f.duration;
		break;
	default:
		break;
	}
	return run;
}

void ComputeInterAnimTick(const Anim &anim, AnimRun &run, int bcnt, unsigned random)
{
	if (run.frozen || anim.frames.empty() || bcnt < run.nexttic) return;
	run.ctr = (run.ctr + 1) % int(anim.frames.size());
	const Frame &f = anim.frames[run.ctr];
	switch (f.type & 0x7)
	{
	case kFrameInfinite:
		run.frozen = true;
		break;
	case kFrameRandom:
		run.nexttic = bcnt + Below(random, f.maxDuration - f.duration + 1) + f.duration;
		break;
	case kFrameFixed:
		run.nexttic = bcnt + f.duration;
		break;
	default:
		break;
	}
}

int ComputeId24LevelNum(const char *mapName)
{
	const size_t len = std::strlen(mapName);
	if ((mapName[0] == 'M' || mapName[0] == 'm') && (mapName[1] == 'A' || mapName[1] == 'a') &&
		(mapName[2] == 'P' || mapName[2] == 'p') && len <= 5)
	{
		const int num = std::atoi(mapName + 3);
		return num >= 1 && num <= 99 ? num : 0;
	}
	if (len == 4 && mapName[0] == 'E' && mapName[1] >= '0' && mapName[1] <= '9' && mapName[2] == 'M' &&
		mapName[3] >= '0' && mapName[3] <= '9')
		return mapName[3] - '0';
	return 0;
}

bool ComputeInterSameEpisode(const char *current, const char *other)
{
	if (std::strlen(current) != 4 || current[0] != 'E' || current[2] != 'M') return true;
	return other[0] == 'E' && other[1] == current[1];
}

}} // namespace zx::interlevel
