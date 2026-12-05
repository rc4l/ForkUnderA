#include "actionparams_compute.h"

#include <algorithm>
#include <cmath>
#include <utility>

SetInventoryPlan ComputeSetInventory(bool held, int heldAmount, int maxAmount, int amount, bool beyondMax)
{
	if (!held)
		return amount <= 0 ? SetInventoryPlan{ kSetInvNoneWanted, 0 } : SetInventoryPlan{ kSetInvGive, amount };
	if (amount == heldAmount)
		return { kSetInvUnchanged, heldAmount };
	if (amount <= 0)
		return { kSetInvTake, heldAmount };
	if (amount < heldAmount)
		return { kSetInvTake, heldAmount - amount };
	if (beyondMax || amount <= maxAmount)
		return { kSetInvRaise, amount };
	return { kSetInvRaise, maxAmount };
}

RadiusDamageSelfSteps ComputeRadiusDamageSelf(int damage, double targetDistance, double distance)
{
	if (!(targetDistance < distance))
		return { false, 0 };
	return { true, damage - int(damage * targetDistance / distance) };
}

int ComputeChaseThreshold(int threshold)
{
	return threshold >= 0 ? threshold : 0;
}

namespace {

const double kPi = 3.14159265358979323846;

// [Doruk-Aksoy] UZDoom's deltaangle: to - from, within -180 and 180.
double DeltaAngle(double from, double to)
{
	double d = std::fmod(to - from, 360.0);
	if (d >= 180.0) d -= 360.0;
	if (d < -180.0) d += 360.0;
	return d;
}

} // namespace

FaceMovementTurn ComputeFaceMovementDirection(double angle, double pitch, double velX, double velY, double velZ, double offset, double angleLimit,
	double pitchLimit, int flags)
{
	FaceMovementTurn turn = { false, false, angle, false, pitch };
	if ((flags & kFmdfNoPitch) && (flags & kFmdfNoAngle))
		return turn;
	turn.acts = true;
	if (!(flags & kFmdfNoAngle) && (velX != 0 || velY != 0))
	{
		const double moving = std::atan2(velY, velX) * 180.0 / kPi;
		const double delta = -DeltaAngle(angle, moving);
		turn.setAngle = true;
		if (angleLimit > 0 && std::fabs(delta) > angleLimit)
			turn.angle = delta < 0 ? angle + angleLimit + offset : angle - angleLimit - offset;
		else
			turn.angle = moving + offset;
	}
	if (!(flags & kFmdfNoPitch))
	{
		const double climbing = -std::atan2(velZ, std::sqrt(velX * velX + velY * velY)) * 180.0 / kPi;
		const double delta = DeltaAngle(pitch, climbing);
		turn.setPitch = true;
		if (pitchLimit > 0 && std::fabs(delta) > pitchLimit)
			turn.pitch = delta > 0 ? pitch - std::min(pitchLimit, delta) : pitch + std::min(pitchLimit, -delta);
		else
			turn.pitch = climbing;
	}
	return turn;
}

SoundSlotRange ComputeStopSoundsRange(int chanmin, int chanmax)
{
	if (chanmin == 0 && chanmax == 0)
		return { 0, 7 };
	if (chanmax < chanmin)
		std::swap(chanmin, chanmax);
	return { std::max(chanmin, 0), std::min(chanmax, 7) };
}

bool ComputeSetsMugShot(bool needsLocalView, bool viewsFromActor)
{
	return !needsLocalView || viewsFromActor;
}

float ComputeFlashFaderEndAlpha(float alpha2, bool terminate)
{
	return terminate ? 0.f : alpha2;
}

bool ComputeBlendKeepsFirstColor(int color2Alpha, float alpha2)
{
	return color2Alpha == 0 && alpha2 == 0.f;
}

SpriteFrameCopy ComputeCopySpriteFrame(bool haveFrom, bool haveTo, bool same, int flags)
{
	const bool sprite = !(flags & kCpsfNoSprite), frame = !(flags & kCpsfNoFrame);
	if (!haveFrom || !haveTo || same || (!sprite && !frame))
		return { false, false, false };
	return { true, sprite, frame };
}

int ComputeTossAmount(int held, int amt)
{
	if (held <= 0 || amt == 0)
		return 0;
	return std::min(std::max(amt, 1), held);
}

CoinToss ComputeCoinToss(int held, int amt, bool keepDepleted)
{
	if (held <= 0 || amt == 0)
		return { kCoinTossNone, 0, 0 };
	if (amt < 0)
		amt = held >= 50 ? 50 : held >= 25 ? 25 : held >= 10 ? 10 : 1;
	amt = std::min(amt, held);
	if (amt > 25)
		return { kCoinTossGold50, amt, amt };
	// [Doruk-Aksoy] UZDoom takes a whole 25 or 10 piece here even from fewer coins; a piece bigger than what is held steps down instead.
	if (amt > 10 && held >= 25)
		return { kCoinTossGold25, 25, 0 };
	if (amt > 1 && held >= 10)
		return { kCoinTossGold10, 10, 0 };
	if (held > 1 || keepDepleted)
		return { kCoinTossCoin, 1, 0 };
	return { kCoinTossSelf, 1, 0 };
}

int ComputeSetPitchClamp(int pitch, bool player, int flags, int lo, int hi)
{
	if (!player && !(flags & kSpfForceClamp))
		return pitch;
	return std::min(std::max(pitch, lo), hi);
}

int ComputeChannelPitch(float rate)
{
	const float scaled = rate * 128.f;
	if (!(scaled >= 1.f))
		return 1;
	return scaled >= 32767.f ? 32767 : static_cast<int>(scaled);
}

int ComputeStartSoundPitch(float rate)
{
	return rate > 0.f ? ComputeChannelPitch(rate) : -1;
}

int ComputeChannelPitchFromWire(int pitch)
{
	return std::min(std::max(pitch, 1), 32767);
}

float ComputeStartTimeFromWire(float seconds)
{
	if (!(seconds > 0.f))
		return 0.f;
	return std::min(seconds, 86400.f);
}
