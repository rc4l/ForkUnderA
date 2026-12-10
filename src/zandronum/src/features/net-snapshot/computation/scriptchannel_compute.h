// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The script field channel: each object's replicated fields with a generation a field, and per client what was sent and acknowledged, so a changed field goes to each client its audience admits until that client acknowledges it.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace zx { namespace netsnapshot {

// [rc4l] Which clients a field reaches: every one, or its owner's and any client watching the owner.
enum ScriptAudience : uint8_t
{
	SCRIPTAUD_ALL = 0,
	SCRIPTAUD_OWNER = 1,
};

// [rc4l] A client as the channel sees it: its player, and the player whose view it shows.
struct ScriptViewer
{
	int player = -1;
	int watching = -1;
};

// [rc4l] Whether a field with this audience, on an object whose player is owner (-1 for none), reaches the viewer.
bool ComputeScriptFieldReaches(uint8_t audience, int owner, const ScriptViewer &viewer);

// [rc4l] One event due to a client: the row's key, the fields it carries, its payload, and the token its ack or loss names.
struct ScriptSend
{
	uint32_t key = 0;
	uint64_t mask = 0;
	std::string payload;
	uint32_t token = 0;
};

class ScriptChannel
{
public:
	// [rc4l] An actor's row is keyed by its net id, an object's by its index among the objects.
	static uint32_t ActorKey(uint16_t netId) { return netId; }
	static uint32_t ObjectKey(uint32_t index) { return 0x10000u + index; }
	static bool IsObject(uint32_t key) { return key >= 0x10000u; }
	static uint32_t ObjectIndex(uint32_t key) { return key - 0x10000u; }

	// [rc4l] A pass notes each object with replicated fields, and its end drops the rows it did not note.
	void BeginPass();
	void Note(uint32_t key, const void *holder, int owner, const std::vector<std::string> &values, const std::vector<std::string> &defaults, const std::vector<uint8_t> &audiences);
	void EndPass();

	// [rc4l] The events due to a client in key order from where its last walk stopped, while budget lasts, each costing its payload and overhead bytes and at most cap bytes of payload, for the rows may admits.
	std::vector<ScriptSend> Due(unsigned client, const ScriptViewer &viewer, const std::function<bool(uint32_t)> &may, size_t budget, size_t overhead, size_t cap);
	void Acked(unsigned client, uint32_t token);
	void Lost(unsigned client, uint32_t token);
	// [rc4l] A client let a row go, so all its changed fields go again.
	void ForgetKey(unsigned client, uint32_t key);
	void ForgetClient(unsigned client);
	void Clear();

	size_t Rows() const { return rows.size(); }
	// [rc4l] Fields whose value is larger than any event carries, sent never and counted.
	unsigned Oversize() const { return oversize; }

private:
	struct Row
	{
		const void *holder = nullptr;
		int owner = -1;
		std::vector<std::string> values;
		std::vector<uint32_t> gens;
		std::vector<uint8_t> audiences;
		bool seen = false;
	};
	struct Flight
	{
		uint32_t key = 0;
		uint64_t mask = 0;
		std::vector<uint32_t> gens;
	};
	struct Book
	{
		std::map<uint32_t, std::vector<uint32_t>> sent, believed;
		std::map<uint32_t, Flight> flights;
		uint32_t nextToken = 1;
		uint32_t cursor = 0;
	};

	void DropKey(uint32_t key);

	std::map<uint32_t, Row> rows;
	std::map<unsigned, Book> books;
	uint32_t generation = 0;
	unsigned oversize = 0;
};

// [rc4l] A client's events for actors it does not hold yet, each tried again after every delta until it lands or has waited too many.
class ScriptWaitList
{
public:
	static constexpr size_t MaxHeld = 64;
	static constexpr unsigned MaxTries = 35;

	// [rc4l] Keeps an event, the oldest going when the list is full.
	void Hold(uint16_t id, const std::string &payload, uint8_t type);
	// [rc4l] Offers each held event to apply, which says whether it landed; returns how many did.
	unsigned Retry(const std::function<bool(uint16_t id, uint8_t type, const std::string &payload)> &apply);
	void Clear() { held.clear(); }
	size_t Size() const { return held.size(); }
	unsigned Expired() const { return expired; }

private:
	struct Held
	{
		uint16_t id = 0;
		uint8_t type = 0;
		std::string payload;
		unsigned tries = 0;
	};
	std::vector<Held> held;
	unsigned expired = 0;
};

}} // namespace zx::netsnapshot
