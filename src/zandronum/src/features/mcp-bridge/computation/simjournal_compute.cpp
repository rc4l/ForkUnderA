// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/mcp-bridge/computation/simjournal_compute.h"

#include <cstdio>
#include <set>

namespace zx { namespace mcp {

namespace {

// [MGOOOOOO] A frame as DECORATE writes it, A to ], and its number past that range.
std::string FrameName(int frame)
{
	if (frame >= 0 && frame <= ']' - 'A')
		return std::string(1, char('A' + frame));
	return "#" + std::to_string(frame);
}

// [MGOOOOOO] An actor as class#serial, or - for none.
std::string Named(const std::string &cls, uint32_t serial)
{
	return cls.empty() ? std::string("-") : cls + "#" + std::to_string(serial);
}

} // namespace

bool ComputeSameLook(const JournalLook &a, const JournalLook &b)
{
	return a.cls == b.cls && a.sprite == b.sprite && a.frame == b.frame && a.translation == b.translation &&
		a.style == b.style && a.alpha == b.alpha;
}

std::vector<std::string> ComputeJournalLines(int tic, const std::vector<JournalActor> &now, JournalLooks &last)
{
	std::vector<std::string> lines;
	std::set<uint32_t> seen;
	JournalLooks next;
	char buf[96];
	for (const JournalActor &a : now)
	{
		seen.insert(a.serial);
		next[a.serial] = a.look;
		const JournalLooks::const_iterator was = last.find(a.serial);
		if (was != last.end() && ComputeSameLook(was->second, a.look))
			continue;
		std::string line = std::to_string(tic) + " J " + std::to_string(a.serial) + " " + a.look.cls + " " + a.look.sprite + " " +
			FrameName(a.look.frame);
		snprintf(buf, sizeof buf, " %u %u %d %d %d %d", a.look.translation, a.look.style, a.look.alpha, a.x, a.y, a.z);
		lines.push_back(line + buf);
	}
	for (const JournalLooks::value_type &was : last)
		if (!seen.count(was.first))
			lines.push_back(std::to_string(tic) + " X " + std::to_string(was.first));
	last.swap(next);
	return lines;
}

std::string ComputeDamageLine(int tic, const DamageOutcome &d)
{
	char buf[96];
	snprintf(buf, sizeof buf, " %d %d %d %d %d %d ", d.x, d.y, d.z, d.asked, d.dealt, d.health);
	char flags[16];
	snprintf(flags, sizeof flags, " %x ", d.flags);
	return std::to_string(tic) + " d " + Named(d.target, d.targetSerial) + buf + (d.mod.empty() ? std::string("-") : d.mod) + flags +
		Named(d.inflictor, d.inflictorSerial) + " " + Named(d.source, d.sourceSerial);
}

}} // namespace zx::mcp
