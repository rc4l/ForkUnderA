// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/coop-info/computation/coopinfo_compute.h"

namespace zx { namespace coopinfo {

int ComputeCoopInfoJudge(bool hasCamera, bool cameraIsPlayer, bool hasBody)
{
	if (!hasCamera) return kJudgeNobody;
	return (!cameraIsPlayer && hasBody) ? kJudgeBody : kJudgeCamera;
}

bool ComputeCoopInfoListed(int judge, bool isConsolePlayer, bool teammate, bool judgeSpectating)
{
	if (judge == kJudgeNobody) return true;
	if (judge == kJudgeBody && isConsolePlayer) return false;
	return teammate || judgeSpectating;
}

}} // namespace zx::coopinfo
