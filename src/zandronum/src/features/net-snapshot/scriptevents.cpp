// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Replicated script fields on the snapshot (scriptevents.h): the channel and wait list hold the logic, this file the engine's objects around them.
#include "features/net-snapshot/scriptevents.h"

#include "features/net-snapshot/computation/scriptwire_compute.h"
#include "features/net-snapshot/format.h"
#include "features/net-snapshot/ghostactor.h"
#include "actor.h"
#include "d_player.h"

namespace zx { namespace netsnapshot {

namespace {

ScriptFieldSource g_source;
ScriptChannel g_channel;
ScriptWaitList g_waiting;
bool g_passOpen = false;
std::vector<std::string> g_values;
unsigned g_sent = 0, g_applied = 0, g_bad = 0;

void NoteObject(uint32_t key, DObject *obj, int owner)
{
	const std::vector<std::string> *defaults = nullptr;
	const std::vector<uint8_t> *audiences = nullptr;
	if (obj != nullptr && g_source.Values(obj, g_values, defaults, audiences)) g_channel.Note(key, obj, owner, g_values, *defaults, *audiences);
}

DObject *ObjectOf(unsigned netId)
{
	return ActorForNetID(netId);
}

// [rc4l] Writes an actor event into the client's copies of the actor, its mirror and its legacy actor; false when it holds neither.
bool ApplyToActor(WORD id, const BYTE *p, size_t n, size_t at, uint64_t mask)
{
	AActor *const mirror = MirrorForNetID(id, false);
	AActor *const legacy = g_ActorNetIDList.findPointerByID(id);
	bool any = false, ok = true;
	for (AActor *actor : { mirror, legacy == mirror ? nullptr : legacy })
	{
		if (actor == nullptr) continue;
		any = true;
		ok = g_source.Apply(actor, mask, p, n, at, ObjectOf) && ok;
	}
	if (any) ++(ok ? g_applied : g_bad);
	return any;
}

// [rc4l] One event, true once it has been used up, applied or refused.
bool Apply(WORD id, BYTE type, const BYTE *p, size_t n)
{
	const bool object = type == SNAPEV_OBJECT;
	uint32_t index = 0;
	uint64_t mask = 0;
	size_t at = 0;
	if (g_source.Apply == nullptr || !ComputeScriptPayloadHead(p, n, object, index, mask, at))
	{
		++g_bad;
		return true;
	}
	if (!object) return ApplyToActor(id, p, n, at, mask);
	DObject *const obj = g_source.Object(index);
	if (obj == nullptr) return false;
	++(g_source.Apply(obj, mask, p, n, at, ObjectOf) ? g_applied : g_bad);
	return true;
}

} // namespace

void SetScriptFieldSource(const ScriptFieldSource &source)
{
	g_source = source;
}

void ScriptPassBegin()
{
	g_passOpen = g_source.HasFields != nullptr && g_source.HasFields();
	if (g_passOpen) g_channel.BeginPass();
	else if (g_channel.Rows() != 0) g_channel.Clear();
}

void ScriptNoteActor(AActor *actor)
{
	if (!g_passOpen || actor->GetClass()->ScriptNetSchema == nullptr || actor->NetID == 0 || actor->NetID >= SNAP_MAXID) return;
	NoteObject(ScriptChannel::ActorKey((uint16_t)actor->NetID), actor, actor->player != nullptr ? int(actor->player - players) : -1);
}

void ScriptPassEnd()
{
	if (!g_passOpen) return;
	for (unsigned i = 0; i < g_source.ObjectCount(); i++) NoteObject(ScriptChannel::ObjectKey(i), g_source.Object(i), -1);
	g_channel.EndPass();
}

std::vector<ScriptSend> ScriptDue(unsigned client, int watching, const std::function<bool(uint32_t)> &may, size_t budget)
{
	if (g_channel.Rows() == 0) return {};
	ScriptViewer viewer;
	viewer.player = int(client);
	viewer.watching = watching;
	std::vector<ScriptSend> sends = g_channel.Due(client, viewer, may, budget, SNAP_REC_IDBYTES_RAW + SNAP_EVENT_MASK_BYTES + 1, SNAP_EVBYTES_MAX - 1);
	g_sent += (unsigned)sends.size();
	return sends;
}

void ScriptAcked(unsigned client, uint32_t token)
{
	g_channel.Acked(client, token);
}

void ScriptLost(unsigned client, uint32_t token)
{
	g_channel.Lost(client, token);
}

void ScriptForgetKey(unsigned client, uint32_t key)
{
	g_channel.ForgetKey(client, key);
}

void ScriptForgetClient(unsigned client)
{
	g_channel.ForgetClient(client);
}

void ScriptApplyEvent(WORD id, BYTE type, const BYTE *payload, unsigned int bytes)
{
	if (!Apply(id, type, payload, bytes)) g_waiting.Hold(id, std::string((const char *)payload, bytes), type);
}

void ScriptRetryWaiting()
{
	if (g_waiting.Size() == 0) return;
	g_waiting.Retry([](uint16_t id, uint8_t type, const std::string &payload) { return Apply(id, type, (const BYTE *)payload.data(), payload.size()); });
}

void ScriptClientForget()
{
	g_waiting.Clear();
}

ScriptEventCounts ScriptCounts()
{
	ScriptEventCounts counts;
	counts.rows = (unsigned)g_channel.Rows();
	counts.sent = g_sent;
	counts.oversize = g_channel.Oversize();
	counts.applied = g_applied;
	counts.bad = g_bad;
	counts.waiting = (unsigned)g_waiting.Size();
	counts.expired = g_waiting.Expired();
	return counts;
}

}} // namespace zx::netsnapshot
