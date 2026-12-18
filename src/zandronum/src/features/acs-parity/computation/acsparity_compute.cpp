// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-parity/computation/acsparity_compute.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>

namespace zx { namespace acsparity {

namespace {

// [Doruk-Aksoy] The means-of-death numbers sectors keep their damage type as, and the damage types they name.
struct ModName
{
	int mod;
	const char* name;
};
constexpr ModName kMods[] = {
	{ 9, "BFGSplash" }, { 12, "Drowning" }, { 13, "Slime" }, { 14, "Fire" }, { 15, "Crush" }, { 16, "Telefrag" }, { 17, "Falling" },
	{ 18, "Suicide" }, { 20, "Exit" }, { 22, "Melee" }, { 23, "Railgun" }, { 24, "Ice" }, { 25, "Disintegrate" }, { 26, "Poison" },
	{ 27, "Electric" }, { 1000, "Massacre" },
};

constexpr uint32_t kFracMask = 0xFFFF;
constexpr uint32_t kHalf = 0x8000;

// [Doruk-Aksoy] Unsigned so a value at the top of the range wraps, as UZDoom's int arithmetic does on every compiler it ships with.
int32_t Wrap(uint32_t x)
{
	return static_cast<int32_t>(x);
}

} // namespace

const char* ComputeModDamageType(int mod)
{
	for (const ModName& m : kMods)
		if (m.mod == mod)
			return m.name;
	return nullptr;
}

int32_t ComputeFixedFloor(int32_t x)
{
	return Wrap(static_cast<uint32_t>(x) & ~kFracMask);
}

int32_t ComputeFixedRound(int32_t x)
{
	return Wrap((static_cast<uint32_t>(x) + kHalf) & ~kFracMask);
}

int32_t ComputeFixedCeil(int32_t x)
{
	return Wrap((static_cast<uint32_t>(x) + kFracMask) & ~kFracMask);
}

int32_t ComputeFixedFromDouble(double units)
{
	const double scaled = std::nearbyint(units * 65536.0);
	if (!(scaled > INT32_MIN))
		return INT32_MIN;
	if (scaled >= INT32_MAX)
		return INT32_MAX;
	return static_cast<int32_t>(scaled);
}

double ComputeLineCoord(int axis, double v1x, double v1y, double dx, double dy, double along, double offset)
{
	const double start = axis == 0 ? v1x : v1y;
	double result = start + (axis == 0 ? dx : dy) * along;
	const double length = std::hypot(dx, dy);
	if (offset != 0 && length != 0)
		result += (axis == 0 ? dy : -dx) / length * offset;
	return result;
}

bool ComputeNetIdValid(int32_t id)
{
	return id > 0 && id <= 0xFFFF;
}

bool ComputeClientMayDamage(bool inClientMode, bool clientSideOnly)
{
	return !inClientMode || clientSideOnly;
}

bool ComputeProximityInRange(const ProximityPoint& ref, const ProximityPoint& mo, double distance, int flags)
{
	if (std::hypot(mo.x - ref.x, mo.y - ref.y) >= distance)
		return false;
	if (flags & kCpxNoZ)
		return true;
	return ref.z > mo.z ? ref.z - mo.top < distance : mo.z - ref.top < distance;
}

bool ComputeProximityLifeCounts(bool killed, int flags)
{
	return killed ? (flags & (kCpxCountDead | kCpxDeadOnly)) != 0 : !(flags & kCpxDeadOnly);
}

int ComputeProximityResult(int counter, int count, int flags, bool stoppedEarly)
{
	if (stoppedEarly)
		return (flags & (kCpxLessOrEqual | kCpxExact)) ? 0 : 1;
	if (counter == count)
		return 1;
	if (counter < count)
		return ((flags & kCpxLessOrEqual) && !(flags & kCpxExact)) ? 1 : 0;
	return 0;
}

InventoryKind ComputeInventoryKind(const char* type)
{
	if (type == nullptr)
		return kInventoryItem;
	const auto same = [type](const char* name) {
		size_t i = 0;
		for (; type[i] != 0 && name[i] != 0; ++i)
			if (std::tolower(static_cast<unsigned char>(type[i])) != std::tolower(static_cast<unsigned char>(name[i])))
				return false;
		return type[i] == name[i];
	};
	if (same("Armor"))
		return kInventoryArmor;
	if (same("Health"))
		return kInventoryHealth;
	return kInventoryItem;
}

int ComputeInventoryAmount(const InventoryState& state, bool max)
{
	if (max)
	{
		if (state.held)
			return state.maxAmount;
		if (state.isInventory)
			return state.defaultMax;
	}
	return state.held ? state.amount : 0;
}

int32_t ComputeSeeBlocksStore(int32_t value)
{
	return int32_t(uint32_t(value) ^ 0x80000000u);
}

int32_t ComputeSeeBlocksRead(int32_t stored, int32_t classDefault)
{
	return stored == 0 ? classDefault : int32_t(uint32_t(stored) ^ 0x80000000u);
}

int32_t ComputeSeeBlocksSearch(int32_t blocks)
{
	if (blocks < 0)
		return 0;
	return blocks > kMaxFriendlySeeBlocks ? kMaxFriendlySeeBlocks : blocks;
}

int64_t ComputeWaterDepth(const WaterDepthIn &in)
{
	int64_t depth = 0;
	if (in.underwater)
		depth = in.height;
	else if (in.heightSec)
	{
		if (in.heightSecWater)
		{
			depth = in.heightSecFloor - in.z;
			if (depth <= 0 && !in.fakeFloorOnly && in.z + in.height > in.heightSecCeiling)
				depth = in.height;
		}
	}
	else if (in.swimFloor)
		depth = in.swimTop - in.z;
	return depth < 0 ? 0 : depth;
}

TeamScoreKind ComputeTeamScoreKind(bool earnsFrags, bool earnsWins)
{
	if (earnsFrags)
		return kTeamScoreFrags;
	return earnsWins ? kTeamScoreWins : kTeamScorePoints;
}

int ComputeSectorTerrain(int own, int flat)
{
	return own >= 0 ? own : flat;
}

bool ComputeTerrainPlane(int plane)
{
	return plane == 0 || plane == 1;
}

int ComputeThingFloorTerrain(bool onSectorFloor, int sectorTerrain, int modelTerrain, int floorPicTerrain)
{
	if (onSectorFloor)
		return sectorTerrain;
	return modelTerrain >= 0 ? modelTerrain : floorPicTerrain;
}

float ComputeFadeFromTtl(int ttl)
{
	return 1.f / ttl;
}

ParticleSpawn ComputeAcsParticle(const int32_t *args, int count)
{
	const auto arg = [args, count](int i, int32_t fallback) { return count > i ? args[i] : fallback; };
	ParticleSpawn p;
	p.color = arg(0, 0) & 0xFFFFFF;
	p.bright = arg(1, 0) != 0;
	const int lifetime = std::max(0, std::min(255, int(arg(2, 35))));
	const double size = std::fabs(double(arg(3, 1)));
	for (int k = 0; k < 3; k++)
	{
		p.pos[k] = arg(4 + k, 0);
		p.vel[k] = arg(7 + k, 0);
		p.acc[k] = arg(10 + k, 0);
	}
	const int startalpha = std::max(0, std::min(255, int(arg(13, 255))));
	const int fadestep = std::max(-1, std::min(255, int(arg(14, -1))));
	const double endsize = arg(15, -1);
	p.spawn = lifetime != 0;
	p.ttl = lifetime;
	p.alpha = float(startalpha / 255.);
	// [Doruk-Aksoy] UZDoom passes the end size where P_SpawnParticle takes the fade step, and the fade step / 255 where it takes the size step.
	p.fadestep = endsize < 0 ? (lifetime != 0 ? ComputeFadeFromTtl(lifetime) : 0.f) : float(endsize);
	p.size = float(size);
	p.sizestep = float(fadestep / 255.);
	return p;
}

// [Doruk-Aksoy] Map units as 16.16 raw, held within an ACS fixed's range.
static int32_t ParticleRaw(double units)
{
	return int32_t(std::lround(std::max(-32767.0, std::min(32767.0, units)) * 65536.0));
}

ParticleSpawn ComputeActorParticle(const ActorParticleArgs &args, double actorAngle)
{
	ParticleSpawn p;
	p.spawn = args.lifetime != 0;
	p.ttl = p.spawn ? std::max(1, std::min(255, args.lifetime)) : 0;
	p.color = args.color & 0xFFFFFF;
	p.bright = (args.flags & kSpfFullBright) != 0;
	p.notimefreeze = (args.flags & kSpfNoTimeFreeze) != 0;
	p.alpha = float(std::max(0.0, std::min(1.0, args.startalpha)));
	p.fadestep = args.fadestep < 0 ? (p.spawn ? ComputeFadeFromTtl(p.ttl) : 0.f) : float(std::min(1.0, args.fadestep));
	p.size = float(std::fabs(args.size));
	p.sizestep = float(args.sizestep);
	const double angle = (args.angle + ((args.flags & kSpfRelAng) ? actorAngle : 0)) * (3.14159265358979323846 / 180.0);
	const double c = std::cos(angle), s = std::sin(angle);
	// [Doruk-Aksoy] In relative mode a negative y is to the left, the inverse of absolute mode, as A_SpawnItemEx turns it.
	const auto place = [c, s](const double *in, int32_t *out, bool relative) {
		out[0] = ParticleRaw(relative ? in[0] * c + in[1] * s : in[0]);
		out[1] = ParticleRaw(relative ? in[0] * s - in[1] * c : in[1]);
		out[2] = ParticleRaw(in[2]);
	};
	place(args.off, p.pos, (args.flags & kSpfRelPos) != 0);
	place(args.vel, p.vel, (args.flags & kSpfRelVel) != 0);
	place(args.acc, p.acc, (args.flags & kSpfRelAccel) != 0);
	return p;
}

bool ComputeParticleHeld(bool levelFrozen, bool notimefreeze)
{
	return levelFrozen && !notimefreeze;
}

bool ComputeParticleTic(ParticleLife &life)
{
	life.alpha -= life.fadestep;
	if (life.alpha > 1.0f)
		life.alpha = 1.0f;
	life.size += life.sizestep;
	return life.alpha <= 0 || --life.ttl <= 0 || life.size <= 0;
}

ParticleLife ComputeRailSpiralLife(int duration)
{
	const int spiralduration = duration == 0 ? 35 : duration;
	return { 1.f, ComputeFadeFromTtl(spiralduration), 3.f, 0.f, spiralduration };
}

bool ComputeSendsParticle(double dx, double dy, double dz, int sentThisTic)
{
	return sentThisTic < kParticlesPerTic && dx * dx + dy * dy + dz * dz <= kParticleSendRange * kParticleSendRange;
}

}} // namespace zx::acsparity
