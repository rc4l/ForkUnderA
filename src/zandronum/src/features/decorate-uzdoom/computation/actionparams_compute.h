#pragma once

// [Doruk-Aksoy] The choices UZDoom's newer inventory, damage and monster actions make, apart from the engine.
enum SetInventoryStep
{
	kSetInvUnchanged,
	kSetInvTake,
	kSetInvRaise,
	kSetInvNoneWanted,
	kSetInvGive,
};

// [Doruk-Aksoy] What A_SetInventory does, and the amount it takes, raises to or gives.
struct SetInventoryPlan
{
	SetInventoryStep step;
	int amount;
};

enum RadiusDamageSelfFlagBits
{
	kRdsfBfgDamage = 1,
};

// [Doruk-Aksoy] Whether A_RadiusDamageSelf's target is near enough, and the damage steps left after its distance's share.
struct RadiusDamageSelfSteps
{
	bool inRange;
	int steps;
};

SetInventoryPlan ComputeSetInventory(bool held, int heldAmount, int maxAmount, int amount, bool beyondMax);
RadiusDamageSelfSteps ComputeRadiusDamageSelf(int damage, double targetDistance, double distance);

// [Doruk-Aksoy] The threshold A_SetChaseThreshold stores, a negative one floored at 0.
int ComputeChaseThreshold(int threshold);

enum FaceMovementFlagBits
{
	kFmdfNoPitch = 1,
	kFmdfInterpolate = 2,
	kFmdfNoAngle = 4,
};

// [Doruk-Aksoy] What A_FaceMovementDirection turns to, in degrees: whether it acts, and each of angle and pitch it sets.
struct FaceMovementTurn
{
	bool acts;
	bool setAngle;
	double angle;
	bool setPitch;
	double pitch;
};

// [Doruk-Aksoy] UZDoom's A_FaceMovementDirection on an actor facing angle and pitch moving by vel, each turn bounded by its limit when above 0.
FaceMovementTurn ComputeFaceMovementDirection(double angle, double pitch, double velX, double velY, double velZ, double offset, double angleLimit,
	double pitchLimit, int flags);

// [Doruk-Aksoy] The sound slots A_StopSounds stops, lowest to highest of 0..7; every slot when both ends are 0, none when the range misses them.
struct SoundSlotRange
{
	int first;
	int last;
};

SoundSlotRange ComputeStopSoundsRange(int chanmin, int chanmax);

// [Doruk-Aksoy] Whether a mugshot change reaches a player: always unless its caller needs the player to view from the actor, as UZDoom's do.
bool ComputeSetsMugShot(bool needsLocalView, bool viewsFromActor);

// [Doruk-Aksoy] The alpha an ending fade leaves: none for A_SetBlend's, which UZDoom cancels, and the second alpha for an ACS fade's.
float ComputeFlashFaderEndAlpha(float alpha2, bool terminate);

// [Doruk-Aksoy] Whether A_SetBlend fades toward its first colour: when no second colour is given and it fades out, as Zandronum's always did.
bool ComputeBlendKeepsFirstColor(int color2Alpha, float alpha2);

enum CopySpriteFrameFlagBits
{
	kCpsfNoSprite = 1,
	kCpsfNoFrame = 2,
};

// [Doruk-Aksoy] What A_CopySpriteFrame copies: nothing for a missing or shared pointer or both parts refused, else the sprite and frame not refused.
struct SpriteFrameCopy
{
	bool copies;
	bool sprite;
	bool frame;
};

SpriteFrameCopy ComputeCopySpriteFrame(bool haveFrom, bool haveTo, bool same, int flags);

// [Doruk-Aksoy] How many of held items a drop of amt takes: none for amt 0 or nothing held, else amt kept within 1..held, so -1 is one (uzdoom@e2d5a708f8).
int ComputeTossAmount(int held, int amt);

enum CoinTossKind
{
	kCoinTossNone,
	kCoinTossGold50,
	kCoinTossGold25,
	kCoinTossGold10,
	kCoinTossCoin,
	kCoinTossSelf,
};

// [Doruk-Aksoy] A Strife coin drop: the actor tossed, the coins it takes from the holder and the amount it carries (0 for its own).
struct CoinToss
{
	CoinTossKind kind;
	int taken;
	int carried;
};

// [Doruk-Aksoy] UZDoom's Coin.CreateTossable: amt -1 drops the largest piece held, and a piece is never bigger than what is held.
CoinToss ComputeCoinToss(int held, int amt, bool keepDepleted);

enum SetAngleFlagBits
{
	kSpfForceClamp = 1,
	kSpfInterpolate = 2,
};

// [Doruk-Aksoy] The pitch A_SetPitch and A_SetViewPitch set (BAM read signed): a player's always, another's under SPF_FORCECLAMP, kept within lo..hi.
int ComputeSetPitchClamp(int pitch, bool player, int flags, int lo, int hi);

// [Doruk-Aksoy] A pitch as UZDoom's rate (1 normal) on this engine's 128-normal scale, kept from 1 to the wire's 32767, since a voice cannot play at 0.
int ComputeChannelPitch(float rate);

// [Doruk-Aksoy] A_StartSound's pitch: none (-1, the sound's own) for a rate of 0 or less, as in UZDoom, else ComputeChannelPitch's.
int ComputeStartSoundPitch(float rate);

// [Doruk-Aksoy] A FuaSoundPitch command's pitch, kept from 1 so a hostile 0 or negative never reaches a voice.
int ComputeChannelPitchFromWire(int pitch);

// [Doruk-Aksoy] A FuaSoundActorAt command's start time: 0 for none, NaN or less, and at most a day, so a hostile infinity never reaches a voice.
float ComputeStartTimeFromWire(float seconds);
