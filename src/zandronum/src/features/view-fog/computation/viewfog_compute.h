// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Per-player view fog: the fua_SetViewFog family's numbers and arguments, each fog's state and fade, the look a machine draws at a moment, and the constants the world shaders read.

#ifndef ZX_VIEWFOG_COMPUTE_H
#define ZX_VIEWFOG_COMPUTE_H

#include <array>
#include <string>
#include <vector>

namespace zx { namespace viewfog {

// [Doruk-Aksoy] The functions' numbers in the fua_ block; compiled into mods' bytecode, they never move.
enum AcsFunction
{
	kSetViewFog = 24150,
	kSetViewFogChurn,
	kSetViewFogMode,
	kClearViewFog,
};

// [Doruk-Aksoy] Whether `function` is one of the view fog functions.
bool ComputeIsViewFogFunction(int function);

// [Doruk-Aksoy] FUA_FOG_VIEW, FUA_FOG_PLAYER and FUA_FOG_ACTOR: what the distance is measured from.
enum Centre { kCentreView = 0, kCentrePlayer = 1, kCentreActor = 2, kCentres };
// [Doruk-Aksoy] FUA_FOG_SMOOTH, FUA_FOG_LINEAR and FUA_FOG_EXP: how the fog thickens from start to end.
enum Curve { kCurveSmooth = 0, kCurveLinear = 1, kCurveExp = 2, kCurves };
// [Doruk-Aksoy] FUA_FOG_FADE_ROLL and FUA_FOG_FADE_THIN: a fade rolls the fog in from far away and back out, or thickens and thins it evenly where it stands.
enum FadeStyle { kFadeRoll = 0, kFadeThin = 1, kFadeStyles };

// [Doruk-Aksoy] The distance past anything drawn a fade from no fog starts at and a clear fades out to, in map units.
const double kFarDistance = 65536.0;
// [Doruk-Aksoy] The players a table holds a fog for (the engine's MAXPLAYERS).
const int kMaxFogPlayers = 64;
// [Doruk-Aksoy] One ACS fixed-point unit.
const int kFixedOne = 65536;

// [Doruk-Aksoy] The shape a fog is drawn with, as fua_SetViewFogMode and fua_SetViewFogChurn set it, the fixed values raw 16.16.
struct FogShape
{
	int vscale = kFixedOne;      // [Doruk-Aksoy] the next fade's vertical scale, which a drawn fog takes with the next fua_SetViewFog
	int centre = kCentreView;
	int tid = 0;                 // [Doruk-Aksoy] the actor FUA_FOG_ACTOR measures from
	int curve = kCurveSmooth;
	int amplitude = 0;           // [Doruk-Aksoy] churn: map units the noise adds to the distance, 0 for none
	int scale = 64 * kFixedOne;  // [Doruk-Aksoy] churn: map units per noise cell
	int speed = 0;               // [Doruk-Aksoy] churn: cells per second
};
bool operator==(const FogShape &a, const FogShape &b);
inline bool operator!=(const FogShape &a, const FogShape &b) { return !(a == b); }

// [Doruk-Aksoy] What a fade eases: the colour (0..1), the start and end in map units, the vertical scale, and the share of the fog drawn (0..1), which only a thin fade moves.
struct FogLook
{
	double r = 0.0, g = 0.0, b = 0.0, start = kFarDistance, end = kFarDistance, vscale = 1.0, density = 1.0;
};

// [Doruk-Aksoy] One fog, everyone's or a player's: what was asked (rgb, start and end raw 16.16), the fade toward it, and its shape.
struct FogSlot
{
	bool on = false;        // [Doruk-Aksoy] set, and not yet faded out by a clear
	bool clearing = false;  // [Doruk-Aksoy] fading out, off once the fade ends
	unsigned rgb = 0;
	int start = 0, end = 0;
	int vscale = kFixedOne; // [Doruk-Aksoy] the vertical scale the fog fades to, raw 16.16
	FogLook from, to;       // [Doruk-Aksoy] the fade's ends, `to` what stands once it is over
	int fadeFrom = 0;       // [Doruk-Aksoy] the tic the fade began
	int fadeTics = 0;
	int fade = kFadeRoll;   // [Doruk-Aksoy] the fade's style
	FogShape shape;
};

// [Doruk-Aksoy] Everyone's fog and each player's own, and a count that moves on with every change so the render copy takes it only then.
struct FogTable
{
	FogSlot everyone;
	std::array<FogSlot, kMaxFogPlayers> players;
	unsigned generation = 0;
};

// [Doruk-Aksoy] The slot `player` names, -1 everyone's, NULL for a player past the table.
FogSlot *ComputeFogSlot(FogTable &table, int player);
const FogSlot *ComputeFogSlot(const FogTable &table, int player);

// [Doruk-Aksoy] A slot whose clear has faded out by tic `now` made default again, so its mode and churn go with it; true when it was.
bool ComputeSettleFog(FogSlot &slot, int now);

// [Doruk-Aksoy] Whether a slot draws anything at `time` (tics, fractions allowed): set, and not a clear that has faded out.
bool ComputeFogDrawn(const FogSlot &slot, double time);

// [Doruk-Aksoy] What a drawn slot looks like at `time`: its fade's ends eased by the share of the fade gone by.
FogLook ComputeFogLookAt(const FogSlot &slot, double time);

// [Doruk-Aksoy] The time in tics a frame draws the fog at, in step with actors' interpolation: the tic before maptime at frac 0, maptime at frac 1.
double ComputeFogTime(int maptime, double frac);

// [Doruk-Aksoy] The slot a machine whose player is `player` draws at `time`: its own when that draws, else everyone's when that does, else NULL.
const FogSlot *ComputeDrawnSlot(const FogTable &table, int player, double time);

// [Doruk-Aksoy] One call read from its arguments: whether it can be applied, and what it asks.
struct FogCall
{
	bool ok = false;
	int function = 0;
	bool activatorOnly = false;
	unsigned rgb = 0;
	int start = 0, end = 0, fadeTics = 0, fade = kFadeRoll;   // [Doruk-Aksoy] fua_SetViewFog, and fadeTics and fade also fua_ClearViewFog
	int amplitude = 0, scale = 0, speed = 0;  // [Doruk-Aksoy] fua_SetViewFogChurn
	int vscale = 0, centre = 0, tid = 0, curve = 0;   // [Doruk-Aksoy] fua_SetViewFogMode
};

// [Doruk-Aksoy] fua_SetViewFog(int rgb, fixed start, fixed end [, int fadeTics [, bool activatorOnly [, int fadeStyle]]]), fua_SetViewFogChurn(fixed amplitude, fixed scale, fixed speed [, bool]), fua_SetViewFogMode(fixed vscale, int centre, int centreTid, int curve [, bool]) and fua_ClearViewFog([int fadeTics [, bool [, int fadeStyle]]]); refused: too few arguments, end below start, a negative vscale, amplitude or fade, a scale not above 0, and a centre, curve or fade style out of range.
FogCall ComputeFogCall(int function, const int *args, int argCount);

// [Doruk-Aksoy] A call applied to a slot at tic `now`; false when the slot already stood as asked, so nothing is sent.
bool ComputeApplyFogCall(FogSlot &slot, const FogCall &call, int now);

// [Doruk-Aksoy] Whether a server refuses the call: its centre is an actor reference, which names an actor on one machine only.
bool ComputeFogRefRefused(const FogCall &call, bool server);

// [Doruk-Aksoy] How a fragment's style takes the fog (dglight's fuaViewFogStyled): mixed toward the fog colour, faded out, (multiply) faded to white, or (fuzz's DST_COLOR blend) faded to its own alpha, each leaving the fogged scene behind it alone past the end.
enum BlendStyle { kStyleMix = 0, kStyleFade = 1, kStyleWhite = 2, kStyleFuzz = 3 };

// [Doruk-Aksoy] The style of a piece drawn by world blend mode `blendMode` (0 normal to 10 colour add, as ComputeDynamicPipeline takes it).
int ComputeFogBlendStyle(int blendMode);

// [Doruk-Aksoy] The style of a deferred decal drawn in the fuzz pass, the additive pass, or the ordinary one (ComputeDecalPassBlend's choice).
int ComputeDecalFogStyle(bool fuzzPass, bool additivePass);

// [Doruk-Aksoy] A deferred decal's red-as-alpha flag and fog style packed into one float of its record, as its shader unpacks them.
float ComputeDecalFogParam(bool redToAlpha, int style);

// [Doruk-Aksoy] The floats of the scene constants a pass's world shaders read the fog from (uFuaFog, uFuaFogShape, uFuaFogCentre, uFuaFogChurn).
enum { kFogConstantFloats = 16 };

// [Doruk-Aksoy] k for FUA_FOG_EXP: 1 - exp2(-k (d - start)) reaches 0.99 at end.
double ComputeExpK(double start, double end);

// [Doruk-Aksoy] One pass's fog: none (`slot` NULL, or any value not finite), or `look` measured from centre (map x, y, z) with `slot`'s curve and churn, `seconds` the game clock the churn moves by; with allFar (a skybox's pass) everything is as far as the sky.
void ComputeFogConstants(const FogSlot *slot, const FogLook &look, const double centre[3], double seconds, float out[kFogConstantFloats], bool allFar = false);

// [Doruk-Aksoy] How much of the fog the sky takes at a look: the look's density, eased further with the end while a fade rolls in from far away or out to it.
double ComputeSkyFogShare(const FogSlot &slot, const FogLook &look);

// [Doruk-Aksoy] Point `in` (map x, y, z) reflected across line mirror n.p = d, as ComputeMirrorEye moves the eye, from either side.
void ComputeMirrorPoint(double nx, double ny, double d, const double in[3], double out[3]);

// [Doruk-Aksoy] What a frame's fog centre is found from: the drawn slot's centre mode, whether the view is the player's own eyes, the player's body and the centre actor (each interpolated `frac` of the way from prev to cur).
struct CentreInputs
{
	int centre = kCentreView;
	bool ownEyes = true;      // [Doruk-Aksoy] the view is the player's body's own, no chase cam or camera actor
	bool hasBody = false;
	double bodyPrev[3] = { 0, 0, 0 }, bodyCur[3] = { 0, 0, 0 };
	double eyeHeight = 0;     // [Doruk-Aksoy] the eye above the body's feet
	bool hasActor = false;
	double actorPrev[3] = { 0, 0, 0 }, actorCur[3] = { 0, 0, 0 };
	double actorHeight = 0;
	double frac = 0;
};

// [Doruk-Aksoy] The frame's fog centre in map units, or true when each pass measures from its own eye (view mode, or a player seen through their own eyes, or no body to measure from).
bool ComputeFogCentre(const CentreInputs &in, double out[3]);

// [Doruk-Aksoy] The fraction of the fog at distance `d` past the centre, as the shaders' fuaViewFogCurve works it out, for tests and the console.
double ComputeFogAmount(int curve, double start, double end, double d);

// [Doruk-Aksoy] A slot as it travels: off, on, or clearing, the asked values, the vertical scale its fade goes to, the tics its fade has left, and its shape.
enum WireState { kWireOff = 0, kWireOn = 1, kWireClearing = 2 };
struct FogWire
{
	int state = kWireOff;
	unsigned rgb = 0;
	int start = 0, end = 0;
	int toVscale = kFixedOne;
	int fadeLeft = 0;
	int fade = kFadeRoll;
	FogShape shape;
};

// [Doruk-Aksoy] Slot `slot` as it is sent at tic `now`.
FogWire ComputeFogWire(const FogSlot &slot, int now);

// [Doruk-Aksoy] Whether a shape is one fua_SetViewFogMode and fua_SetViewFogChurn could have set: a vscale and amplitude not below 0, a scale above 0, a centre and curve in range.
bool ComputeFogShapeValid(const FogShape &shape);

// [Doruk-Aksoy] Whether a received slot is one a server could have sent, so a broken packet changes nothing.
bool ComputeFogWireValid(const FogWire &wire);

// [Doruk-Aksoy] Whether a loaded slot is one this engine could have saved, every number finite and in range, so a broken savegame loads no fog.
bool ComputeFogSlotValid(const FogSlot &slot);

// [Doruk-Aksoy] A received slot applied at tic `now`, refused when not valid: each machine fades from what it draws now to what was sent, over the tics the server's fade has left; false when nothing changed.
bool ComputeApplyFogWire(FogSlot &slot, const FogWire &wire, int now);

// [Doruk-Aksoy] Whether a slot holds anything a joining player is sent: a fog, or a shape set ahead of one.
bool ComputeFogWorthSending(const FogSlot &slot);

// [Doruk-Aksoy] The slots a joining `player` is sent: everyone's (-1) and their own, each only when worth sending; never another player's.
std::vector<int> ComputeJoinSlots(const FogTable &table, int player);

// [Doruk-Aksoy] A leaving player's own fog dropped, so whoever takes the slot starts from everyone's; true when there was one.
bool ComputeDropFogPlayer(FogTable &table, int player);

// [Doruk-Aksoy] Every fog cleared, for a round reset; true when any was set.
bool ComputeClearFogTable(FogTable &table);

// [Doruk-Aksoy] fua_viewfog_set's words after its name (rgb, decimal or 0x hex; start and end in map units; fade tics; fade style) as fua_SetViewFog's six arguments, activatorOnly 0; false with fewer than three or a word that is no number.
bool ComputeConsoleSetArgs(const char *const *words, int count, int args[6]);

// [Doruk-Aksoy] fua_viewfog_clear's words after its name (fade tics, fade style) as fua_ClearViewFog's three arguments, activatorOnly 0; false for a word that is no number.
bool ComputeConsoleClearArgs(const char *const *words, int count, int args[3]);

// [Doruk-Aksoy] fua_viewfog's line for one slot (`who` names it) at `time`: what was asked, what is drawn, the fade, and the shape.
std::string ComputeFogStateLine(const char *who, const FogSlot &slot, double time);

}} // namespace zx::viewfog

#endif // ZX_VIEWFOG_COMPUTE_H
