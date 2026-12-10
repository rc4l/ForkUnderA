// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The script field channel (scriptchannel_compute.h).
#include "scriptchannel_compute.h"
#include "scriptwire_compute.h"

namespace zx { namespace netsnapshot {

bool ComputeScriptFieldReaches(uint8_t audience, int owner, const ScriptViewer &viewer)
{
	if (audience == SCRIPTAUD_ALL) return true;
	return owner >= 0 && (owner == viewer.player || owner == viewer.watching);
}

void ScriptChannel::BeginPass()
{
	for (auto &r : rows) r.second.seen = false;
}

void ScriptChannel::Note(uint32_t key, const void *holder, int owner, const std::vector<std::string> &values, const std::vector<std::string> &defaults, const std::vector<uint8_t> &audiences)
{
	Row &row = rows[key];
	row.seen = true;
	row.owner = owner;
	row.audiences = audiences;
	// [rc4l] Another object under the key, or another class, starts from its class defaults, which a client's new copy holds already.
	if (row.holder != holder || row.values.size() != values.size())
	{
		row.holder = holder;
		row.values = values;
		row.gens.assign(values.size(), 0);
		for (size_t f = 0; f < values.size(); f++)
		{
			if (f >= defaults.size() || values[f] != defaults[f]) row.gens[f] = ++generation;
		}
		return;
	}
	for (size_t f = 0; f < values.size(); f++)
	{
		if (values[f] == row.values[f]) continue;
		row.values[f] = values[f];
		row.gens[f] = ++generation;
	}
}

void ScriptChannel::EndPass()
{
	std::vector<uint32_t> gone;
	for (const auto &r : rows)
	{
		if (!r.second.seen) gone.push_back(r.first);
	}
	for (uint32_t key : gone) DropKey(key);
}

void ScriptChannel::DropKey(uint32_t key)
{
	rows.erase(key);
	for (auto &b : books) ForgetKey(b.first, key);
}

std::vector<ScriptSend> ScriptChannel::Due(unsigned client, const ScriptViewer &viewer, const std::function<bool(uint32_t)> &may, size_t budget, size_t overhead, size_t cap)
{
	std::vector<ScriptSend> out;
	if (rows.empty()) return out;
	Book &book = books[client];
	// [rc4l] From the row after the last one served, round to it, so a budget never starves the rows at the end.
	auto start = rows.upper_bound(book.cursor);
	if (start == rows.end()) start = rows.begin();
	auto it = start;
	do
	{
		const uint32_t key = it->first;
		const Row &row = it->second;
		auto next = it;
		if (++next == rows.end()) next = rows.begin();
		if (may(key))
		{
			std::vector<uint32_t> &sent = book.sent[key];
			if (sent.size() != row.gens.size()) sent.assign(row.gens.size(), 0);
			uint64_t mask = 0;
			for (size_t f = 0; f < row.gens.size() && f < SCRIPT_FIELDS_MAX; f++)
			{
				if (row.gens[f] != sent[f] && ComputeScriptFieldReaches(f < row.audiences.size() ? row.audiences[f] : SCRIPTAUD_ALL, row.owner, viewer)) mask |= 1ull << f;
			}
			while (mask != 0)
			{
				if (budget <= overhead) return out;
				const size_t room = budget - overhead < cap ? budget - overhead : cap;
				uint64_t fitted = 0;
				std::string payload = ComputeScriptPayload(IsObject(key), IsObject(key) ? ObjectIndex(key) : 0, mask, row.values, room, fitted);
				if (fitted == 0)
				{
					if (room < cap) return out;
					// [rc4l] Nothing fits a whole event: the first such field is given up, as it never will.
					size_t f = 0;
					while ((mask & (1ull << f)) == 0) f++;
					sent[f] = row.gens[f];
					mask &= ~(1ull << f);
					oversize++;
					continue;
				}
				ScriptSend send;
				send.key = key;
				send.mask = fitted;
				send.payload = std::move(payload);
				send.token = book.nextToken++;
				Flight flight;
				flight.key = key;
				flight.mask = fitted;
				for (size_t f = 0; f < row.gens.size() && f < SCRIPT_FIELDS_MAX; f++)
				{
					if ((fitted & (1ull << f)) == 0) continue;
					flight.gens.push_back(row.gens[f]);
					sent[f] = row.gens[f];
				}
				book.flights[send.token] = flight;
				budget -= overhead + send.payload.size();
				mask &= ~fitted;
				out.push_back(std::move(send));
			}
			// [rc4l] Served whole, so the next walk starts past it; one the budget cut starts the next.
			book.cursor = key;
		}
		it = next;
	} while (it != start);
	return out;
}

void ScriptChannel::Acked(unsigned client, uint32_t token)
{
	auto b = books.find(client);
	if (b == books.end()) return;
	auto fl = b->second.flights.find(token);
	if (fl == b->second.flights.end()) return;
	const Flight &flight = fl->second;
	std::vector<uint32_t> &believed = b->second.believed[flight.key];
	size_t g = 0;
	for (size_t f = 0; f < SCRIPT_FIELDS_MAX && g < flight.gens.size(); f++)
	{
		if ((flight.mask & (1ull << f)) == 0) continue;
		if (believed.size() <= f) believed.resize(f + 1, 0);
		believed[f] = flight.gens[g++];
	}
	b->second.flights.erase(fl);
}

void ScriptChannel::Lost(unsigned client, uint32_t token)
{
	auto b = books.find(client);
	if (b == books.end()) return;
	auto fl = b->second.flights.find(token);
	if (fl == b->second.flights.end()) return;
	const Flight &flight = fl->second;
	std::vector<uint32_t> &sent = b->second.sent[flight.key];
	const std::vector<uint32_t> &believed = b->second.believed[flight.key];
	size_t g = 0;
	for (size_t f = 0; f < SCRIPT_FIELDS_MAX && g < flight.gens.size(); f++)
	{
		if ((flight.mask & (1ull << f)) == 0) continue;
		const uint32_t gen = flight.gens[g++];
		// [rc4l] Only where nothing newer went out since, which carries the field itself.
		if (f < sent.size() && sent[f] == gen) sent[f] = f < believed.size() ? believed[f] : 0;
	}
	b->second.flights.erase(fl);
}

void ScriptChannel::ForgetKey(unsigned client, uint32_t key)
{
	auto b = books.find(client);
	if (b == books.end()) return;
	b->second.sent.erase(key);
	b->second.believed.erase(key);
	for (auto fl = b->second.flights.begin(); fl != b->second.flights.end();)
	{
		if (fl->second.key == key) fl = b->second.flights.erase(fl);
		else ++fl;
	}
}

void ScriptChannel::ForgetClient(unsigned client)
{
	books.erase(client);
}

void ScriptChannel::Clear()
{
	rows.clear();
	books.clear();
	oversize = 0;
}

void ScriptWaitList::Hold(uint16_t id, const std::string &payload, uint8_t type)
{
	if (held.size() >= MaxHeld)
	{
		held.erase(held.begin());
		++expired;
	}
	Held h;
	h.id = id;
	h.type = type;
	h.payload = payload;
	held.push_back(h);
}

unsigned ScriptWaitList::Retry(const std::function<bool(uint16_t id, uint8_t type, const std::string &payload)> &apply)
{
	unsigned landed = 0;
	std::vector<Held> kept;
	for (Held &h : held)
	{
		if (apply(h.id, h.type, h.payload)) ++landed;
		else if (++h.tries >= MaxTries) ++expired;
		else kept.push_back(h);
	}
	held.swap(kept);
	return landed;
}

}} // namespace zx::netsnapshot
