// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-session/computation/unlaggedreport_compute.h"

#include <math.h>
#include <stdio.h>

namespace zx { namespace netsession {

namespace {

std::string Num(double v)
{
	char buf[48];
	snprintf(buf, sizeof(buf), "%.3f", v);
	return buf;
}

}

void ComputeLogShot(ShotLog &log, UnlaggedShot shot)
{
	shot.number = log.next++;
	log.shots.push_back(shot);
	while (log.shots.size() > (size_t)kShotsKept) log.shots.pop_front();
}

void ComputeNoteTrace(ShotLog &log, int hitNetId, const std::vector<ShotNear> &near)
{
	if (log.shots.empty()) return;
	log.shots.back().traced = true;
	log.shots.back().hitNetId = hitNetId;
	log.shots.back().near = near;
}

bool ComputeShotNear(double ox, double oy, double angleDeg, double range, double x, double y)
{
	const double a = angleDeg * (3.14159265358979323846 / 180.0);
	const double dx = x - ox, dy = y - oy;
	const double along = (dx * cos(a)) + (dy * sin(a));
	const double across = fabs((dy * cos(a)) - (dx * sin(a)));
	return (along >= 0.0) && (along <= range) && (across <= (double)kShotNearReach);
}

std::string ComputeShotJson(const UnlaggedShot &shot)
{
	std::string s = "{\"n\":" + std::to_string(shot.number) + ",\"shooter\":" + std::to_string(shot.shooter) + ",\"tic\":" + std::to_string(shot.tic) +
		",\"rewind\":" + std::to_string(shot.rewindTic) + ",\"drawn\":" + Num(shot.drawnTic) + ",\"hit\":" + std::to_string(shot.hitPlayer) + ",\"traced\":" + (shot.traced ? "1" : "0") +
		",\"hitNetId\":" + std::to_string(shot.hitNetId) + ",\"players\":[";
	for (size_t i = 0; i < shot.players.size(); i++)
	{
		const ShotPlayer &p = shot.players[i];
		s += (i ? ",{\"p\":" : "{\"p\":") + std::to_string(p.player) + ",\"x\":" + Num(p.x) + ",\"y\":" + Num(p.y) + ",\"z\":" + Num(p.z) +
			",\"px\":" + Num(p.presentX) + ",\"py\":" + Num(p.presentY)
			+ ",\"pz\":" + Num(p.presentZ) + ",\"drawn\":" + Num(p.drawnTic) + "}";
	}
	s += "],\"angle\":" + Num(shot.angle) + ",\"pitch\":" + Num(shot.pitch) + ",\"near\":[";
	for (size_t i = 0; i < shot.near.size(); i++)
	{
		const ShotNear &a = shot.near[i];
		s += (i ? ",{\"id\":" : "{\"id\":") + std::to_string(a.id) + ",\"m\":"
			+ (a.mirror ? "1" : "0") + ",\"x\":" + Num(a.x) + ",\"y\":" + Num(a.y) + "}";
	}
	return s + "]}";
}

std::string ComputeShotLogJson(const ShotLog &log, const char *role)
{
	std::string s = std::string("{\"role\":\"") + role + "\",\"secondMoves\":"
		+ std::to_string(log.secondMoves) + ",\"shots\":[";
	for (size_t i = 0; i < log.shots.size(); i++) s += (i ? "," : "") + ComputeShotJson(log.shots[i]);
	return s + "]}";
}

}} // namespace zx::netsession
