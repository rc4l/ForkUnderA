// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script network events' pure parts (netevent_compute.h).
#include "features/zscript/computation/netevent_compute.h"

#include <cstdlib>

namespace zs {

bool ComputeEventCommand(const std::vector<std::string> &words, NetEventCall &call)
{
	if (words.empty() || words[0].empty()) return false;
	call.Name = words[0];
	for (int i = 0; i < 3; i++) call.Args[i] = i + 1 < (int)words.size() ? atoi(words[i + 1].c_str()) : 0;
	return true;
}

bool ComputeNetEventFresh(uint16_t last, uint16_t seq)
{
	return int16_t(uint16_t(seq - last)) > 0;
}

bool ComputeNetEventAdmitted(unsigned waitingFromPlayer)
{
	return waitingFromPlayer < NetEventsWaitingMax;
}

bool NetEventOutbox::Add(const NetEventCall &call)
{
	if (items.size() >= Held) return false;
	Item item;
	item.Seq = next++;
	if (next == 0) next = 1;
	item.Call = call;
	items.push_back(item);
	return true;
}

std::vector<NetEventOutbox::Item> NetEventOutbox::TakePacket()
{
	std::vector<Item> packet = items;
	std::vector<Item> kept;
	for (Item &item : items)
	{
		if (++item.Sent < Copies) kept.push_back(item);
	}
	items.swap(kept);
	return packet;
}

void NetEventOutbox::Clear()
{
	items.clear();
}

} // namespace zs
