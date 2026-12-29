// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/id24-finale/computation/finale_compute.h"

#include "features/json/computation/jsonread_compute.h"

#include <algorithm>
#include <cstddef>

namespace zx { namespace id24finale {

namespace {

using json::JsonValue;

// [Doruk-Aksoy] The object under key, or null when it is missing or no object.
const JsonValue *Object(const JsonValue &obj, const char *key)
{
	const JsonValue *v = obj.Find(key);
	return v != nullptr && v->kind == JsonValue::Kind::Object ? v : nullptr;
}

// [Doruk-Aksoy] A member's integer, or 0 when it is missing or no number.
int Integer(const JsonValue &obj, const char *key)
{
	return int(json::ComputeJsonNumber(obj, key));
}

// [Doruk-Aksoy] One frame: a sprite lump it must name, its seconds as tics (one when not given) and its sound and mirroring.
bool ReadFrame(const JsonValue &obj, int ticRate, FinaleFrame &out, std::string &error)
{
	out.lump = json::ComputeJsonString(obj, "lump");
	if (out.lump.empty())
	{
		error = "finale: a cast frame names no lump";
		return false;
	}
	double seconds = 0;
	out.tics = json::ComputeJsonHasNumber(obj, "duration", seconds) ? ComputeFinaleFrameTics(seconds, ticRate) : 1;
	out.sound = Integer(obj, "sound");
	out.flipped = json::ComputeJsonBool(obj, "flipped", false);
	return true;
}

// [Doruk-Aksoy] The frames under key, of which a cast member needs at least one.
bool ReadFrames(const JsonValue &member, const char *key, int ticRate, std::vector<FinaleFrame> &out, std::string &error)
{
	const JsonValue *frames = json::ComputeJsonArray(member, key);
	if (frames == nullptr || frames->items.empty())
	{
		error = std::string("finale: cast member ") + json::ComputeJsonString(member, "name") + " has no " + key;
		return false;
	}
	for (const JsonValue &f : frames->items)
	{
		FinaleFrame frame;
		if (!ReadFrame(f, ticRate, frame, error)) return false;
		out.push_back(frame);
	}
	return true;
}

// [Doruk-Aksoy] The cast, under castanims as id's lumps and Woof! have it or castmembers as the 0.99 spec names it.
bool ReadCast(const JsonValue *call, int ticRate, FinaleDef &out, std::string &error)
{
	const JsonValue *members = call != nullptr ? json::ComputeJsonArray(*call, "castanims") : nullptr;
	if (members == nullptr && call != nullptr) members = json::ComputeJsonArray(*call, "castmembers");
	if (members == nullptr || members->items.empty())
	{
		error = "finale: a cast roll call has no cast members";
		return false;
	}
	for (const JsonValue &m : members->items)
	{
		CastMember member;
		member.name = json::ComputeJsonString(m, "name");
		member.alertSound = Integer(m, "alertsound");
		if (!ReadFrames(m, "aliveframes", ticRate, member.alive, error) || !ReadFrames(m, "deathframes", ticRate, member.death, error)) return false;
		out.cast.push_back(member);
	}
	return true;
}

// [Doruk-Aksoy] The bunny scroller's stitched picture, which it cannot scroll without, and its overlay.
bool ReadBunny(const JsonValue *bunny, FinaleDef &out, std::string &error)
{
	out.bunny.stitchImage = bunny != nullptr ? json::ComputeJsonString(*bunny, "stitchimage") : std::string();
	if (out.bunny.stitchImage.empty())
	{
		error = "finale: a bunny scroller has no stitchimage";
		return false;
	}
	out.bunny.overlay = json::ComputeJsonString(*bunny, "overlay");
	out.bunny.overlayCount = Integer(*bunny, "overlaycount");
	out.bunny.overlaySound = Integer(*bunny, "overlaysound");
	out.bunny.overlayX = Integer(*bunny, "overlayx");
	out.bunny.overlayY = Integer(*bunny, "overlayy");
	return true;
}

// [Doruk-Aksoy] The step past a frame: a sound when it has one.
CastSounds Enter(const FinaleFrame &frame, CastState &state, CastSounds sounds)
{
	state.ticsLeft = frame.tics;
	if (frame.sound > 0) sounds.sound[sounds.count++] = frame.sound;
	return sounds;
}

} // namespace

int ComputeFinaleFrameTics(double seconds, int ticRate)
{
	return std::max(1, int(seconds * double(ticRate)));
}

bool ComputeFinaleRead(const std::string &text, int ticRate, FinaleDef &out, std::string &error)
{
	out = FinaleDef();
	JsonValue doc;
	if (!json::ComputeJsonParse(text, doc, error))
	{
		error = "finale: " + error;
		return false;
	}
	const JsonValue *data = json::ComputeJsonLumpData(doc, "finale");
	if (data == nullptr)
	{
		error = "finale: not a finale lump of version 1 with a data object";
		return false;
	}
	FinaleDef read;
	double type = kFinaleArt;
	if (!json::ComputeJsonAbsent(*data, "type") && (!json::ComputeJsonHasNumber(*data, "type", type) || (type != kFinaleArt && type != kFinaleBunny && type != kFinaleCast)))
	{
		error = "finale: its type is not 0, 1 or 2";
		return false;
	}
	read.type = int(type);
	read.music = json::ComputeJsonString(*data, "music");
	read.background = json::ComputeJsonString(*data, "background");
	if (read.music.empty() || read.background.empty())
	{
		error = "finale: it lacks its music or its background";
		return false;
	}
	// [Doruk-Aksoy] The spec loops an art screen's and a cast call's music and plays a bunny's once; id's musicloops says otherwise.
	read.musicLoops = json::ComputeJsonBool(*data, "musicloops", read.type != kFinaleBunny);
	read.doNextMap = json::ComputeJsonBool(*data, "donextmap", false);
	if (read.type != kFinaleBunny && !json::ComputeJsonAbsent(*data, "bunny"))
	{
		error = "finale: it has a bunny but is no bunny scroller";
		return false;
	}
	if (read.type != kFinaleCast && !json::ComputeJsonAbsent(*data, "castrollcall"))
	{
		error = "finale: it has a castrollcall but is no cast roll call";
		return false;
	}
	if (read.type == kFinaleBunny && !ReadBunny(Object(*data, "bunny"), read, error)) return false;
	if (read.type == kFinaleCast && !ReadCast(Object(*data, "castrollcall"), ticRate, read, error)) return false;
	out = read;
	return true;
}

std::string ComputeBunnyOverlayName(const std::string &mask, int index)
{
	size_t at = mask.find("%d");
	if (at == std::string::npos) at = mask.find("%i");
	if (at == std::string::npos) return mask;
	return mask.substr(0, at) + std::to_string(index) + mask.substr(at + 2);
}

CastSounds ComputeCastStart(const CastMember &member, CastState &state)
{
	state = CastState();
	CastSounds sounds;
	if (member.alertSound > 0) sounds.sound[sounds.count++] = member.alertSound;
	return Enter(member.alive[0], state, sounds);
}

CastSounds ComputeCastTick(const CastMember &member, CastState &state)
{
	if (state.done || --state.ticsLeft > 0) return CastSounds();
	if (state.alive)
	{
		state.frame = (state.frame + 1) % member.alive.size();
		return Enter(member.alive[state.frame], state, CastSounds());
	}
	if (state.frame + 1 >= member.death.size())
	{
		state.done = true;
		return CastSounds();
	}
	return Enter(member.death[++state.frame], state, CastSounds());
}

CastSounds ComputeCastKill(const CastMember &member, CastState &state)
{
	if (!state.alive) return CastSounds();
	state.alive = false;
	state.frame = 0;
	return Enter(member.death[0], state, CastSounds());
}

bool ComputeNextMapFinalePlays(bool hasFinale, bool ending, bool singlePlayer, bool secretExit, bool suppressed)
{
	return hasFinale && !ending && singlePlayer && !secretExit && !suppressed;
}

}} // namespace zx::id24finale
