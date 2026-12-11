// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which players the co-op info lists, judged from the console player's camera or, for a scripted camera, its own body; see ../README.md.
#pragma once

namespace zx { namespace coopinfo {

// [Doruk-Aksoy] Who answers "is this player a teammate?": nobody without a camera, the camera when it is a player, else the console player's body.
enum : int { kJudgeNobody, kJudgeCamera, kJudgeBody };

// [Doruk-Aksoy] The judge for a console player whose camera exists and is a player or not, with a body or not; a camera with no body to fall back on judges as before.
int ComputeCoopInfoJudge(bool hasCamera, bool cameraIsPlayer, bool hasBody);

// [Doruk-Aksoy] Whether a player's entry is listed: always with no judge, never the console player's own under a body's judgement, else a teammate of the judge or anyone when the judge spectates.
bool ComputeCoopInfoListed(int judge, bool isConsolePlayer, bool teammate, bool judgeSpectating);

}} // namespace zx::coopinfo
