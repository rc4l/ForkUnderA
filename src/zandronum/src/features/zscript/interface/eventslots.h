// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which events a handler class overrides, read from its virtual table once a load builds, and the warning for those FUA never sends.
#pragma once

#include <cstdint>
#include "features/zscript/computation/events_compute.h"

struct PClass;

namespace zs {

class VMFunction;

// [rc4l] After a load builds: finds each event's slot in StaticEventHandler's table, and warns about each mod handler's overrides FUA never sends.
void FindEventSlots();

// [rc4l] Forgets the slots, as a restart frees the classes they were found in.
void ClearEventSlots();

// [rc4l] The events a handler class overrides, one bit each.
uint64_t EventMask(const PClass *cls);

// [rc4l] The function a handler class runs for the event.
VMFunction *EventFunction(const PClass *cls, EScriptEvent ev);

} // namespace zs
