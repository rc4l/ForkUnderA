// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] What the walks have seen (ML_MAPPED, SECF_DRAWN, SSECF_DRAWN), kept by the renderer and merged into the live map between tics, since the automap, savegames and bots read those bits and a tic may be changing the flags beside them.

#ifndef ZX_GAMECOPY_SEEN_H
#define ZX_GAMECOPY_SEEN_H

#include <vector>

namespace zx { namespace leveledit { struct LevelPatch; } }

namespace zx { namespace gamecopy {

enum SeenKind { kSeenSubsector, kSeenSector, kSeenLine, kSeenKinds };

// [rc4l] Whether a subsector, sector or line has been seen, as the live map had it at the last merge and the walks have marked it since.
bool Seen(SeenKind kind, int index);
// [rc4l] Marks one seen, for the next merge to set on the live map.
void MarkSeen(SeenKind kind, int index);

// [rc4l] Before a tic: what the walks marked since set on the live map, which bots read.
void ApplySeen();
// [rc4l] As a tic ends: the live map's bits read, for MergeSeen to take instead of reading them again.
// [Doruk-Aksoy] Only of the sectors and lines the scan found changed since the last fill, since the rest still hold the bits that fill took, and a subsector's only a load changes but the marks.
void ScanSeen(const std::vector<int> &sectorsChanged, const std::vector<int> &linesChanged);
// [rc4l] Between tics: ApplySeen, giving the sectors and lines it set, then the live map's bits taken back, which a savegame load or a reset may have changed, from ScanSeen's when the tic's end scanned.
// [Doruk-Aksoy] True when the sectors' and lines' bits are left for TakeChangedSeen, the fill comparing them whole.
bool MergeSeen(bool scanned, std::vector<int> &sectorsSet, std::vector<int> &linesSet);
// [Doruk-Aksoy] After a fill that compared the sectors and lines whole: the live bits of those it found changed, since the rest still hold the bits the last fill took.
void TakeChangedSeen(const std::vector<int> &sectorsChanged, const std::vector<int> &linesChanged);
// [rc4l] The bits the renderer holds that the live map does not, for fua_copy_prescan_check after a merge.
int SeenMissed();
// [Doruk-Aksoy] A load or a map reset may have set subsectors' live bits, so the next merge reads them all.
void NoteSubsectorsLoaded();
// [rc4l] A new level's bits, taken from the live map.
void InitSeen();
// [Doruk-Aksoy] features/level-edit: the live bits of what a change made or put elsewhere.
void PatchSeen(const leveledit::LevelPatch &patch);

}} // namespace zx::gamecopy

#endif // ZX_GAMECOPY_SEEN_H
