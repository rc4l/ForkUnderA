// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missilelog_compute.cpp
//
// Description: fua_missile_report's log and its JSON (missilelog_compute.h).
//
//-----------------------------------------------------------------------------

#include <stdio.h>

#include "features/net-snapshot/computation/missilelog_compute.h"

namespace zx { namespace netsnapshot {

bool ComputeMissileFired(SnapMissileLog& log, const SnapMissileShot& shot)
{
	if (log.shots.size() >= SNAP_MISSILES_KEPT)
		return false;
	log.shots.push_back(shot);
	return true;
}

void ComputeMissileFlew(SnapMissileShot& shot, const SnapMissileAt& place)
{
	if ((shot.ended == false) && (shot.places.size() < SNAP_MISSILE_PLACES))
		shot.places.push_back(place);
}

void ComputeMissileEnded(SnapMissileLog& log, int id, int hit, const SnapMissileAt& end)
{
	for (size_t k = log.shots.size(); k-- > 0; )
	{
		SnapMissileShot& s = log.shots[k];
		if ((s.id == id) && (s.ended == false))
		{
			s.ended = true;
			s.hit = hit;
			s.end = end;
			return;
		}
	}
}

void ComputeMissileFrame(SnapMissileLog& log, int tic)
{
	if (tic == log.frameTic)
		return;
	log.frameBefore = log.frameTic;
	log.frameTic = tic;
}

void ComputeMissileDrawn(SnapMissileLog& log, int id, const std::string& name, int tic,
	const double from[3], const SnapMissileAt& place, bool alive)
{
	SnapMissileDrawn* pDrawn = NULL;
	for (size_t k = log.drawn.size(); (k-- > 0) && (pDrawn == NULL); )
	{
		SnapMissileDrawn& d = log.drawn[k];
		if ((d.id == id) && (d.name == name) && (d.last >= log.frameBefore))
			pDrawn = &d;
	}
	if (pDrawn == NULL)
	{
		if (log.drawn.size() >= SNAP_MISSILES_KEPT)
			return;
		log.drawn.push_back(SnapMissileDrawn());
		pDrawn = &log.drawn.back();
		pDrawn->id = id;
		pDrawn->name = name;
		pDrawn->first = tic;
		pDrawn->last = tic - 1;
		for (int a = 0; a < 3; ++a)
			pDrawn->from[a] = from[a];
	}
	const bool bNewTic = (pDrawn->last != tic);
	pDrawn->last = tic;
	if (pDrawn->dead)
		return;
	if (alive == false)
	{
		pDrawn->dead = true;
		pDrawn->firstDead = place;
		return;
	}
	pDrawn->alive = true;
	pDrawn->lastAlive = place;
	if (bNewTic == false)
	{
		// [Kaori-Chani] The tic's own place is the last kept, unless the list was full by then.
		if ((unsigned int)(tic - pDrawn->first) < SNAP_MISSILE_PLACES)
			pDrawn->places.back() = place;
	}
	else if (pDrawn->places.size() < SNAP_MISSILE_PLACES)
		pDrawn->places.push_back(place);
}

static std::string ml_Num(double v)
{
	char text[48];
	snprintf(text, sizeof(text), "%.2f", v);
	return text;
}

static std::string ml_Three(const double at[3])
{
	return "[" + ml_Num(at[0]) + "," + ml_Num(at[1]) + "," + ml_Num(at[2]) + "]";
}

static std::string ml_At(const SnapMissileAt& p)
{
	return "[" + ml_Num(p.tic) + "," + ml_Num(p.at[0]) + "," + ml_Num(p.at[1]) + ","
		+ ml_Num(p.at[2]) + "]";
}

static std::string ml_Places(const std::vector<SnapMissileAt>& places)
{
	std::string s = "[";
	for (size_t k = 0; k < places.size(); ++k)
		s += (k ? "," : "") + ml_At(places[k]);
	return s + "]";
}

// [Kaori-Chani] Players' places by their numbers, or only one's.
static std::string ml_Players(const std::map<int, std::vector<double> >& at, int only = -1)
{
	std::string s;
	for (std::map<int, std::vector<double> >::const_iterator i = at.begin(); i != at.end(); ++i)
	{
		if ((only < 0) || (only == i->first))
			s += (s.empty() ? "\"" : ",\"") + std::to_string(i->first) + "\":"
				+ ml_Three(&i->second[0]);
	}
	return "{" + s + "}";
}

std::string ComputeMissileShotsJson(const SnapMissileLog& log)
{
	std::string s = "{\"cut\":" + std::to_string(log.cutShort) + ",\"shots\":[";
	for (size_t k = 0; k < log.shots.size(); ++k)
	{
		const SnapMissileShot& m = log.shots[k];
		s += std::string(k ? "," : "") + "{\"shooter\":" + std::to_string(m.shooter) + ",\"id\":"
			+ std::to_string(m.id) + ",\"name\":\"" + m.name + "\",\"command\":"
			+ std::to_string(m.command) + ",\"tic\":" + std::to_string(m.tic) + ",\"radius\":"
			+ ml_Num(m.radius) + ",\"start\":" + ml_Three(m.start) + ",\"vel\":" + ml_Three(m.vel)
			+ ",\"drawn\":{";
		for (std::map<int, double>::const_iterator i = m.drawn.begin(); i != m.drawn.end(); ++i)
		{
			s += ((i == m.drawn.begin()) ? "\"" : ",\"") + std::to_string(i->first) + "\":"
				+ ml_Num(i->second);
		}
		s += "},\"places\":" + ml_Places(m.places) + ",\"end\":"
			+ (m.ended ? ml_At(m.end) : "null") + ",\"hit\":" + std::to_string(m.hit) + "}";
	}
	return s + "]}";
}

std::string ComputeMissileTicsJson(const SnapMissileLog& log, int only)
{
	std::string s = "{\"tics\":[";
	for (size_t k = 0; k < log.tics.size(); ++k)
	{
		s += std::string(k ? "," : "") + "[" + std::to_string(log.tics[k].first) + ","
			+ ml_Players(log.tics[k].second, only) + "]";
	}
	return s + "]}";
}

std::string ComputeMissileDrawnJson(const SnapMissileLog& log)
{
	std::string s = "{\"drawn\":[";
	for (size_t k = 0; k < log.drawn.size(); ++k)
	{
		const SnapMissileDrawn& m = log.drawn[k];
		s += std::string(k ? "," : "") + "{\"id\":" + std::to_string(m.id) + ",\"name\":\"" + m.name
			+ "\",\"first\":" + std::to_string(m.first) + ",\"last\":" + std::to_string(m.last)
			+ ",\"from\":" + ml_Three(m.from) + ",\"places\":" + ml_Places(m.places) + ",\"alive\":"
			+ (m.alive ? ml_At(m.lastAlive) : "null") + ",\"dead\":"
			+ (m.dead ? ml_At(m.firstDead) : "null") + "}";
	}
	return s + "]}";
}

std::string ComputeMissileCommandsJson(const SnapMissileLog& log)
{
	std::string s = "{\"commands\":[";
	for (size_t k = 0; k < log.commands.size(); ++k)
	{
		const SnapMissileCommand& c = log.commands[k];
		s += std::string(k ? "," : "") + "[" + std::to_string(c.tic) + "," + ml_Num(c.back) + ","
			+ ml_Players(c.shown) + "]";
	}
	return s + "]}";
}

}} // namespace zx::netsnapshot
