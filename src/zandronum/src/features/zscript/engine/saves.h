// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script fields in FUA's saves.
#pragma once

class DObject;
class FArchive;

namespace zs {

// [rc4l] Writes or reads the object's script fields after its user variables, only for a class that has any, so other objects' saves keep their bytes.
void ArchiveScriptFields(DObject *obj, FArchive &arc);

} // namespace zs
