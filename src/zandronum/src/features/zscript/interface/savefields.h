// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Script fields in saves: each object's fields, its class's and its ancestors', written and read in declaration order through an archive the engine supplies.
#pragma once

#include <cstdint>

class DObject;
class FName;
class FString;
struct FState;
struct PClass;

namespace zs {

class PField;

// [rc4l] The values a save holds, which the engine reads and writes through FArchive; the same calls read when Storing is false.
class FieldArchive
{
public:
	virtual ~FieldArchive() = default;
	virtual bool Storing() const = 0;
	virtual void Int(int &value) = 0;
	virtual void Float(double &value) = 0;
	virtual void String(FString &value) = 0;
	virtual void Name(FName &value) = 0;
	virtual void Sound(int &id) = 0;
	virtual void Texture(int &id) = 0;
	virtual void Object(DObject *&value) = 0;
	virtual void State(FState *&value) = 0;
	virtual void Class(PClass *&value) = 0;
	virtual void Count(unsigned &count) = 0;
	// [rc4l] Names the field whose values come next, for an archive that lists fields; a save's ignores it.
	virtual void Field(const char *name) {}
};

// [rc4l] Whether objects of the class have script fields a save holds.
bool HasSavedScriptFields(const PClass *cls);

// [rc4l] Writes or reads the object's script fields; a save read with other scripts' fields ends the game with an error.
void SerializeScriptFields(DObject *obj, FieldArchive &arc);

// [rc4l] Reads the object's saved script fields in declaration order, each named before its values, for an archive that only reads.
void ListScriptFields(DObject *obj, FieldArchive &arc);

// [rc4l] One field of the object or defaults block at base, through arc.
void ArchiveFieldAt(void *base, const PField *field, FieldArchive &arc);

} // namespace zs
