// [rc4l] Ported from uzdoom@da81b347eaa009b5a88a1aaf1d4b9406ffacc05f: src/common/objects/dobject.cpp's natives for Object, on FUA's DObject.
/*
** dobject.cpp
**
**---------------------------------------------------------------------------
**
** Copyright 1998-2008 Marisa Heit
** Copyright 2005-2025 Christoph Oelckers
** Copyright 2017-2025 GZDoom Maintainers and Contributors
** Copyright 2025-2026 UZDoom Maintainers and Contributors
**
** SPDX-License-Identifier: GPL-3.0-or-later
**
**---------------------------------------------------------------------------
**
** Code written prior to 2026 is also licensed under:
**
** SPDX-License-Identifier: BSD-3-Clause
**
**---------------------------------------------------------------------------
**
*/

#include <chrono>

#include "i_system.h"
#include "features/zscript/compat/engine.h"
#include "features/zscript/compat/objects.h"
#include "features/zscript/vm/vm.h"

namespace zs {

DEFINE_FIELD_BIT(DObject, ObjectFlags, bDestroyed, OF_EuthanizeMe)

void (*BeforeScriptDestroy)(DObject *obj) = nullptr;

static void NativeDestroy(DObject *self)
{
	if (self->ObjectFlags & OF_EuthanizeMe) return;
	if (BeforeScriptDestroy != nullptr) BeforeScriptDestroy(self);
	self->Destroy();
}

DEFINE_ACTION_FUNCTION_NATIVE(DObject, Destroy, NativeDestroy)
{
	PARAM_SELF_PROLOGUE(DObject);
	NativeDestroy(self);
	return 0;
}

DEFINE_ACTION_FUNCTION(DObject, MSTime)
{
	ACTION_RETURN_INT((uint32_t)I_MSTime());
}

// [rc4l] Milliseconds with a fraction from a steady clock, for scripts that time short spans; only differences mean anything.
static double MSTimeF()
{
	static const auto start = std::chrono::steady_clock::now();
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

DEFINE_ACTION_FUNCTION_NATIVE(DObject, MSTimeF, MSTimeF)
{
	ACTION_RETURN_FLOAT(MSTimeF());
}

} // namespace zs
