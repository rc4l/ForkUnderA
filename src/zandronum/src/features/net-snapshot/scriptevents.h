// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Replicated script fields on the snapshot: the server notes each object with a schema once a capture and sends each client the fields due to it, and a client writes what arrives into its copies.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "doomtype.h"
#include "features/net-snapshot/computation/scriptchannel_compute.h"

class AActor;
class DObject;

namespace zx { namespace netsnapshot {

// [rc4l] What the fields need of features/zscript, which installs it as its library starts, so this module never includes it.
struct ScriptFieldSource
{
	bool (*HasFields)() = nullptr;
	bool (*Values)(DObject *obj, std::vector<std::string> &values, const std::vector<std::string> *&defaults, const std::vector<uint8_t> *&audiences) = nullptr;
	bool (*Apply)(DObject *obj, uint64_t mask, const uint8_t *p, size_t len, size_t at, DObject *(*objectOf)(unsigned netId)) = nullptr;
	unsigned (*ObjectCount)() = nullptr;
	DObject *(*Object)(unsigned index) = nullptr;
};
void SetScriptFieldSource(const ScriptFieldSource &source);

// [rc4l] The server's capture: a pass opened before the actor walk, each walked actor, and the close, which notes the event handlers and drops what the pass did not see.
void ScriptPassBegin();
void ScriptNoteActor(AActor *actor);
void ScriptPassEnd();

// [rc4l] The events due to a client watching the player watching, for the rows may admits, within budget bytes.
std::vector<ScriptSend> ScriptDue(unsigned client, int watching, const std::function<bool(uint32_t)> &may, size_t budget);

// [rc4l] A sent event's datagram was acknowledged or lost; a client let an actor go; a client's world was forgotten.
void ScriptAcked(unsigned client, uint32_t token);
void ScriptLost(unsigned client, uint32_t token);
void ScriptForgetKey(unsigned client, uint32_t key);
void ScriptForgetClient(unsigned client);

// [rc4l] A client's: one event, and after each applied delta the events still waiting for their actor.
void ScriptApplyEvent(WORD id, BYTE type, const BYTE *payload, unsigned int bytes);
void ScriptRetryWaiting();
void ScriptClientForget();

// [rc4l] Counts for the bridge and the report: rows the server holds, events sent, applied, refused, and waiting for an actor.
struct ScriptEventCounts
{
	unsigned rows = 0, sent = 0, oversize = 0, applied = 0, bad = 0, waiting = 0, expired = 0;
};
ScriptEventCounts ScriptCounts();

}} // namespace zx::netsnapshot
