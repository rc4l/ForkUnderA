// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/mcp-bridge/computation/netrpc_compute.h"
#include "features/json/computation/json_compute.h"

#include <algorithm>
#include <stdio.h>

namespace zx { namespace mcp {

namespace {

std::string Num(double v)
{
	char buf[48];
	snprintf(buf, sizeof(buf), "%.3f", v);
	return buf;
}

std::string Quoted(const std::string &s)
{
	return zx::json::ComputeJsonQuoted(s);
}

// [Doruk-Aksoy] A light row's light, or nothing for any other actor.
std::string LightJson(const WorldActorRow::Light &l)
{
	if (!l.set) return "";
	return ",\"light\":{\"r\":" + std::to_string(l.red) + ",\"g\":" + std::to_string(l.green) + ",\"b\":" + std::to_string(l.blue) +
		",\"size1\":" + std::to_string(l.size1) + ",\"size2\":" + std::to_string(l.size2) + ",\"type\":" + std::to_string(l.type) +
		",\"spot\":" + (l.spot ? "1" : "0") + (l.spotPitchSet ? ",\"spitch\":" + Num(l.spotPitch) : "") + "}";
}

// [Doruk-Aksoy] A row's written members, or nothing when not asked for.
std::string MembersJson(const WorldActorRow::Members &m)
{
	if (!m.set) return "";
	std::string args;
	for (int i = 0; i < 5; ++i) args += (i ? "," : "") + std::to_string(m.args[i]);
	return ",\"members\":{\"speed\":" + Num(m.speed) + ",\"friction\":" + Num(m.friction) + ",\"step\":" + Num(m.maxStepHeight) +
		",\"drop\":" + Num(m.maxDropOffHeight) + ",\"special\":" + std::to_string(m.special) + ",\"react\":" + std::to_string(m.reactionTime) +
		",\"args\":[" + args + "]}";
}

std::string NumList(const std::vector<double> &values)
{
	std::string out;
	for (size_t i = 0; i < values.size(); ++i) out += (i ? "," : "") + Num(values[i]);
	return out;
}

}

const char *ComputeNetRoleName(int netState)
{
	static const char *const kNames[] = { "single", "skirmish", "client", "server" };
	return netState >= 0 && netState < 4 ? kNames[netState] : "unknown";
}

const char *ComputeConnectionStateName(int state)
{
	static const char *const kNames[] = { "disconnected", "connecting", "authenticating", "requesting_snapshot", "receiving_snapshot", "active" };
	return state >= 0 && state < 6 ? kNames[state] : "unknown";
}

const char *ComputeClientSlotStateName(int state)
{
	static const char *const kNames[] = { "free", "challenge", "connected", "authenticated_outdated_map", "authenticated", "spawned_needs_authentication", "spawned" };
	return state >= 0 && state < 7 ? kNames[state] : "unknown";
}

std::string ComputeNetClientJson(const NetClientRow &row)
{
	return "{\"player\":" + std::to_string(row.player) + ",\"name\":" + Quoted(row.name) + ",\"state\":" + Quoted(ComputeClientSlotStateName(row.state)) +
		",\"ping\":" + std::to_string(row.ping) + ",\"lastServerTic\":" + std::to_string(row.lastServerTic) + ",\"clientTic\":" + std::to_string(row.clientTic) +
		",\"spectating\":" + (row.spectating ? "true" : "false") + ",\"bot\":" + (row.bot ? "true" : "false") + ",\"account\":" + Quoted(row.account) + "}";
}

std::string ComputeHudJson(int screenW, int screenH, bool recorded, const std::vector<HudQuadRow> &rows, bool onlyScript)
{
	std::string out = "{\"w\":" + std::to_string(screenW) + ",\"h\":" + std::to_string(screenH) + ",\"recorded\":" + (recorded ? "true" : "false") + ",\"quads\":[";
	size_t listed = 0;
	for (const HudQuadRow &q : rows)
	{
		if (onlyScript && !q.script) continue;
		out += std::string(listed++ ? "," : "") + "{\"m\":" + Quoted(q.material) + ",\"x\":" + Num(q.x) + ",\"y\":" + Num(q.y) + ",\"w\":" + Num(q.w) + ",\"h\":" + Num(q.h) +
			",\"r\":" + Num(q.r) + ",\"g\":" + Num(q.g) + ",\"b\":" + Num(q.b) + ",\"a\":" + Num(q.a) + ",\"t\":" + std::to_string(q.translation) +
			",\"k\":" + std::to_string(q.kind) + ",\"bl\":" + std::to_string(q.blend) + ",\"s\":" + (q.script ? "1" : "0") + "}";
	}
	return out + "],\"count\":" + std::to_string(listed) + "}";
}

std::string ComputeScriptObjectsJson(const std::vector<ScriptObjectRow> &rows)
{
	std::string out = "\"objects\":[";
	bool first = true;
	for (const ScriptObjectRow &row : rows)
	{
		if (row.script.empty()) continue;
		out += (first ? "" : ",") + std::string("{\"i\":") + std::to_string(row.index) + ",\"c\":" + Quoted(row.cls) + ",\"script\":" + row.script + "}";
		first = false;
	}
	return out + "]";
}

std::string ComputeWorldActorJson(const WorldActorRow &row)
{
	return "{\"netid\":" + std::to_string(row.netId) + ",\"c\":" + Quoted(row.cls) + ",\"x\":" + Num(row.x) + ",\"y\":" + Num(row.y) + ",\"z\":" + Num(row.z) + ",\"px\":" + Num(row.prevX) + ",\"py\":" + Num(row.prevY) + ",\"pz\":" + Num(row.prevZ) + ",\"rad\":" + Num(row.radius) + ",\"hgt\":" + Num(row.height) + ",\"fz\":" + Num(row.floorZ) + ",\"clip\":" + Num(row.floorClip) +
		",\"vx\":" + Num(row.velX) + ",\"vy\":" + Num(row.velY) + ",\"vz\":" + Num(row.velZ) + ",\"angle\":" + Num(row.angle) +
		",\"health\":" + std::to_string(row.health) + ",\"player\":" + std::to_string(row.player) + ",\"sx\":" + Num(row.scaleX) + ",\"sy\":" + Num(row.scaleY) +
		",\"dsx\":" + Num(row.drawnScaleX) + ",\"dsy\":" + Num(row.drawnScaleY) + ",\"sprite\":" + Quoted(row.sprite) + ",\"tr\":" + std::to_string(row.translation) +
		",\"rf\":" + std::to_string(row.renderFlags) + ",\"rf2\":" + std::to_string(row.renderFlags2) + ",\"alpha\":" + Num(row.alpha) + ",\"style\":" + std::to_string(row.style) +
		",\"fl\":" + std::to_string(row.flags) + ",\"fl8\":" + std::to_string(row.flags8) + ",\"bounce\":" + std::to_string(row.bounceFlags) + (row.mirror ? ",\"mirror\":1" : "") +
		(row.dormant ? ",\"dormant\":1" : "") +
		(row.stuck != 0 ? ",\"stuck\":" + std::to_string(row.stuck) : "") +
		(row.rides ? ",\"rides\":1" : "") +
		(row.thruBits != 0 ? ",\"thru\":" + std::to_string(row.thruBits) : "") +
		(row.hasTag ? ",\"tag\":" + Quoted(row.tag) : "") +
		(row.spriteOffsetX != 0 || row.spriteOffsetY != 0 ? ",\"sox\":" + Num(row.spriteOffsetX) + ",\"soy\":" + Num(row.spriteOffsetY) : "") +
		(row.viewYaw != 0 || row.viewPitch != 0 || row.viewRoll != 0 ? ",\"vyaw\":" + Num(row.viewYaw) + ",\"vpitch\":" + Num(row.viewPitch) + ",\"vroll\":" + Num(row.viewRoll) : "") +
		(row.spriteAngle != 0 || row.spriteRotation != 0 ? ",\"sang\":" + Num(row.spriteAngle) + ",\"srot\":" + Num(row.spriteRotation) : "") +
		(row.visibleStartAngle != 0 || row.visibleEndAngle != 0 || row.visibleStartPitch != 0 || row.visibleEndPitch != 0 ? ",\"vang0\":" + Num(row.visibleStartAngle) + ",\"vang1\":" + Num(row.visibleEndAngle) + ",\"vpit0\":" + Num(row.visibleStartPitch) + ",\"vpit1\":" + Num(row.visibleEndPitch) : "") +
		(row.material.empty() ? "" : ",\"mat\":" + Quoted(row.material)) +
		(row.models.empty() ? "" : ",\"mdl\":" + Quoted(row.models)) +
		(row.ownUniforms != 0 ? ",\"uni\":" + std::to_string(row.ownUniforms) : "") +
		(row.stencil != 0 ? ",\"fill\":" + std::to_string(row.stencil) : "") +
		(row.gravity != 1 ? ",\"grav\":" + Num(row.gravity) : "") +
		(row.roll != 0 ? ",\"roll\":" + Num(row.roll) : "") +
		(row.prevAngle != row.angle ? ",\"pang\":" + Num(row.prevAngle) : "") +
		(row.viewAlpha >= 0 && row.viewAlpha != row.alpha
			? ",\"valpha\":" + Num(row.viewAlpha) : "") +
		(row.hasFrom ? ",\"pitch\":" + Num(row.pitch) + ",\"from\":{\"angle\":" + Num(row.fromAngle)
			+ ",\"pitch\":" + Num(row.fromPitch) + ",\"roll\":" + Num(row.fromRoll)
			+ ",\"sx\":" + Num(row.fromScaleX) + ",\"sy\":" + Num(row.fromScaleY)
			+ ",\"alpha\":" + Num(row.fromAlpha) + "}" : "") + LightJson(row.light) + MembersJson(row.members) +
		(row.script.empty() ? "" : ",\"script\":" + row.script) + "}";
}

bool ComputeListsMirror(bool idHasLegacy, bool allMirrors) { return allMirrors || !idHasLegacy; }

void ComputeSortActorRows(std::vector<WorldActorRow> &rows)
{
	std::stable_sort(rows.begin(), rows.end(), [](const WorldActorRow &a, const WorldActorRow &b) { return a.netId < b.netId; });
}

// [Doruk-Aksoy] A row's ",offsets:[...]" when it was asked for, else nothing.
static std::string OffsetsField(bool wanted, const double *v, int n)
{
	if (!wanted)
		return "";
	std::string out = ",\"offsets\":[";
	for (int k = 0; k < n; k++)
		out += (k ? "," : "") + Num(v[k]);
	return out + "]";
}

std::string ComputeSectorStateJson(const SectorStateRow &row)
{
	return "{\"i\":" + std::to_string(row.index) + ",\"floor\":" + Num(row.floor) + ",\"ceiling\":" + Num(row.ceiling) + ",\"light\":" + std::to_string(row.light) +
		",\"color\":" + std::to_string(row.color & 0xffffffu) + ",\"fade\":" + std::to_string(row.fade & 0xffffffu) + ",\"desat\":" + std::to_string(row.desaturation) +
		",\"floorTex\":" + Quoted(row.floorTex) + ",\"ceilingTex\":" + Quoted(row.ceilingTex) + ",\"gravity\":" + Num(row.gravity) +
		",\"friction\":" + Num(row.friction) + ",\"special\":" + std::to_string(row.special) + ",\"reflect\":[" + Num(row.reflectFloor) + "," +
		Num(row.reflectCeiling) + "],\"scale\":[" + Num(row.xScaleFloor) + "," + Num(row.yScaleFloor) + "," + Num(row.xScaleCeiling) + "," +
		Num(row.yScaleCeiling) + "],\"rotation\":[" + Num(row.angleFloor) + "," + Num(row.angleCeiling) + "],\"damage\":[" + std::to_string(row.damageAmount) + "," +
		std::to_string(row.damageInterval) + "," + std::to_string(row.damageLeak) + "," + std::to_string(row.damageFlags) + "],\"damageType\":" + Quoted(row.damageType) +
		",\"glow\":[" + std::to_string(row.glowFloorColor) + "," + Num(row.glowFloorHeight) + "," + std::to_string(row.glowCeilingColor) + "," + Num(row.glowCeilingHeight) +
		"],\"fogDensity\":" + std::to_string(row.fogDensity) + ",\"health\":[" + std::to_string(row.healthFloor) + "," + std::to_string(row.healthCeiling) + "," + std::to_string(row.health3d) + "],\"lights\":[" + NumList(row.lightTops) + "]" +
		OffsetsField(row.offsets, row.planeOffsets, 4) + "}";
}

std::string ComputeSideStateJson(const SideStateRow &row)
{
	return "{\"i\":" + std::to_string(row.index) + ",\"top\":" + Quoted(row.top) + ",\"mid\":" + Quoted(row.mid) + ",\"bottom\":" + Quoted(row.bottom) +
		",\"light\":" + std::to_string(row.light) + ",\"flags\":" + std::to_string(row.flags) + OffsetsField(row.offsets, row.partOffsets, 6) + "}";
}

std::string ComputeLineStateJson(const LineStateRow &row)
{
	return "{\"i\":" + std::to_string(row.index) + ",\"alpha\":" + Num(row.alpha) + ",\"flags\":" + std::to_string(row.flags)
		+ ",\"automapStyle\":" + std::to_string(row.automapStyle) + ",\"mapped\":" + (row.mapped ? "1" : "0") + ",\"health\":" + std::to_string(row.health) + "}";
}

std::string ComputePlayerStateJson(PlayerStateRow row)
{
	std::sort(row.inventory.begin(), row.inventory.end());
	std::string items;
	for (size_t k = 0; k < row.inventory.size(); k++)
		items += (k ? ",[" : "[") + Quoted(row.inventory[k].first) + "," + std::to_string(row.inventory[k].second) + "]";
	return "{\"i\":" + std::to_string(row.index) + ",\"health\":" + std::to_string(row.health) + ",\"armor\":" + std::to_string(row.armor)
		+ ",\"frags\":" + std::to_string(row.frags) + ",\"kills\":" + std::to_string(row.kills) + ",\"items\":" + std::to_string(row.items)
		+ ",\"secrets\":" + std::to_string(row.secrets) + ",\"weapon\":" + Quoted(row.weapon) + ",\"inventory\":[" + items + "]}";
}

std::string ComputeLevelStateJson(const LevelStateRow &row)
{
	return "{\"gravity\":" + Num(row.gravity) + ",\"aircontrol\":" + Num(row.airControl) + ",\"skyspeed\":[" + Num(row.skySpeed1) + "," + Num(row.skySpeed2)
		+ "],\"secrets\":[" + std::to_string(row.foundSecrets) + "," + std::to_string(row.totalSecrets) + "],\"items\":[" + std::to_string(row.foundItems) + ","
		+ std::to_string(row.totalItems) + "],\"monsters\":[" + std::to_string(row.killedMonsters) + "," + std::to_string(row.totalMonsters) + "]}";
}

std::string ComputeParticleRowJson(const ParticleRow &row)
{
	char fine[160];
	snprintf(fine, sizeof(fine), "\"alpha\":%.6f,\"fadestep\":%.6f,\"size\":%.6f,\"sizestep\":%.6f", row.alpha, row.fadestep, row.size, row.sizestep);
	return "{\"x\":" + Num(row.x) + ",\"y\":" + Num(row.y) + ",\"z\":" + Num(row.z) + "," + fine + ",\"ttl\":" + std::to_string(row.ttl)
		+ ",\"color\":" + std::to_string(row.color) + ",\"bright\":" + (row.bright ? "1" : "0") + "}";
}

std::string ComputeQuakeRowJson(const QuakeRow &row)
{
	const auto three = [](const double *v) { return "[" + Num(v[0]) + "," + Num(v[1]) + "," + Num(v[2]) + "]"; };
	return "{\"netid\":" + std::to_string(row.netId) + ",\"countdown\":" + std::to_string(row.countdown) + ",\"start\":" + std::to_string(row.countdownStart)
		+ ",\"flags\":" + std::to_string(row.flags) + ",\"intensity\":" + three(row.intensity) + ",\"wave\":" + three(row.waveSpeed)
		+ ",\"falloff\":" + Num(row.falloff) + ",\"highpoint\":" + std::to_string(row.highpoint) + ",\"minicount\":" + std::to_string(row.miniCount)
		+ ",\"roll\":" + Num(row.rollIntensity) + ",\"rollwave\":" + Num(row.rollWave) + ",\"damrad\":" + Num(row.damageRadius)
		+ ",\"tremrad\":" + Num(row.tremorRadius) + ",\"damagemul\":" + Num(row.damageMultiplier) + ",\"thrustmul\":" + Num(row.thrustMultiplier)
		+ ",\"damage\":" + std::to_string(row.damage) + "}";
}

std::string ComputeCameraTexRowJson(const CameraTexRow &row)
{
	return "{\"texture\":" + Quoted(row.texture) + ",\"fov\":" + std::to_string(row.fov)
		+ ",\"netid\":" + std::to_string(row.netId) + (row.mirror ? ",\"mirror\":1" : "") + "}";
}

std::string ComputeThinkerCountJson(const ThinkerCountRow &row)
{
	return "{\"class\":" + Quoted(row.cls) + ",\"count\":" + std::to_string(row.count) + "}";
}

std::string ComputeSkyboxJson(const SkyboxRow &row)
{
	if (!row.present)
		return "null";
	return "{\"class\":" + Quoted(row.cls) + ",\"tid\":" + std::to_string(row.tid)
		+ (row.mirror ? ",\"mirror\":1" : "") + "}";
}

std::string ComputeSectorSkyboxJson(const SectorSkyboxRow &row)
{
	return "{\"index\":" + std::to_string(row.index) + ",\"ceiling\":"
		+ ComputeSkyboxJson(row.ceiling) + ",\"floor\":" + ComputeSkyboxJson(row.floor)
		+ ",\"noceiling\":" + (row.noCeiling ? "1" : "0") + ",\"nofloor\":"
		+ (row.noFloor ? "1" : "0") + "}";
}

std::string ComputePSpriteLayerJson(const PSpriteLayerRow &row)
{
	return "{\"layer\":" + std::to_string(row.layer) + ",\"owner\":" + Quoted(row.owner) + ",\"offset\":" + std::to_string(row.offset)
		+ ",\"sprite\":" + Quoted(row.sprite) + ",\"frame\":" + std::to_string(row.frame) + ",\"tics\":" + std::to_string(row.tics)
		+ ",\"sx\":" + Num(row.sx) + ",\"sy\":" + Num(row.sy) + ",\"scalex\":" + Num(row.scaleX) + ",\"scaley\":" + Num(row.scaleY)
		+ ",\"rotation\":" + Num(row.rotation) + ",\"pivotx\":" + Num(row.pivotX) + ",\"pivoty\":" + Num(row.pivotY) + ",\"alpha\":" + Num(row.alpha)
		+ ",\"flags\":" + std::to_string(row.flags) + ",\"translation\":" + std::to_string(row.translation) + ",\"pawn\":" + (row.pawnOwned ? "true" : "false") + "}";
}

std::string ComputeIntListJson(const char *key, const int64_t *values, int count)
{
	std::string out = Quoted(key) + ":[";
	for (int i = 0; i < count; ++i) out += (i ? "," : "") + std::to_string(values[i]);
	return out + "]";
}

void ComputePageRange(int total, long first, long count, int &begin, int &end)
{
	const long t = total > 0 ? total : 0;
	const long b = first < 0 ? 0 : (first > t ? t : first);
	const long e = count < 0 ? t : (b + count > t ? t : b + count);
	begin = (int)b;
	end = (int)e;
}

}} // namespace zx::mcp
