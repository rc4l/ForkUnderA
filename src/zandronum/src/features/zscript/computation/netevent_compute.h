// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script network events between a client and the server: the event and netevent commands' arguments, a client's outbox that sends each event in several packets, and the server's tests of a received one.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace zs {

// [rc4l] One event as SendNetworkEvent or a command names it.
struct NetEventCall
{
	std::string Name;
	int Args[3] = { 0, 0, 0 };
	bool IsManual = false;
};

// [rc4l] An event or netevent command's words after the command, a name and up to three integers; false without a name.
bool ComputeEventCommand(const std::vector<std::string> &words, NetEventCall &call);

// [rc4l] A network event's fields after CLC_FUANETEVENT, in their wire order, through a stream with BYTESTREAM_s's writers.
template <class Stream>
void ComputeWriteNetEvent(Stream &stream, uint16_t seq, const NetEventCall &call)
{
	stream.WriteShort(seq);
	stream.WriteString(call.Name.c_str());
	for (int arg : call.Args) stream.WriteLong(arg);
	stream.WriteByte(call.IsManual ? 1 : 0);
}

// [rc4l] Reads what ComputeWriteNetEvent wrote; false when the read ran past the stream's end.
template <class Stream>
bool ComputeReadNetEvent(Stream &stream, uint16_t &seq, NetEventCall &call)
{
	seq = (uint16_t)stream.ReadShort();
	call.Name = stream.ReadString();
	for (int &arg : call.Args) arg = stream.ReadLong();
	call.IsManual = stream.ReadByte() != 0;
	return !(stream.pbStream > stream.pbStreamEnd);
}

// [rc4l] Whether a sequence number is newer than the last one taken, across the 16-bit wrap.
bool ComputeNetEventFresh(uint16_t last, uint16_t seq);

// [rc4l] Whether a player with this many events waiting may queue another.
bool ComputeNetEventAdmitted(unsigned waitingFromPlayer);
constexpr unsigned NetEventsWaitingMax = 16;

// [rc4l] A client's events not yet sent as often as it sends each, since a client's packets are not resent; the server takes each sequence number once.
class NetEventOutbox
{
public:
	static constexpr unsigned Copies = 4;
	static constexpr size_t Held = 32;

	struct Item
	{
		uint16_t Seq = 0;
		NetEventCall Call;
		unsigned Sent = 0;
	};

	// [rc4l] Takes an event, false when the outbox is full of unsent ones.
	bool Add(const NetEventCall &call);
	// [rc4l] The events this packet carries, in order, each counted as sent once more.
	std::vector<Item> TakePacket();
	void Clear();
	size_t Size() const { return items.size(); }

private:
	std::vector<Item> items;
	uint16_t next = 1;
};

} // namespace zs
