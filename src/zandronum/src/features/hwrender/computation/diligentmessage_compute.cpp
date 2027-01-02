// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/diligentmessage_compute.h"

namespace zx { namespace hwrender {

bool ComputeDiligentMessageShown(DiligentMessage kind, bool verbose, bool warnings, bool validation)
{
	if (kind == DiligentMessage::Error || verbose) return true;
	return kind == DiligentMessage::Warning && (warnings || validation);
}

const char *ComputeDiligentMessageTag(DiligentMessage kind)
{
	if (kind == DiligentMessage::Error) return "ERROR";
	return kind == DiligentMessage::Warning ? "warn" : "info";
}

}} // namespace zx::hwrender
