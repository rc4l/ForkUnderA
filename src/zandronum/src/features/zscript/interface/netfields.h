// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Replicated script fields on the compiler's side: the play fields mods' ui code reads, and each class's schema of them with FUANET's rules over it.
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "features/zscript/computation/predfields_compute.h"

class DObject;
struct FState;

namespace zs {

class FxExpression;
class PField;
struct FCompileContext;

// [rc4l] A class's replicated fields in the order its events carry them, ancestors' first, with each one's audience and, once encoded, its class defaults' wire bytes.
struct NetSchema
{
	std::vector<const PField *> Fields;
	std::vector<uint8_t> Audiences;
	std::vector<std::string> Defaults;
	bool HaveDefaults = false;
	// [rc4l] The fields a client predicts for its own pawn, the plain-value ones of a PlayerPawn class whose movement script it runs.
	std::vector<FieldSpan> Predicted;
};

// [rc4l] From FxStructMember::Resolve: a field read through object, marked replicated when a mod's ui code reads a play object's field.
void NoteNetFieldRead(const PField *field, FxExpression *object, FCompileContext &ctx);

// [rc4l] Once a load's functions are built: each class's schema of replicated fields, from the reads and FUANET's rules.
void BuildNetSchemas();

// [rc4l] Forgets the reads and schemas, as a load's data is freed.
void ClearNetFields();

// [rc4l] Each replicated field as "Class.field type audience", which the schema hash is over.
std::vector<std::string> NetSchemaLines();

// [rc4l] What the wire needs of the engine: an object's net id, and a state named by its owner class and index; the engine sets them, the headless tests their own.
struct NetWireHooks
{
	unsigned (*NetIdOf)(DObject *obj) = nullptr;
	bool (*StateName)(FState *state, std::string &owner, unsigned &index) = nullptr;
	FState *(*StateAt)(const char *owner, unsigned index) = nullptr;
};
void SetNetWireHooks(const NetWireHooks &hooks);

} // namespace zs
