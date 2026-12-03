#pragma once

// [Doruk-Aksoy] A_RadiusGive's choices of who receives, as UZDoom makes them (uzdoom@b4f05ee89b, 28622cecaf, 1b1195df6a).
enum RadiusGiveFlagBits
{
	kRgfGiveSelf = 1 << 0,
	kRgfPlayers = 1 << 1,
	kRgfMonsters = 1 << 2,
	kRgfObjects = 1 << 3,
	kRgfVoodoo = 1 << 4,
	kRgfCorpses = 1 << 5,
	kRgfNoTarget = 1 << 6,
	kRgfNoTracer = 1 << 7,
	kRgfNoMaster = 1 << 8,
	kRgfCube = 1 << 9,
	kRgfNoSight = 1 << 10,
	kRgfMissiles = 1 << 11,
	kRgfInclusive = 1 << 12,
	kRgfItems = 1 << 13,
	kRgfKilled = 1 << 14,
	kRgfExFilter = 1 << 15,
	kRgfExSpecies = 1 << 16,
	kRgfEither = 1 << 17,
	kRgfMask = kRgfGiveSelf | kRgfPlayers | kRgfMonsters | kRgfObjects | kRgfVoodoo | kRgfCorpses | kRgfKilled | kRgfMissiles | kRgfItems,
};

// [Doruk-Aksoy] What the glue reads of one thing in range before asking whether it receives.
struct RadiusGiveCandidate
{
	bool isSelf;
	bool isSpectator;
	bool isMissile;
	bool isInventory;
	bool isCorpse;
	bool isKilled;
	bool isAlive;
	bool isPlayer;
	bool isPlayerPawn;
	bool isMonster;
	bool isShootable;
	bool isTarget;
	bool isTracer;
	bool isMaster;
	bool filterPass;
	bool speciesPass;
};

bool ComputeRadiusGiveArgsValid(bool hasInventoryItem, int flags, double distance, double mindist);
bool ComputeRadiusGiveCandidate(int flags, const RadiusGiveCandidate &c);
bool ComputeRadiusGiveInRange(int flags, double dx, double dy, double dz, double distance, double mindist);
bool ComputeRadiusGiveMore(int given, int limit);
