// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] uzdoom@e88d91289: ID24's interlevel lumps (a map's exitanim and enteranim), read and run without the engine.

#ifndef ZX_INTERLEVEL_COMPUTE_H
#define ZX_INTERLEVEL_COMPUTE_H

#include <string>
#include <vector>

namespace zx { namespace interlevel {

// [Doruk-Aksoy] ID24's condition numbers.
enum Condition
{
	kCondNone = 0,
	kCondGreater = 1,		// the map's number is greater than the parameter
	kCondEqual = 2,			// the map's number is the parameter
	kCondVisited = 3,		// the map numbered by the parameter was visited
	kCondNotSecret = 4,		// the map is no secret map
	kCondSecretVisited = 5,	// some secret map was visited
	kCondTally = 6,			// the tally screen
	kCondEntering = 7,		// the entering screen
};

// [Doruk-Aksoy] A frame type's bits, as ID24 numbers them.
enum FrameType
{
	kFrameInfinite = 0x1,
	kFrameFixed = 0x2,
	kFrameRandom = 0x4,
	kFrameRandomStart = 0x1000,
};

struct ConditionDef
{
	int condition = kCondNone;
	int param = 0;
};

struct Frame
{
	std::string image;
	unsigned type = 0;
	int duration = 0;		// tics
	int maxDuration = 0;	// tics
};

struct Anim
{
	int x = 0;
	int y = 0;
	std::vector<ConditionDef> conditions;
	std::vector<Frame> frames;
};

struct Layer
{
	std::vector<ConditionDef> conditions;
	std::vector<Anim> anims;
};

struct InterlevelDef
{
	std::string music;
	std::string background;
	std::vector<Layer> layers;
};

// [Doruk-Aksoy] Reads an interlevel lump's text, or names what is wrong with it in error, in UZDoom's words.
bool ComputeInterlevelRead(const std::string &text, const std::string &lumpName, int ticRate, InterlevelDef &out, std::string &error);

// [Doruk-Aksoy] A frame's length in tics: rounded, and at least one when the lump asked for any time.
int ComputeInterFrameTics(double seconds, int ticRate);

struct LevelVisit
{
	int levelNum = 0;
	bool visited = false;
};

// [Doruk-Aksoy] What the conditions ask of the intermission, its map being the next one when entering and the last one otherwise.
struct ConditionState
{
	bool tally = false;
	bool haveLevel = false;
	int levelNum = 0;					// the ID24 number when the map has one, else its levelnum
	bool levelSecret = false;
	bool secretVisited = false;
	std::vector<LevelVisit> levels;	// every map's levelnum, in MAPINFO's order
};

bool ComputeInterConditionsMet(const std::vector<ConditionDef> &conditions, const ConditionState &state);

// [Doruk-Aksoy] Where an anim stands: its frame, the tic it next moves on, and whether it moves at all.
struct AnimRun
{
	int ctr = 0;
	int nexttic = 0;
	bool frozen = false;
};

// [Doruk-Aksoy] An anim's first frame and timing; random is any unsigned draw, used only by random frames.
AnimRun ComputeInterAnimStart(const Anim &anim, unsigned random);

// [Doruk-Aksoy] Moves an anim on at the background's tic count bcnt.
void ComputeInterAnimTick(const Anim &anim, AnimRun &run, int bcnt, unsigned random);

// [Doruk-Aksoy] The ID24 number of a map named MAPxx or ExMy, or 0.
int ComputeId24LevelNum(const char *mapName);

// [Doruk-Aksoy] Whether a visited check from map current may count map other: only its own episode's maps when it is an ExMy.
bool ComputeInterSameEpisode(const char *current, const char *other);

}} // namespace zx::interlevel

#endif
