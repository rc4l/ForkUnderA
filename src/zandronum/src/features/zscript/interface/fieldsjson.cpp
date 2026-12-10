// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] An object's script fields as JSON, read through the save's field walker, for the bridge to compare one machine's with another's.

#include "features/zscript/zscript.h"
#include "features/zscript/computation/fieldsjson_compute.h"
#include "features/zscript/interface/savefields.h"
#include "features/zscript/core/types.h"
#include "features/json/computation/json_compute.h"
#include "dobject.h"

namespace zs {

namespace {

// [rc4l] Each value as a JSON token under the field named last; a pointer as its class's name, as the object itself differs between machines.
class JsonFields : public FieldArchive
{
public:
	std::vector<FieldValues> Fields;

	bool Storing() const override { return true; }
	void Field(const char *name) override { Fields.push_back({ name, {} }); }
	void Int(int &value) override { Add(std::to_string(value)); }
	void Float(double &value) override { Add(ComputeJsonNumber(value)); }
	void String(FString &value) override { Add(zx::json::ComputeJsonQuoted(value.GetChars())); }
	void Name(FName &value) override { Add(zx::json::ComputeJsonQuoted(value.GetChars())); }
	void Sound(int &id) override { Add(std::to_string(id)); }
	void Texture(int &id) override { Add(std::to_string(id)); }
	void Object(DObject *&value) override { Add(value != nullptr ? zx::json::ComputeJsonQuoted(value->GetClass()->TypeName.GetChars()) : "null"); }
	void State(FState *&value) override { Add(value != nullptr ? "true" : "null"); }
	void Class(PClass *&value) override { Add(value != nullptr ? zx::json::ComputeJsonQuoted(value->TypeName.GetChars()) : "null"); }
	void Count(unsigned &count) override { Add(std::to_string(count)); }

private:
	void Add(std::string token) { Fields.back().values.push_back(std::move(token)); }
};

} // namespace

std::string ScriptFieldsJson(DObject *obj)
{
	if (obj == nullptr || !HasSavedScriptFields(obj->GetClass())) return "";
	JsonFields json;
	ListScriptFields(obj, json);
	return ComputeFieldsJson(json.Fields);
}

} // namespace zs
