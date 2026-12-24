// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/view-fog/computation/viewfog_compute.h"
#include "features/actor-refs/computation/actorrefs_compute.h"

#include <cmath>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace zx { namespace viewfog {

namespace {

double Fixed(int v) { return (double)v / kFixedOne; }

// [Doruk-Aksoy] The look a fog with these asked values stands at once its fade is over.
FogLook LookOf(unsigned rgb, double start, double end, double vscale)
{
	FogLook l;
	l.r = ((rgb >> 16) & 255) / 255.0;
	l.g = ((rgb >> 8) & 255) / 255.0;
	l.b = (rgb & 255) / 255.0;
	l.start = start;
	l.end = end;
	l.vscale = vscale;
	return l;
}

double Lerp(double a, double b, double t) { return a + (b - a) * t; }

// [Doruk-Aksoy] A fade's distance t of the way from a to b, eased in log space so a fog rolling in from far away is seen approaching rather than popping in at the last tic; linear when either is negative.
double DistanceLerp(double a, double b, double t)
{
	if (a < 0.0 || b < 0.0) return Lerp(a, b, t);
	return exp(Lerp(log(a + 1.0), log(b + 1.0), t)) - 1.0;
}

// [Doruk-Aksoy] How far along DistanceLerp's way from a to b the distance d is, 0 to 1 unclamped.
double DistanceShare(double a, double b, double d)
{
	if (a < 0.0 || b < 0.0) return (d - a) / (b - a);
	return (log(d + 1.0) - log(a + 1.0)) / (log(b + 1.0) - log(a + 1.0));
}

// [Doruk-Aksoy] The slot fading in style `fade` from what it draws at `now` to `to` over `fadeTics`; drawing nothing, from far away (roll) or from none of `to` (thin).
void StartFade(FogSlot &slot, const FogLook &to, int now, int fadeTics, int fade)
{
	FogLook from = to;
	if (fade == kFadeThin) from.density = 0.0;
	else from.start = from.end = kFarDistance;
	if (ComputeFogDrawn(slot, now)) from = ComputeFogLookAt(slot, now);
	slot.from = from;
	slot.to = to;
	slot.fadeFrom = now;
	slot.fadeTics = fadeTics;
	slot.fade = fade;
}

// [Doruk-Aksoy] The slot set to fade in (or stand at once) to these asked values; false when it already stands there.
bool SetFog(FogSlot &slot, unsigned rgb, int start, int end, int vscale, int fadeTics, int fade, int now)
{
	if (slot.on && !slot.clearing && slot.rgb == rgb && slot.start == start && slot.end == end && slot.vscale == vscale) return false;
	StartFade(slot, LookOf(rgb, Fixed(start), Fixed(end), Fixed(vscale)), now, fadeTics, fade);
	slot.on = true;
	slot.clearing = false;
	slot.rgb = rgb;
	slot.start = start;
	slot.end = end;
	slot.vscale = vscale;
	return true;
}

// [Doruk-Aksoy] The slot set to fade out in style `fade` over `fadeTics`, or made default at once without one; false when there was nothing to clear.
bool ClearFog(FogSlot &slot, int fadeTics, int fade, int now)
{
	if (!slot.on || fadeTics <= 0)
	{
		const bool had = slot.on || slot.shape != FogShape();
		slot = FogSlot();
		return had;
	}
	if (slot.clearing) return false;
	FogLook to = ComputeFogLookAt(slot, now);
	if (fade == kFadeThin) to.density = 0.0;
	else to.start = to.end = kFarDistance;
	StartFade(slot, to, now, fadeTics, fade);
	slot.clearing = true;
	return true;
}

} // namespace

bool operator==(const FogShape &a, const FogShape &b)
{
	return a.vscale == b.vscale && a.centre == b.centre && a.tid == b.tid && a.curve == b.curve && a.amplitude == b.amplitude &&
		a.scale == b.scale && a.speed == b.speed;
}

bool ComputeIsViewFogFunction(int function)
{
	return function >= kSetViewFog && function <= kClearViewFog;
}

FogSlot *ComputeFogSlot(FogTable &table, int player)
{
	if (player == -1) return &table.everyone;
	return player >= 0 && player < kMaxFogPlayers ? &table.players[player] : nullptr;
}

const FogSlot *ComputeFogSlot(const FogTable &table, int player)
{
	return ComputeFogSlot(const_cast<FogTable &>(table), player);
}

bool ComputeSettleFog(FogSlot &slot, int now)
{
	if (!slot.on || !slot.clearing || now < slot.fadeFrom + slot.fadeTics) return false;
	slot = FogSlot();
	return true;
}

bool ComputeFogDrawn(const FogSlot &slot, double time)
{
	return slot.on && !(slot.clearing && time >= slot.fadeFrom + slot.fadeTics);
}

FogLook ComputeFogLookAt(const FogSlot &slot, double time)
{
	if (slot.fadeTics <= 0 || time >= slot.fadeFrom + slot.fadeTics) return slot.to;
	if (time <= slot.fadeFrom) return slot.from;
	const double t = (time - slot.fadeFrom) / slot.fadeTics;
	FogLook l;
	l.r = Lerp(slot.from.r, slot.to.r, t);
	l.g = Lerp(slot.from.g, slot.to.g, t);
	l.b = Lerp(slot.from.b, slot.to.b, t);
	// [Doruk-Aksoy] A thin fade keeps its distances where they stand, so they move evenly.
	l.start = slot.fade == kFadeThin ? Lerp(slot.from.start, slot.to.start, t) : DistanceLerp(slot.from.start, slot.to.start, t);
	l.end = slot.fade == kFadeThin ? Lerp(slot.from.end, slot.to.end, t) : DistanceLerp(slot.from.end, slot.to.end, t);
	l.vscale = Lerp(slot.from.vscale, slot.to.vscale, t);
	l.density = Lerp(slot.from.density, slot.to.density, t);
	return l;
}

double ComputeFogTime(int maptime, double frac) { return maptime - 1 + frac; }

const FogSlot *ComputeDrawnSlot(const FogTable &table, int player, double time)
{
	const FogSlot *own = ComputeFogSlot(table, player);
	if (own != nullptr && player >= 0 && ComputeFogDrawn(*own, time)) return own;
	return ComputeFogDrawn(table.everyone, time) ? &table.everyone : nullptr;
}

FogCall ComputeFogCall(int function, const int *args, int argCount)
{
	FogCall c;
	c.function = function;
	switch (function)
	{
	case kSetViewFog:
		if (argCount < 3) return c;
		c.rgb = (unsigned)args[0] & 0xffffffu;
		c.start = args[1];
		c.end = args[2];
		c.fadeTics = argCount > 3 ? args[3] : 0;
		c.activatorOnly = argCount > 4 && args[4] != 0;
		c.fade = argCount > 5 ? args[5] : kFadeRoll;
		c.ok = c.end >= c.start && c.fadeTics >= 0 && c.fade >= 0 && c.fade < kFadeStyles;
		return c;
	case kSetViewFogChurn:
		if (argCount < 3) return c;
		c.amplitude = args[0];
		c.scale = args[1];
		c.speed = args[2];
		c.activatorOnly = argCount > 3 && args[3] != 0;
		c.ok = c.amplitude >= 0 && c.scale > 0;
		return c;
	case kSetViewFogMode:
		if (argCount < 4) return c;
		c.vscale = args[0];
		c.centre = args[1];
		// [Doruk-Aksoy] The tid is read only for an actor centre, so a stale one never makes a mode look changed.
		c.tid = args[1] == kCentreActor ? args[2] : 0;
		c.curve = args[3];
		c.activatorOnly = argCount > 4 && args[4] != 0;
		c.ok = c.vscale >= 0 && c.centre >= 0 && c.centre < kCentres && c.curve >= 0 && c.curve < kCurves;
		return c;
	case kClearViewFog:
		c.fadeTics = argCount > 0 ? args[0] : 0;
		c.activatorOnly = argCount > 1 && args[1] != 0;
		c.fade = argCount > 2 ? args[2] : kFadeRoll;
		c.ok = c.fadeTics >= 0 && c.fade >= 0 && c.fade < kFadeStyles;
		return c;
	default:
		return c;
	}
}

bool ComputeFogRefRefused(const FogCall &call, bool server)
{
	return server && zx::actorrefs::ComputeIsRef(call.tid);
}

bool ComputeApplyFogCall(FogSlot &slot, const FogCall &call, int now)
{
	if (!call.ok) return false;
	ComputeSettleFog(slot, now);
	FogShape shape = slot.shape;
	switch (call.function)
	{
	case kSetViewFog:
		return SetFog(slot, call.rgb, call.start, call.end, slot.shape.vscale, call.fadeTics, call.fade, now);
	case kSetViewFogChurn:
		shape.amplitude = call.amplitude;
		shape.scale = call.scale;
		shape.speed = call.speed;
		break;
	case kSetViewFogMode:
		shape.vscale = call.vscale;
		shape.centre = call.centre;
		shape.tid = call.tid;
		shape.curve = call.curve;
		break;
	default:
		return ClearFog(slot, call.fadeTics, call.fade, now);
	}
	if (shape == slot.shape) return false;
	slot.shape = shape;
	return true;
}

int ComputeFogBlendStyle(int blendMode)
{
	// [Doruk-Aksoy] Normal, translucent, add, fuzz, reverse subtract, subtract, multiply, inverse multiply, colour blend, source, colour add.
	static const int kStyles[] = { kStyleMix, kStyleMix, kStyleFade, kStyleFuzz, kStyleFade, kStyleFade, kStyleWhite, kStyleMix, kStyleFade, kStyleMix, kStyleFade };
	return blendMode >= 0 && blendMode < (int)(sizeof(kStyles) / sizeof(kStyles[0])) ? kStyles[blendMode] : kStyleMix;
}

int ComputeDecalFogStyle(bool fuzzPass, bool additivePass)
{
	return fuzzPass ? kStyleFuzz : additivePass ? kStyleFade : kStyleMix;
}

float ComputeDecalFogParam(bool redToAlpha, int style)
{
	return (float)((redToAlpha ? 1 : 0) + style * 2);
}

double ComputeExpK(double start, double end)
{
	return end > start ? log2(100.0) / (end - start) : 0.0;
}

void ComputeFogConstants(const FogSlot *slot, const FogLook &look, const double centre[3], double seconds, float out[kFogConstantFloats], bool allFar)
{
	for (int i = 0; i < kFogConstantFloats; i++) out[i] = 0.f;
	if (slot == nullptr) return;
	out[0] = (float)look.r; out[1] = (float)look.g; out[2] = (float)look.b;
	out[3] = (float)(slot->shape.curve + 1);
	out[4] = (float)look.start;
	out[5] = (float)look.end;
	out[6] = (float)look.vscale;
	out[7] = (float)ComputeExpK(look.start, look.end);
	// [Doruk-Aksoy] In the mesh's order (x, height, y), as uCameraPos.
	out[8] = (float)centre[0]; out[9] = (float)centre[2]; out[10] = (float)centre[1];
	out[11] = (float)Fixed(slot->shape.amplitude);
	out[12] = (float)(1.0 / Fixed(slot->shape.scale));
	// [Doruk-Aksoy] The noise lattice repeats every 512 cells, so the clock wraps there without a seam.
	double drift = fmod(Fixed(slot->shape.speed) * seconds, 512.0);
	if (drift < 0.0) drift += 512.0;
	out[13] = (float)drift;
	out[14] = (float)ComputeSkyFogShare(*slot, look);
	// [Doruk-Aksoy] The share of the fog drawn, or -1 for a skybox's pass, which takes the sky's share everywhere.
	out[15] = allFar ? -1.f : (float)(look.density < 0.0 ? 0.0 : look.density > 1.0 ? 1.0 : look.density);
	// [Doruk-Aksoy] Whatever went in, the shaders never see an infinity or NaN: such a fog is drawn as none.
	for (int i = 0; i < kFogConstantFloats; i++)
		if (!std::isfinite(out[i]))
		{
			for (int j = 0; j < kFogConstantFloats; j++) out[j] = 0.f;
			return;
		}
}

double ComputeSkyFogShare(const FogSlot &slot, const FogLook &look)
{
	const bool fromFar = slot.from.end >= kFarDistance, toFar = slot.to.end >= kFarDistance;
	if (fromFar == toFar) return look.density;
	const double nearEnd = fromFar ? slot.to.end : slot.from.end;
	const double share = 1.0 - DistanceShare(nearEnd, kFarDistance, look.end);
	return (share < 0.0 ? 0.0 : share > 1.0 ? 1.0 : share) * look.density;
}

void ComputeMirrorPoint(double nx, double ny, double d, const double in[3], double out[3])
{
	const double dist = nx * in[0] + ny * in[1] - d;
	out[0] = in[0] - 2.0 * dist * nx;
	out[1] = in[1] - 2.0 * dist * ny;
	out[2] = in[2];
}

bool ComputeFogCentre(const CentreInputs &in, double out[3])
{
	const double t = in.frac;
	if (in.centre == kCentreActor && in.hasActor)
	{
		for (int i = 0; i < 3; i++) out[i] = Lerp(in.actorPrev[i], in.actorCur[i], t);
		out[2] += in.actorHeight * 0.5;
		return false;
	}
	// [Doruk-Aksoy] An actor centre whose actor is gone falls back to the player's.
	if (in.centre == kCentreView || in.ownEyes || !in.hasBody) return true;
	for (int i = 0; i < 3; i++) out[i] = Lerp(in.bodyPrev[i], in.bodyCur[i], t);
	out[2] += in.eyeHeight;
	return false;
}

double ComputeFogAmount(int curve, double start, double end, double d)
{
	if (d >= end) return 1.0;
	if (d <= start) return 0.0;
	const double t = (d - start) / (end - start);
	if (curve == kCurveLinear) return t;
	if (curve == kCurveExp) return (1.0 - exp2(-ComputeExpK(start, end) * (d - start))) / 0.99;
	return t * t * (3.0 - 2.0 * t);
}

FogWire ComputeFogWire(const FogSlot &slot, int now)
{
	FogWire w;
	w.shape = slot.shape;
	if (!slot.on) return w;
	w.state = slot.clearing ? kWireClearing : kWireOn;
	w.rgb = slot.rgb;
	w.start = slot.start;
	w.end = slot.end;
	w.toVscale = slot.vscale;
	const int left = slot.fadeFrom + slot.fadeTics - now;
	w.fadeLeft = left > 0 ? left : 0;
	w.fade = slot.fade;
	return w;
}

bool ComputeFogShapeValid(const FogShape &shape)
{
	return shape.vscale >= 0 && shape.centre >= 0 && shape.centre < kCentres && shape.curve >= 0 && shape.curve < kCurves && shape.amplitude >= 0 &&
		shape.scale > 0;
}

bool ComputeFogWireValid(const FogWire &wire)
{
	return wire.state >= kWireOff && wire.state <= kWireClearing && wire.end >= wire.start && wire.toVscale >= 0 && wire.fadeLeft >= 0 &&
		wire.fade >= 0 && wire.fade < kFadeStyles && ComputeFogShapeValid(wire.shape);
}

bool ComputeFogSlotValid(const FogSlot &slot)
{
	const FogLook *looks[2] = { &slot.from, &slot.to };
	for (const FogLook *l : looks)
		if (!std::isfinite(l->r) || !std::isfinite(l->g) || !std::isfinite(l->b) || !std::isfinite(l->start) || !std::isfinite(l->end) ||
			!std::isfinite(l->vscale) || !std::isfinite(l->density))
			return false;
	return slot.end >= slot.start && slot.vscale >= 0 && slot.fadeTics >= 0 && slot.fade >= 0 && slot.fade < kFadeStyles && ComputeFogShapeValid(slot.shape);
}

bool ComputeApplyFogWire(FogSlot &slot, const FogWire &wire, int now)
{
	if (!ComputeFogWireValid(wire)) return false;
	ComputeSettleFog(slot, now);
	bool changed = false;
	if (wire.state == kWireOn) changed = SetFog(slot, wire.rgb, wire.start, wire.end, wire.toVscale, wire.fadeLeft, wire.fade, now);
	else if (wire.state == kWireClearing && slot.on) changed = ClearFog(slot, wire.fadeLeft, wire.fade, now);
	else if (slot.on)
	{
		slot = FogSlot();
		changed = true;
	}
	if (wire.shape != slot.shape)
	{
		slot.shape = wire.shape;
		changed = true;
	}
	return changed;
}

bool ComputeFogWorthSending(const FogSlot &slot)
{
	// [Doruk-Aksoy] A fog fading out is not: a joiner never saw it, so there is nothing to fade.
	return (slot.on && !slot.clearing) || slot.shape != FogShape();
}

std::vector<int> ComputeJoinSlots(const FogTable &table, int player)
{
	std::vector<int> slots;
	if (ComputeFogWorthSending(table.everyone)) slots.push_back(-1);
	const FogSlot *own = ComputeFogSlot(table, player);
	if (player >= 0 && own != nullptr && ComputeFogWorthSending(*own)) slots.push_back(player);
	return slots;
}

bool ComputeDropFogPlayer(FogTable &table, int player)
{
	FogSlot *slot = player >= 0 ? ComputeFogSlot(table, player) : nullptr;
	if (slot == nullptr || (!slot->on && slot->shape == FogShape())) return false;
	*slot = FogSlot();
	table.generation++;
	return true;
}

bool ComputeClearFogTable(FogTable &table)
{
	bool had = table.everyone.on || table.everyone.shape != FogShape();
	for (const FogSlot &s : table.players) had = had || s.on || s.shape != FogShape();
	if (!had) return false;
	table.everyone = FogSlot();
	table.players.fill(FogSlot());
	table.generation++;
	return true;
}

namespace {

// [Doruk-Aksoy] A whole word read as a number, false for anything left over.
bool ReadNumber(const char *word, double &out)
{
	if (word == nullptr || *word == '\0') return false;
	char *end = nullptr;
	const bool hex = word[0] == '0' && (word[1] == 'x' || word[1] == 'X');
	out = hex ? (double)strtoul(word, &end, 16) : strtod(word, &end);
	return *end == '\0';
}

} // namespace

bool ComputeConsoleSetArgs(const char *const *words, int count, int args[6])
{
	if (count < 3) return false;
	double v[5] = { 0, 0, 0, 0, 0 };
	for (int i = 0; i < count && i < 5; i++)
		if (!ReadNumber(words[i], v[i])) return false;
	args[0] = (int)v[0];
	args[1] = (int)(v[1] * kFixedOne);
	args[2] = (int)(v[2] * kFixedOne);
	args[3] = (int)v[3];
	args[4] = 0;
	args[5] = (int)v[4];
	return true;
}

bool ComputeConsoleClearArgs(const char *const *words, int count, int args[3])
{
	double v[2] = { 0, 0 };
	for (int i = 0; i < count && i < 2; i++)
		if (!ReadNumber(words[i], v[i])) return false;
	args[0] = (int)v[0];
	args[1] = 0;
	args[2] = (int)v[1];
	return true;
}

std::string ComputeFogStateLine(const char *who, const FogSlot &slot, double time)
{
	static const char *const kCentreNames[kCentres] = { "view", "player", "actor" };
	static const char *const kCurveNames[kCurves] = { "smooth", "linear", "exp" };
	const FogShape &s = slot.shape;
	char shape[160];
	// [Doruk-Aksoy] A name out of range prints as ?, so the console never reads past its tables.
	const char *centre = s.centre >= 0 && s.centre < kCentres ? kCentreNames[s.centre] : "?";
	const char *curve = s.curve >= 0 && s.curve < kCurves ? kCurveNames[s.curve] : "?";
	snprintf(shape, sizeof(shape), "centre %s%s curve %s vscale %.2f churn %.1f/%.1f/%.1f", centre,
		s.centre == kCentreActor ? (" tid " + std::to_string(s.tid)).c_str() : "", curve, Fixed(s.vscale),
		Fixed(s.amplitude), Fixed(s.scale), Fixed(s.speed));
	char line[384];
	if (!ComputeFogDrawn(slot, time))
	{
		snprintf(line, sizeof(line), "%s: off, %s", who, shape);
		return line;
	}
	const FogLook l = ComputeFogLookAt(slot, time);
	const double gone = time - slot.fadeFrom;
	const int left = slot.fadeTics - (int)gone;
	char fade[48] = "";
	if (slot.fadeTics > 0 && left > 0)
		snprintf(fade, sizeof(fade), ", %s%s %d of %d tics", slot.clearing ? "clearing" : "fading", slot.fade == kFadeThin ? " thin" : "", slot.fadeTics - left, slot.fadeTics);
	snprintf(line, sizeof(line), "%s: %s 0x%06x %.1f to %.1f, drawn %.1f to %.1f%s, %s", who, slot.clearing ? "clearing" : "on", slot.rgb,
		Fixed(slot.start), Fixed(slot.end), l.start, l.end, fade, shape);
	return line;
}

}} // namespace zx::viewfog
