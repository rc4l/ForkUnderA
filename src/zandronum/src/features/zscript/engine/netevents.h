// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script network events the feature's own code calls (netevents.cpp); what the engine calls is in zscript.h.
#pragma once


namespace zs {

struct NetEventCall;

// [rc4l] SendNetworkEvent: a client sends it to the server, the server or a single player runs it at the next tic.
void SendNetworkEvent(const NetEventCall &call);

// [rc4l] SendInterfaceEvent: the server sends it to the player's client, a single player runs it here.
void SendInterfaceEvent(int player, const NetEventCall &call);

// [rc4l] At a tic's start, where play code runs: NetworkProcess for each event that arrived.
void RunNetworkEvents();





} // namespace zs
